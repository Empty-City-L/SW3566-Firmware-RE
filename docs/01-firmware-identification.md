# 01 固件识别报告

## 0. 候选文件说明

用户指定的固件为唯一目标文件。`Downloads` 与 `Desktop\Projects` 下另有若干与本任务无关的
`.bin`（约 4.4–5.4 MB，属于其他 ESP32-S3 工程），大小/来源均不匹配，未作为候选使用。
未做全盘扫描。

## 1. 基本信息

| 项目 | 值 |
|---|---|
| 原始路径 | `C:\Users\foam\Downloads\SW3566_v2_basic.merged.bin` |
| 工作副本 | `original/SW3566_v2_basic.merged.bin`（只读使用） |
| 大小 | 1,277,680 字节（0x137EF0） |
| SHA-256 | `bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997` |
| 修改时间 | 2026-08-06 11:51:55 +08:00 |
| 文件类型 | 拼接的 ESP Flash 镜像（bootloader + 分区表 + factory app） |
| 目标芯片（实测） | **ESP32-C3**（镜像头 chip_id = 0x0005） |
| 指令集（实测） | **RISC-V RV32IMC**（非 Xtensa） |
| 构建框架 | ESP-IDF **v6.0.2**，C++（含 STL） |
| 图形库 | LVGL 9（`lv_display_create` 形态），版本未知 |
| 工程名 | `sw3566_v2`（app descriptor） |
| 版本串 | `33407b4`（git 短哈希） |
| 构建时间 | 2026-08-05 09:57:13（`Aug  5 2026`） |
| app ELF SHA-256 | `7e7c3391d2fa2ee960af3efe4a74ef7883acac3b1012f3c681250c36e483123f` |

> 说明：任务描述中的“ESP32-S3 / Xtensa LX7”与实际机器码不符。镜像头字段、IRAM 起始处的 RISC-V 跳转向量表、以及入口反汇编均指向 ESP32-C3。用 `xtensa-esp32s3-elf-objdump` 反汇编同一段字节得到的是无意义指令（`ee.vmulas.s16...`），而 RISC-V 反汇编得到完整合法的函数序言与 `jal` 调用。后续全部分析按 ESP32-C3 / RV32 执行。

## 2. ESP 镜像头

### 2.1 Bootloader @ 0x0

| 字段 | 值 |
|---|---|
| magic / 段数 | 0xE9 / 3 |
| SPI 模式 / 速率 / Flash 容量 | DIO / 80 MHz / 4 MB |
| 入口 | 0x403CBF1A |
| wp_pin | 0xEE（无） |
| chip_id | 0x0005（ESP32-C3） |
| hash_appended | 1 |
| 镜像结束 | 0x5260（校验和 0x523F，SHA-256 0x5240..0x525F） |

Bootloader 内 `esp_bootloader_desc`（0x20 起）含字符串 `v6.0.2`，与 app descriptor 一致。

### 2.2 Factory app @ 0x10000

| 字段 | 值 |
|---|---|
| magic / 段数 | 0xE9 / 6 |
| 入口 | 0x403804F2 |
| chip_id | 0x0005（ESP32-C3） |
| 镜像结束 | 0x137EEF（校验和 0x137ECF，SHA-256 0x137ED0..0x137EEF） |

`esp_app_desc_t`（0x3C0E0020）：

```
magic        0xABCD5432
version      33407b4
project      sw3566_v2
time/date    09:57:13 / Aug  5 2026
idf_ver      v6.0.2
elf_sha256   7e7c3391d2fa2ee960af3efe4a74ef7883acac3b1012f3c681250c36e483123f
```

## 3. 分区表 @ 0x8000

| 名称 | 类型/子类型 | 偏移 | 大小 |
|---|---|---|---|
| nvs | data/nvs | 0x009000 | 0x006000 |
| phy_init | data/phy | 0x00F000 | 0x001000 |
| factory | app/factory | 0x010000 | 0x2E0000 |
| storage | data/spiffs | 0x2F0000 | 0x100000 |

表项共 4 条，随后是 ESP-IDF 的 MD5 校验项（magic `EB EB`）。表首 0x80 字节的 MD5 实测为
`8ea1464ce895ef03c991561e3fec224b`，与追加的 MD5 一致。

