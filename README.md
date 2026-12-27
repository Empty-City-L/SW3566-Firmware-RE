# SW3566 固件离线逆向与源码重建

本目录是对 `SW3566_v2_basic.merged.bin` 的完整离线分析交付：镜像识别、地址映射、反汇编/反编译、
资源提取、ESP-IDF 工程重建、离线编译与测试。

**没有连接、烧录或修改任何硬件；原始固件保持只读。**

## 关键结论（先读）

1. **芯片不是 ESP32-S3，而是 ESP32-C3**（镜像头 chip_id=0x0005，RISC-V RV32IMC 机器码）。
   任务书的“Xtensa LX7”前提被实测否定，详见 `docs/01-firmware-identification.md`。
2. 固件是 **ESP-IDF v6.0.2** 构建的 C++ 应用，工程名 `sw3566_v2`，版本 `33407b4`，构建于 2026-08-05。
3. 功能：140 W 双口（USB-A / USB-C）快充监控 —— I2C 读取 SW3566 控制器遥测，SPI LCD + LVGL 9
   显示，Wi-Fi 配网 + 本地 Web 面板，ECDSA P-256 离线激活。
4. 已恢复并实现：全部外设引脚、SW3566 初始化/遥测寄存器、功率/能量/NTC 算法、9 条 HTTP 路由、
   激活验签、Web 页面 25,495 字节逐字节提取。
5. 重建工程可完整编译（ESP-IDF v6.1，app 1,336,464 B，分区余量 56%），82 项离线测试通过。
6. **未做硬件验证**，也未声称与原固件行为等价。

## 目录

```
original/            原始固件副本 + SHA256SUMS
docs/                01..10 报告（识别/环境/布局/代码/函数/硬件/协议/资源/构建/评估/限制）
analysis/            解析 JSON、函数表、反编译、反汇编、Ghidra 工程、脚本、日志
resources/           提取资源（Web 页面、公钥、面板/协议/bootstrap CSV）+ 清单
reconstructed_project/  可编译的 ESP-IDF 工程（含 vendored LVGL 9.3 与 cJSON）
tests/               Python 证据测试 + 可移植 C++ 逻辑测试
tools/               ELF 合成脚本
toolchain/           隔离 venv（Capstone），无全局安装
```

## 快速开始

### 重新解析原始固件

```bash
python analysis/scripts/parse_esp_image.py original/SW3566_v2_basic.merged.bin --scan
python tests/python/test_logic_model.py
```

### 编译重建工程

需要 ESP-IDF v6.1（本机 `C:\esp\v6.1\esp-idf`）：

```powershell
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
$env:PYTHONUTF8='1'
cd reconstructed_project
idf.py set-target esp32c3
idf.py build
```

产物：`reconstructed_project/build/sw3566_v2.bin`。烧录命令由 `idf.py` 打印；**本项目未执行烧录**。

### 阅读顺序

1. `docs/01-firmware-identification.md` — 这是什么、证据是什么
2. `docs/02-firmware-layout.md` — 地址/偏移映射
3. `docs/03-code-analysis.md` — 模块与算法（带地址）
4. `docs/05-hardware-interaction.md` / `docs/06-protocol-analysis.md` — 引脚、寄存器、HTTP、激活
5. `docs/08-build-and-test-report.md` — 编译与测试结果
6. `docs/09` / `docs/10` — 恢复程度与限制
7. `docs/esp32c3-architecture-verification.md` — C3 架构与旧产物可信度复核
8. `docs/activation-mechanism-analysis.md` — 激活机制（未激活 423 / 设备绑定 / ECDSA）
9. `docs/activation-recovery-status.md` / `docs/activation-open-questions.md` — 激活码能否恢复、未决问题
10. `docs/activation-verification.md` / `docs/activation-data-analysis.md` — FACT 数据解码与实际验签
11. `docs/activation-mechanism.md` / `docs/activation-recovery-options.md` / `docs/activation-findings.md` — 机制、恢复路径、最终结论
12. `docs/fact-token-origin.md` — FACT 令牌的来源追溯与适用范围（为何与当前固件不匹配）

## 证据索引

| 内容 | 位置 |
|---|---|
| 函数清单（71 项，含可信度） | `analysis/function_map.csv` |
| Ghidra 全量反编译（5,583 函数） | `analysis/all_functions.c` |
| 应用函数单文件 | `analysis/decompilation/app/` |
| 反汇编（bootloader/IRAM×2/IROM） | `analysis/disassembly/*.lst` |
| Ghidra 工程 | `analysis/ghidra_project` |
| 镜像解析 JSON | `analysis/metadata/image_parse.json` |
| 构建日志 | `analysis/logs/` |

## 限制（摘要）

- 无开发板：GPIO、屏幕、Wi-Fi、I2C 时序、真实激活码均未验证。
- 原 IDF v6.0.2 不可得，重建使用 v6.1；LVGL 原版本未知，使用 9.3.0。
- 显示 UI 坐标与页面切换策略仅部分恢复；重建 UI 为近似布局。
- NVS 与 SPIFFS 分区数据不在 BIN 内；SW3566 部分寄存器语义未知。
- 完整清单见 `docs/10-recovery-limitations.md`。

## 公开仓库范围

本仓库收录可公开阅读的逆向报告、重建源码、资源、测试与工具脚本。原始厂商固件、Ghidra 数据库、反汇编中间产物、ELF/二进制段、本地工具链、构建目录和交付压缩包保留在本地工作副本中，不纳入 Git 发布。

