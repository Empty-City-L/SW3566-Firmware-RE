# 02 分析环境记录

## 1. 主机与已有工具

| 工具 | 版本 | 路径 | 用途 / 状态 |
|---|---|---|---|
| Windows | 10.0.26200 x64 | — | 分析主机 |
| Git Bash | — | `C:\Program Files\Git\bin\bash.exe` | 命令执行 |
| Python | 3.11.15 | `C:\Espressif\tools\python\python.exe` | 解析脚本、测试 |
| esptool | 4.12.0 | IDF 5.5.6 venv | 镜像头/校验交叉验证 |
| ESP-IDF | v5.5.6 | `C:\esp\v5.5.6\esp-idf` | 备用工具链 |
| ESP-IDF | v6.1 | `C:\esp\v6.1\esp-idf` | 重建工程编译 |
| riscv32-esp-elf GCC | 14.2.0 / 15.2.0 | `C:\Espressif\tools\riscv32-esp-elf` | RISC-V 反汇编/编译 |
| xtensa-esp-elf GCC | 14.2.0 | `C:\Espressif\tools\xtensa-esp-elf` | 用于对照排除 Xtensa |
| esp-clang | 21.1.3 | `C:\Espressif\tools\esp-clang` | 交叉语法检查 |
| Ghidra | 12.1.4 | `C:\Users\foam\Documents\deepseek-harness\default-workspace\ChargeProMax_Reverse\tools\ghidra_12.1.4_PUBLIC` | 反编译（只读复用，未改动） |
| Java | 21.0.12.1 | Oracle JRE | Ghidra 运行 |
| Capstone | 5.0.7 | `toolchain/venv`（隔离） | 独立解码器交叉验证 |
| CMake / Ninja | IDF 自带 | `C:\Espressif\tools\cmake`、`ninja` | 构建 |
| Node.js | v24.18.0 | 系统 | 未使用 |
| Binwalk / radare2 / IDA | 未安装 | — | 未使用 |

说明：

- Ghidra 12.2 曾尝试从 GitHub 官方 release 下载，实测约 20 KB/s（ETA 7 小时），已中止并删除
  半成品压缩包（`toolchain/` 内未保留）。改用本机已有的 Ghidra 12.1.4，运行方式为 headless，
  只在 `analysis/ghidra_project` 内建库，不修改原安装。
- Capstone 通过 `python -m venv toolchain/venv` + `pip install capstone==5.0.7` 安装，来源 PyPI，
  仅用于“反汇编是否对齐”的仲裁。注意其 RISCV 模式需用 `CS_MODE_32`。
- 未安装 binwalk：镜像的“资源”是链接进 DROM 的只读数据，不是文件系统；自定义签名扫描已足够，
  且可以保留精确文件偏移。

## 2. 逆向环境搭建

1. 用 `analysis/scripts/parse_esp_image.py` 解析镜像头、段、app descriptor、分区表、校验和。
2. 将 6 个 app 段按段头声明的 VMA 写成 `analysis/app_segments.elf`（`tools/make_elf.py`），
   `PT_LOAD` 段带 R/RW/RX 权限，`e_entry = 0x403804F2`，使 Ghidra 直接获得正确地址布局。
3. Ghidra headless：

   ```
   analyzeHeadless <proj> SW3566_RE -import analysis/app_segments.elf \
     -processor RISCV:LE:32:default -loader ElfLoader \
     -scriptPath analysis/ghidra_scripts -postScript ExportAnalysis.java
   ```

   - 语言：`RISCV:LE:32:default`（Ghidra 12.1.4 支持 RVC 压缩指令）
   - 分析结果：5,583 个函数；导出 `analysis/functions.json`、`analysis/all_functions.c`
   - 工程：`analysis/ghidra_project`（可继续在 GUI 中打开）
4. 反汇编文本：`riscv32-esp-elf-objdump -D -b binary -m riscv:rv32 --adjust-vma=<VMA>`，
   产物在 `analysis/disassembly/*.lst`。
5. 交叉验证：对入口、函数序言、跳转目标，用 Ghidra 与 objdump 双向核对。

### 2.1 已修正的工具问题（如实记录）

| 问题 | 现象 | 处理 |
|---|---|---|
| objdump 输入偏移错误 | 同一地址 Ghidra 与 objdump 指令差 8 字节 | 初次导出段时误加 8 字节（段头长度）；改为按解析 JSON 的 `data_off` 重新导出，二者完全对齐 |
| Ghidra 脚本编译 | `ghidra.program.model.data.Data` 无法解析 | 改用 `var` 推断，避免显式 import |
| Ghidra 项目目录 | `Directory not found` | 先创建项目父目录，去掉 `-deleteProject` |
| IDF 6.1 缺少 `json` 组件 | CMake 报 unknown component | 将 IDF 5.5.6 的 `components/json`（cJSON，MIT）复制为本工程组件 |
| LVGL 组件缺 `examples/`、`demos/` 目录 | CMake 要求 include 目录存在 | 建空目录；CMake 仅需目录存在，未启用 demo 源 |
| LVGL 缺根目录私有头 | `lvgl_private.h` 找不到 | 补拷 LVGL 根目录 `*.h` |
| mbedtls 4.1 无公共 `sha256.h` | 编译失败 | 改用 PSA：`psa_crypto_init` + `psa_hash_compute(PSA_ALG_SHA_256, ...)`；验签仍用 `mbedtls_pk_verify` |
| IDF 6.1 I2C 句柄改名 | `i2c_master_device_handle_t` 未定义 | 改为 `i2c_master_dev_handle_t` |
| `-Werror=missing-field-initializers` | `esp_timer_create_args_t` 指定初始化缺字段 | 改为零初始化后逐字段赋值 |
| PowerShell 输出 UTF-16 | 日志乱码 | 用 `iconv -f UTF-16LE` 转码后保存 |
| Git Bash 的 MSYSTEM 干扰 idf.py | idf.py 直接退出 | 调用前 `Remove-Item Env:MSYSTEM`，并设 `PYTHONUTF8=1` |

## 3. 可用性结论

- 可完整离线完成：镜像解析、地址映射、反汇编、反编译、字符串/资源提取、源码重建、ESP-IDF 编译、
  纯逻辑离线测试。
- 不可完成（无硬件）：引脚电平、屏幕显示、Wi-Fi 实际连接、I2C 时序、激活码真实验签。
- 环境限制：原工程使用 IDF **v6.0.2**，本机只有 **v6.1** 与 v5.5.6；重建工程使用 v6.1，
  构建结果不能视为与原固件逐字节等价。原 LVGL 精确版本亦未知，重建使用 LVGL 9.3.0。