**未包含在文件内**：nvs、phy_init、storage(spiffs) 的数据。文件在 app 镜像结束处（0x137EF0）即截止，
因此无法从该文件恢复 NVS 内容或 SPIFFS 文件系统；不能据此推断完整 Flash 的实际内容。

## 4. 段布局（app）

| # | 文件偏移 | 加载地址 | 长度 | 属性 | 用途（实测推断） |
|---|---|---|---|---|---|
| 1 | 0x010020 | 0x3C0E0020 | 0x38E7C | R | DROM：app desc、字符串、Web UI、常量表、PEM |
| 2 | 0x048EA4 | 0x3FC92400 | 0x03544 | RW | DRAM：.data / 已初始化全局 |
| 3 | 0x04C3F0 | 0x40380000 | 0x03C28 | RX | IRAM：向量表、启动、关键代码 |
| 4 | 0x050020 | 0x42000020 | 0xD9848 | RX | IROM：主要代码 + 只读数据 |
| 5 | 0x129870 | 0x40383C28 | 0x0E624 | RX | IRAM：中断/时间关键代码 |
| 6 | 0x137E9C | 0x50000000 | 0x00024 | RX | RTC 段 |

段头之后有 0..15 字节零填充，使追加 SHA-256 落在 16 字节边界；校验和字节紧邻其前。
校验算法为 `0xEF XOR 所有段数据字节`，已对 bootloader 与 app 均验证通过；SHA-256 覆盖
`[镜像起点, 校验和字节]`，也已验证通过。

## 5. 架构与框架证据

- **RISC-V**：IRAM 0x40380000 起始为 `jal` 跳转向量表；入口 0x403804F2 处可见合法函数序言
  `addi sp,sp,-48`，并调用 ROM 函数（如 0x40000010 取 chip id）。
- **ESP-IDF v6.0.2**：app desc 与 bootloader desc 均含该版本号；大量 `//IDF/components/...`
  断言路径字符串；启动日志格式 `ESP-IDF %s 2nd stage bootloader`。
- **C++**：存在 `basic_string::_M_create`、`vector::_M_realloc_append`、`std::string` 相关断言，
  并有 `./main/app_main.cpp`、`./main/settings.cpp`、`./main/display.cpp` 断言文件名。
- **LVGL 9**：`lv_display_create(428,142)`、`lv_display_set_buffers`、`lv_display_set_flush_cb`、
  `lv_timer_handler`、1 ms `lv_tick` 定时器；无经典 v8 `lv_disp_drv_t` 形态。
- **mbedtls**：激活验签路径包含 `mbedtls_pk_parse_public_key` / `mbedtls_pk_verify` 调用形态，
  内嵌 PEM 公钥（179 字节）。
- **esp_http_server**：`httpd_start`、`httpd_register_uri_handler`、`httpd_resp_send`；
  路由 `/api/device`、`/api/status`、`/api/wifi*`、`/api/activation`。
- **FreeRTOS**：任务名 `charger`（栈 0x1000，优先级 8）、`display`（栈 0x2000，优先级 6）、
  `ap_handoff`（栈 0xC00）。

## 6. 未确认/无法确认项

| 项 | 状态 | 原因 |
|---|---|---|
| Flash 加密 / Secure Boot | 未发现证据 | 无加密镜像特征，明文字符串完整；efuse 配置不在文件中 |
| Bootloader 具体配置（日志级别、看门狗等） | 未知 | 无可恢复的 sdkconfig |
| NVS 中保存的 Wi-Fi/激活数据 | 未知 | NVS 分区不在文件内 |
| SPIFFS `storage` 内容 | 未知 | 分区数据不在文件内 |
| 原始 LVGL 精确版本 | 未知 | 仅能确认 9.x API |
| 精确的芯片 revision 需求 | 未解析 | 头部 min/max rev 字段为原始值（0x0003 / 0x00C7），未与 ECO 版本对照 |

## 7. 结论

这是 **ESP32-C3 + ESP-IDF v6.0.2 的 C++ 应用**，工程名 `sw3566_v2`，功能为 140 W 双口
（USB-A / USB-C）快充监控与联网管理：通过 I2C 读取 SW3566 充电控制器遥测，驱动 SPI LCD（LVGL），
提供 Wi-Fi 配网与本地 Web 面板，并使用 ECDSA 离线激活码。
