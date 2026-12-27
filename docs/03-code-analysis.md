# 03 程序逻辑分析

> 以下内容来自 Ghidra 12.1.4 反编译 + objdump 反汇编交叉核对。反编译伪代码不是原始源码；
> 变量名、类名、宏与注释均为重建。每条结论标注证据地址与可信度。

## 1. 总览

应用是 C++ 单体工程，`main` 组件内按服务拆分：

```
app_main (0x4200CC58)
 ├─ SettingsStore::initialize      0x420100BA
 ├─ ActivationService::initialize  0x4200D8DE
 ├─ WebService::initialize         0x42010C02
 ├─ DisplayService::start          0x42011D4C → task "display"
 ├─ NetworkService::initialize     0x4200F38C
 │    └─ 未激活 → NetworkService::start_provisioning 0x4200E1B0
 │    └─ WebService::start         0x420117D2（注册 9 条路由）
 ├─ ChargerService 初始化          0x42011B62(建 I2C 总线) + 0x42010324(挂设备)
 │    └─ bootstrap 0x420104DC（失败仅告警）
 │    └─ start 0x4200DA58 → task "charger"
 └─ （display 任务内部完成 LVGL 初始化与 20 ms 刷新循环）
```

断言字符串（0x3C0E5380 起）直接给出了源码文件名与表达式：
`s_settings.initialize()`、`s_activation.initialize(&s_settings)`、
`s_web.initialize(&s_settings, &s_charger, &s_network, &s_activation)`、
`s_display.start(&s_settings, &s_charger, &s_network, &s_activation, &s_web)`、
`./main/app_main.cpp`、`./main/settings.cpp`、`./main/display.cpp`。

## 2. SettingsStore（设置/NVS）

- 初始化：0x420100BA；加载：0x4200FE9E；校验：0x4200F7C6；持久化：0x4200F862。
- NVS 命名空间 `sw3566_v2`，键：
  - `settings`：14 字节二进制块；
  - `wifi_count`、`wifi%us`/`wifi%up`（0..4，最多 5 组）；
  - 旧版兼容：`wifi_ssid`/`wifi_pwd`；
  - `ap_pwd`、`activation`。
- 14 字节块默认值（文件 0x24A84）：

  `02 00 | 5A | 02 | 00 | 01 | E0 01 | 01 | 01 | 01 01 01 01`

  | 偏移 | 含义 | 证据 |
  |---|---|---|
  | 0–1 | 版本 = 2 | `validate` 要求 `*param_1 == 2` |
  | 2 | 亮度 10..100，默认 90 | 0x4200F7C6 钳位；显示任务用于背光 |
  | 3 | 取值 1..8，默认 2 | 0x4200F7C6 `(byte-1)>7 → 2` |
  | 4 | 显示页索引，默认 0 | 0x420124F8 读取并用于 `apply_page` |
  | 5 | 未知，默认 1 | 仅保留 |
  | 6–7 | 时区分钟，-720..840，默认 480（UTC+8） | 0x4200F7C6 + 0x4200E3DA 生成 `UTC%+d:%02d` |
  | 8 | 显示开关，默认 1；为 0 时清偏移 9 | 0x4200F7C6 |
  | 9–13 | 未知/保留，默认 1 | 无访问证据 |

可信度：版本、亮度、页面、时区为**高**（有钳位与使用点）；偏移 3/5/8/9 语义**未确定**。

## 3. ActivationService（离线激活）

- 初始化 0x4200D8DE：`esp_read_mac(STA)` → 12 位大写十六进制 `deviceId`；读取 NVS `activation`
  并验签，结果存入对象。
- 验签 0x4200D514：
  1. 要求 `ACTB2-` 前缀（0x3C0E5594）；
  2. 余下字符串 Base64URL 解码（`-`→`+`，`_`→`/`，补 `=`）；
  3. 拼接待签消息：`SW3566-V2:` + `BASIC` + `:2:` + `deviceId`；
  4. SHA-256；
  5. `mbedtls_pk_parse_public_key` + `mbedtls_pk_verify(MBEDTLS_MD_SHA256, ...)`，
     公钥为内嵌 PEM（文件 0x2B290，179 字节）。
- 激活接口 0x4200D9DC：验签通过后写入 NVS `activation`；Web 层随后延时 250 ms 重启。
- 相关常量：edition 字符串 `basic`（Web 显示，0x4200D2F4）；前缀 `ACTB2-`（0x4200D2FE）。

可信度：**高**（消息拼接、公钥、调用链均有直接证据）。签名是 DER 还是原始 r||s 取决于签名生成方，
固件使用 `mbedtls_pk_verify`，按 mbedtls 约定应为 DER；未持有有效令牌，无法实测。

## 4. ChargerService（SW3566 遥测）

### 4.1 总线与寄存器访问

- 0x42011B62：I2C 主机配置 —— SDA=GPIO4，SCL=GPIO5，内部上拉，端口 0。
- 0x42010324：设备地址 **0x45**（7 位），SCL 100 kHz，`scl_wait_us=2000`。
- 读 8 位 0x4201035E：写 1 字节寄存器地址，读 3 字节，取**中间字节**；失败重试 3 次、间隔 1 ms，
  失败时记录故障寄存器（对象 +8）。
