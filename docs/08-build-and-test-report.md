# 08 构建与测试报告

## 1. 构建环境

| 项 | 值 |
|---|---|
| 目标 | esp32c3 |
| 工具链 | ESP-IDF **v6.1**（`C:\esp\v6.1\esp-idf`）+ riscv32-esp-elf GCC 14.2.0 |
| 构建系统 | CMake + Ninja（IDF 自带） |
| LVGL | 9.3.0（本地有副本，已复制到 `components/lvgl`，MIT） |
| cJSON | IDF 5.5.6 的 `components/json`（MIT，IDF 6.1 已移除该组件） |
| 原工程版本 | ESP-IDF v6.0.2（镜像内证据）；本机无此版本，**未能逐字节复现原构建** |

构建命令（Git Bash 调用 PowerShell 激活 IDF）：

```powershell
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
$env:PYTHONUTF8='1'
cd reconstructed_project
idf.py set-target esp32c3
idf.py build
```

## 2. 构建结果

**成功**。日志：`analysis/logs/idf_build_final.log`（另有 set-target 与多轮失败日志保留）。

| 产物 | 大小 | SHA-256 |
|---|---|---|
| `build/sw3566_v2.bin`（app） | 1,336,464 B（0x146490） | `f95fafef2a475b6609020e9e60bb82c46222ae8e08ba40a5dbd05bde003c27e4` |
| `build/bootloader/bootloader.bin` | 21,152 B | `f8392f6ca8ab2c474c3f6df82bd6b0f58c3a1a80741ebc2fbb960b0a53fcbcf4` |
| `build/partition_table/partition-table.bin` | 3,072 B | `b729568965cc8c23767db8188335f448f2d15125bec3db5b0d2311863c5e9fdc` |

兼容性检查：

- 新 app 镜像 0x146490 < factory 分区 0x2E0000，剩余 56%（由 `idf.py` 的 `check_sizes.py` 打印）。
- 新镜像头解析：chip_id **0x0005（ESP32-C3）**，6 段，入口 0x403805EC，校验和与追加 SHA-256 均通过。
- 分区表与原始固件完全一致：nvs 0x9000/0x6000、phy_init 0xF000/0x1000、factory 0x10000/0x2E0000、
  storage 0x2F0000/0x100000。
- 编译告警数：0（`grep -c "warning:"` = 0）。

### 2.1 与原固件的差异

| 项 | 原固件 | 重建 | 说明 |
|---|---|---|---|
| 构建 IDF | v6.0.2 | v6.1 | 链接布局/库版本不同 |
| app 大小 | 1,212,144 B（0x127EF0） | 1,336,464 B | +10.3% |
| DROM 基址 | 0x3C0E0020 | 0x3C100020 | 链接器差异 |
| 入口 | 0x403804F2 | 0x403805EC | 允许不同 |
| IRAM 分段 | 0x3C28 + 0xE624 | 0xC7C + 0x13DC4 | 编译器/链接差异 |
| LVGL | 版本未知（9.x API） | 9.3.0 | API 兼容 |

因此：**编译成功 ≠ 与原固件行为一致**。未做硬件验证。

## 3. 静态检查

- 全工程 `idf.py build` 编译通过，无编译告警。
- `tests/host/test_logic.cpp` + `src/logic.cpp` 用 esp-clang 21.1.3 做交叉语法检查：

  ```
  clang++ --target=riscv32-esp-unknown-elf -std=c++17 -fsyntax-only \
      -I reconstructed_project/include tests/host/test_logic.cpp reconstructed_project/src/logic.cpp
  ```

  结果：无错误。**未在本机执行**（本机没有可用的宿主 C++ 编译器，也未安装 MSVC/MinGW）。

## 4. 单元测试

### 4.1 已执行：Python 模型/证据测试

`python tests/python/test_logic_model.py` → **82 项全部通过**。覆盖：

- 原镜像 SHA-256、大小、两处镜像校验和与 SHA-256；
- 芯片 ID、app descriptor（工程名/IDF 版本/日期/入口）；
- 协议名指针表逐项与固件比对；
- 端口状态位域解码（在线位、协议位、越界→UNKNOWN）；
- NTC 换算（float32 逐步舍入模型，含 0.5 °C 定点结果）；
- 功率公式与能量积分（3.4 s @ 10 W）；
- 激活消息格式、令牌前缀、公钥长度/哈希/P-256 标识、Base64URL 往返；
- 资源（HTML 长度、哈希、在固件中的逐字节存在）；
- 面板初始化表 118 条、首尾命令、16bpp/MADCTL；
- 设置块 14 字节默认值、版本/亮度/方向/页/时区；
- 状态 JSON 的全部键名。

### 4.2 未执行

- C++ 宿主单元测试（无宿主编译器）。
- 目标板上的 Unity/CTest（无硬件）。
- 端到端 HTTP/UI 测试（无网络设备与屏幕）。

## 5. 构建中修复的问题

1. `CONFIGURE_DEPENDS` 在 IDF 组件脚本模式下非法 → 去掉。
2. IDF 6.1 无 `json` 组件 → 复制 IDF 5.5.6 的 cJSON 组件。
3. LVGL 组件要求 `examples/`、`demos/` 目录与根目录 `lvgl_private.h` → 补齐。
4. mbedtls 4.1 移除公共 `sha256.h` → 改用 PSA `psa_hash_compute`。
5. I2C 句柄类型改名 → `i2c_master_dev_handle_t`。
6. `esp_timer_create_args_t` 指定初始化触发 `-Werror` → 改为零初始化 + 赋值。
7. Git Bash 的 `MSYSTEM` 导致 `idf.py` 静默退出 → 调用前清除，并设 `PYTHONUTF8=1`。
8. 首次 CMake 生成的半成品 `build/` 无法被 `fullclean` 删除 → 手动删除后重建（属本工程产物）。

## 6. 结论

- 离线可完成的编译与测试均已完成且有日志/哈希证据。
- 硬件相关行为（GPIO 电平、屏幕显示、Wi-Fi 连接、I2C 时序、激活码真实校验）**全部未验证**。
- 重建工程是“可维护的等价实现”，不是原始源码，也不是原固件的逐字节替代品。
