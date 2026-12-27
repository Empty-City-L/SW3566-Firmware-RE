# sw3566_v2 — 重建工程

这是从 ESP32-C3 固件 `SW3566_v2_basic.merged.bin` 重建的 ESP-IDF 工程，不是原始源码。

## 构建系统

- ESP-IDF v6.1（原固件为 v6.0.2）
- 目标：`esp32c3`，4 MB Flash（DIO/80 MHz）
- 分区表：从原固件逐项复制（nvs / phy_init / factory / storage）
- 依赖：ESP-IDF 自带组件 + vendored `components/lvgl`(9.3.0) + `components/json`(cJSON)

## 编译

```powershell
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
$env:PYTHONUTF8='1'
cd reconstructed_project
idf.py set-target esp32c3
idf.py build
```

已验证产物：app 0x146490 字节，factory 分区剩余 56%。

## 目录

```
main/CMakeLists.txt, main/include/web_index_html.hpp（从固件提取的页面）
src/             app_main.cpp settings.cpp activation.cpp charger.cpp network.cpp web.cpp display.cpp logic.cpp
include/sw3566/  对应头文件 + board.hpp（引脚/面板常量）
components/      lvgl、json
partitions.csv   原固件分区表
sdkconfig.defaults
```

## 模块与证据对应

| 文件 | 对应固件地址 | 说明 |
|---|---|---|
| `src/app_main.cpp` | 0x4200CC58 | 启动顺序与失败日志 |
| `src/settings.cpp` | 0x4200FE9E / 0x4200F7C6 / 0x4200F862 | NVS、14 字节块、校验 |
| `src/activation.cpp` | 0x4200D514 / 0x4200D8DE / 0x4200D9DC | ECDSA P-256 验签、持久化 |
| `src/charger.cpp` | 0x4201035E..0x420107D4 / 0x4200DAD8 | I2C、bootstrap、采样、能量积分 |
| `src/network.cpp` | 0x4200E0F6 / 0x4200E6B4 / 0x4200EC92 / 0x4200F38C | AP/STA、SNTP、AP 关闭 |
| `src/web.cpp` | 0x42010C02..0x420117D2 | 9 条 HTTP 路由与 JSON |
| `src/display.cpp` | 0x42011E96 / 0x420124F8 / 0x42012EF8 | SPI 面板、背光、LVGL 9 |
| `src/logic.cpp` | — | 纯逻辑（协议名、NTC、功率、能量、Base64URL） |

## 硬件常量（`include/sw3566/board.hpp`）

I2C0：SDA=4，SCL=5，SW3566 地址 0x45，100 kHz。
SPI2：SCLK=0，MOSI=1，CS=6，DC=10，RST=3，BL=7，40 MHz。
面板：428×168 RAM 窗口，LVGL 画布 428×142；背光 LEDC timer0/ch0，5 kHz，13 bit。

## 待确认清单（TBD）

1. 面板型号与可视行数（168 vs 142）、RGB 顺序、是否需要字节交换。
2. UI 精确布局、字体字号、页面切换/自动轮播策略。
3. SW3566 寄存器 0x30–0x33、0x43–0x47、0x70 的真实语义。
4. 激活签名编码（DER 或 r||s）——需一个有效令牌验证。
5. Wi-Fi 重试次数/退避（当前实现：3 次、1 s）。
6. I2C 时序与内部上拉在实物板上的可用性。
7. 原 IDF v6.0.2 / 原 LVGL 版本差异对行为的影响。

## 测试

```bash
python ../tests/python/test_logic_model.py          # 82 项，基于固件字节
# C++ 宿主测试（需自备编译器）：
# g++ -std=c++17 -I include ../tests/host/test_logic.cpp src/logic.cpp -o test_logic
```

## 与原始固件的差异

- 构建使用 IDF v6.1 而非 v6.0.2，链接布局与体积不同。
- display UI 为近似布局；文本/格式串一致。
- 未实现原固件中不存在的功能（OTA、SPIFFS）。
- 未做硬件验证，烧录后需按 `docs/10-recovery-limitations.md` 逐项确认。