- 读 16 位 0x42010740：先读 `reg-1`（高字节），再读 `reg`（低字节），`high<<8|low`。
- 写 0x420103EA：发送 `{reg, value}`。
- 读改写 0x42010412：读 → `(old & ~mask) | (val & mask)` → 写。

### 4.2 固定 bootstrap（0x420104DC）

上电后按序写入（全部为 8 位寄存器；`RMW(reg, mask, val)` = 读后 `(old & ~mask) | (val & mask)`）：

```
延时 50ms
RMW(0x01, 0xE0, 0x60) → 5ms → W(0x77,0x02) → 50ms → RMW(0x71,0xC0,0xC0) → 50ms
W(0x77,0x01) → 5ms
W(0x04,0x8C), W(0x05,0x08), W(0x06,0x00)
RMW(0x30,0x08,0x08), RMW(0x32,0x80,0x80), RMW(0x31,0x08,0x00)
RMW(0x32,0x10,0x00), RMW(0x31,0x04,0x00), RMW(0x32,0x20,0x00)
RMW(0x31,0x02,0x02); W(0x43,0x21), W(0x44,0xD2), W(0x45,0x64); RMW(0x32,0x40,0x00)
RMW(0x31,0x01,0x01), W(0x46,0x8C), W(0x47,0x64)
RMW(0x33,0x03,0x00), RMW(0x02,0x03,0x03)
W(0x18,0x78), W(0x17,0x1E), W(0x19,0x28), W(0x02,0xFF), W(0x03,0xFE), W(0x78,0x84)
5ms → RMW(0x01,0x01,0x01) → 20ms → RMW(0x70,0x40,0x40) → 10ms
读 0x01, 0x98（确认）
```

注：`0x42010412` 的参数是 `(dev, reg, mask, value)`，因此 0x01/0x71/0x30..0x33 等条目是掩码读改写，
不是整字节直写；重建代码已按该语义实现。

失败时 app_main 打印 `SW3566 fixed bootstrap failed: %s; polling will continue`，采样任务照常运行。

### 4.3 周期采样（0x420107D4，任务 0x4200DAD8）

每 200 ms 读取：

| 寄存器 | 解析 | 字段 |
|---|---|---|
| 0x92/0x93 | u16 BE | VOUT（mV） |
| 0x94/0x95 | u16 BE | A 口电流（mA） |
| 0x96/0x97 | u16 BE | C 口电流（mA） |
| 0x98/0x99 | u16 BE | VIN（mV） |
| 0x9A/0x9B | u16 BE | 芯片温度原始值（×10 = 0.1 °C） |
| 0xA0/0xA1 | u16 BE | NTC 原始值 |
| 0x85 | u8 | A 口状态：bit7 在线，bit5:1 协议号 |
| 0x86 | u8 | C 口状态：同上 |

失败处理：

- 前 3 个量（VOUT/两路电流）失败 → 整次采样失败，`valid=false`，连续错误计数 +1；
- 其余量失败 → 置位 `warning_mask`（bit0 VIN、bit1 芯片温度、bit2 NTC、bit3 A 口状态、bit4 C 口状态），
  采样仍有效；每 25 次或首次打印告警。

计算：

```
power_w = (iA_mA + iC_mA)/1000 * vout_mV/1000
NTC:  T10 = int( 10 * ( 1/(0.0033540164 + 0.000295858*ln(raw*55/10000)) - 273.15 ) )
chip_temp_c10 = min(raw*10, 32767)
```

能量累积（0x4200DAD8）：

```
仅在 (iA+iC) > 50 mA 时：
  energy_wh += power_w * dt_us / 3.6e9
  charge_us += dt_us
seconds = charge_us / 1e6
```

采样结构体字段偏移（由状态接口交叉确认）：0x00 sequence(u64)、0x08 timestamp_us(u64)、
0x10 valid(u8)、0x14 consecutiveErrors(u32)、0x18 warnings(u32)、0x1C vout_mv、0x1E vin_mv、
0x20 chip_temp_c10、0x22 ntc_temp_c10、0x24 A.online、0x26 A.current_ma、0x28 A.protocol、
0x2A C.online、0x2C C.current_ma、0x2E C.protocol、0x30 power(float)、0x34 energy(float)、
0x38 seconds(u32)。

可信度：寄存器地址、单位、公式为**高**；0x85/0x86 位域通过 `>>7`、`>>1 & 0x1F` 直接可见。

## 5. NetworkService（Wi-Fi 配网）

- 初始化 0x4200F38C：创建 netif/事件循环、`esp_wifi_init`、注册 WIFI/IP 事件、生成 AP SSID
  `MyCharger_` + deviceId 末 5 位、默认 AP 密码 `12345678`、启动事件任务。
- 配网 AP 0x4200E0F6：模式 APSTA；SSID/密码来自设置；信道 1；最大连接 4；WPA2_PSK；IP 192.168.4.1。
- STA 连接 0x4200E6B4：构造 `wifi_config_t`，`esp_wifi_set_config` + `esp_wifi_connect`；
  状态机 `idle(0) → connecting(1) → connected(2) / failed(3)`（0x4200E846 字符串映射）。
- 连接成功事件 0x4200EC92：保存 SSID/密码（最多 5 组）、设置 **AP 关闭截止时间 = now + 30 s**、
  启动 `ap_handoff` 任务、初始化 SNTP。
- `ap_handoff` 0x4200E010：等待截止时间；若 AP 仍开启且 STA 已连接，则 `esp_wifi_set_mode(STA)` 关闭 AP。
- 断开事件：认证失败/找不到 AP → 对应错误码；其他原因最多重试 3 次，间隔 1 s。
- 扫描 0x4200EFA8：返回 `{ssid, rssi, secure}`。
- SNTP 0x4200E3DA：服务器 `pool.ntp.org`；TZ 由设置时区生成，默认 `UTC-8:00`（POSIX 记法，即 UTC+8）。

可信度：流程与常量**高**；重试次数由反编译分支推断（中）。

## 6. WebService（esp_http_server）

- 初始化 0x42010C02 只保存 4 个服务指针；启动 0x420117D2：`httpd_start`（max_uri_handlers=16，
  stack=0x2000），注册 9 条路由，设置主机名 `my-charger-` + deviceId 末 4 位。
- 路由与响应见 `docs/06-protocol-analysis.md`。
- 除 `/`、`/api/device`、`/api/activation` 外，其余接口在未激活时返回 **423 Locked** +
  `{"error":"device_not_activated"}`。
- 激活成功响应后延时 250 ms 调用重启。

可信度：**高**（路由字符串与处理函数一一对应）。

## 7. DisplayService（SPI LCD + LVGL 9）

- 任务 0x42011D4C：栈 0x2000，优先级 6；入口 0x420126E4 → `DisplayService::run` 0x420124F8。
- 面板初始化 0x42011E96：
  - GPIO 输出掩码 0x4C8 → GPIO3/6/7/10；初始 CS=1、DC=1、BL=0；
  - SPI2（host 1）：MOSI=GPIO1，SCLK=GPIO0，MISO 未用，CS=GPIO6，40 MHz，max_transfer=0x42E0；
  - RST=GPIO3：拉低 10 ms、拉高后延时 120 ms；
  - 写入 118 条 DCS 初始化序列（0xFF/0xA5、0x9A..0x9E、0xE0..0xF2、0x3A=0x05、0x36=0xA8 等，
    ST7701 家族特征），`0x11` 退出睡眠（100 ms）；
  - 0x2A 设置列 0..427，0x2B 设置行 0..167；0x2C 连续写 0x231C0（143,808）字节清屏；0x29 开显示；
  - 背光：LEDC 低速通道 0、定时器 0、5 kHz、13 bit，GPIO7；占空比 = 亮度% × 8191 / 100。
- LVGL：`lv_display_create(428, 142)`；两块 17,120 字节 DMA 缓冲；20 行局部刷新；
  1 ms `lv_tick` 定时器；主循环 `update_ui → lv_timer_handler → delay(20ms)`。
- 页面：仪表页（VOUT、总电流、功率、VIN、PROTO、CHIP、NTC、NRG、TIME/WIFI）、双口页
  （PORT A/C 在线状态、协议、VOUT）、未激活时的 AP 信息页。

差异/不确定：

- 面板行地址窗口为 168，而 LVGL 画布为 142，二者不一致；已按固件原样保留并记录，需硬件确认。
- 页面切换触发条件只恢复了“由设置页索引决定”；是否自动轮播未找到证据，重建版为静态页。
- LVGL 控件坐标未能全部从伪代码还原，重建版布局为近似，文本格式串保持原样。
- 刷新时做了 RGB565 字节交换（面板通常要求大端），原固件是否交换未直接确认。

可信度：引脚、SPI 参数、面板表、分辨率、背光参数**高**；UI 坐标与页面切换**低**。

## 8. 并发与任务

| 任务 | 栈 | 优先级 | 入口 |
|---|---|---|---|
| charger | 0x1000 | 8 | 0x4200DD4C → 0x4200DD54 |
| display | 0x2000 | 6 | 0x420126E4 → 0x420124F8 |
| ap_handoff | 0xC00 | 未从固件恢复（重建代码暂用 5） | 0x4200E010 |
| HTTP 服务 | 0x2000 | IDF 默认 | esp_http_server |

对象内部使用互斥量保护（0x4200DA44 / 0x420057AA 成对出现）。

## 9. 无法恢复的部分

- 原始类定义、成员名、头文件组织、CMake 组件划分、sdkconfig。
- 源码中的常量命名与注释；本报告中的名称均为重建。
- UI 精确坐标/字体字号/颜色（仅能确认文本与格式）。
- 引脚是否为最终量产配置（只能确认固件写入的值）。
