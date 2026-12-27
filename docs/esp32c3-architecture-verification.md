# ESP32-C3 架构与既有分析可信度复核

日期：2026-10-27
复核对象：`original/SW3566_v2_basic.merged.bin`（SHA-256 `bb250cc6…50997`，未修改）
复核脚本：`analysis/scripts/verify_architecture.py`
完整输出：`analysis/logs/architecture_verification.txt`

## 1. 结论摘要

| 问题 | 结论 | 可信度 |
|---|---|---|
| 目标芯片是否确为 ESP32-C3？ | **是**。bootloader 与 app 镜像头 chip_id 均为 0x0005 | 高（双镜像头） |
| 反汇编是否使用正确 RISC-V 指令集？ | **是**。Ghidra 语言 `RISCV:LE:32:default`，ELF `e_machine=243`，RVC 压缩指令正常解码 | 高（工具自报 + 抽样 200/200） |
| 地址映射是否可靠？ | **是**。合成 ELF 的 6 个 `PT_LOAD` 与镜像段头逐项一致；关键字符串 VMA 与文件字节逐字节一致 | 高 |
| 此前是否错误使用 Xtensa LX7？ | **否**。仅在早期做过一次“对照实验”用 Xtensa 反汇编同一段字节以证明其不是 Xtensa；最终产物全部来自 RISC-V | 高（产物扫描无 xtensa） |
| 现有函数清单/反编译是否可信？ | **基本可信，但须带保留**。5,583 个函数全部落在可执行段；无符号/间接调用仍是限制 | 中高 |

## 2. 证据

### 2.1 芯片身份

```
bootloader@0x0     : chip_id=0x0005 (ESP32-C3) entry=0x403CBF1A  checksum=valid sha256=valid
factory@0x10000    : chip_id=0x0005 (ESP32-C3) entry=0x403804F2  checksum=valid sha256=valid
```

地址空间也与 C3 一致：

- IRAM 0x40380000–0x403E0000
- IROM 0x42000000
- DROM 0x3C000000
- DRAM 0x3FC80000–0x3FCE0000
- ROM 调用目标 0x4000xxxx（C3 ROM 基址）
- RTC 段 0x50000000

### 2.2 指令集

- Ghidra 工程自报：

  ```
  LANGUAGE=RISCV:LE:32:default
  PROCESSOR=RISCV
  ENDIAN=false
  ```

- 合成 ELF：`e_machine = 243 (EM_RISCV)`，`e_entry = 0x403804F2`。
- RVC 指令被正确识别，例如入口：

  ```
  403804f2: c.addi16sp sp,-0x30
  403804f4: c.li a5,0x1
  403804f6: c.swsp ra,0x2c(sp)
  ```

- 用 Capstone 5.0.7（`CS_ARCH_RISCV/CS_MODE_32`）对 200 个函数的入口抽样，200/200 能正常解码。
- 同一段字节用 `xtensa-esp32s3-elf-objdump` 解码得到 `ee.vmulas.s16...` 等不相关向量指令，
  且入口函数序言被破坏 —— 这是“排除 Xtensa”的对照，不是分析结果。

### 2.3 地址映射

`tools/make_elf.py` 按镜像段头生成 6 个 `PT_LOAD`，与解析结果逐项比对：

| 段 | 加载地址 | 长度 |
|---|---|---|
| DROM | 0x3C0E0020 | 0x38E7C |
| DRAM | 0x3FC92400 | 0x3544 |
| IRAM | 0x40380000 | 0x3C28 |
| IROM | 0x42000020 | 0xD9848 |
| IRAM | 0x40383C28 | 0xE624 |
| RTC | 0x50000000 | 0x24 |

全部 `vaddr/filesz` 一致。关键 VMA 与文件字节逐字节校验：

| VMA | 期望内容 | 结果 |
|---|---|---|
| 0x3C0E5EC4 | `vout` | 一致 |
| 0x3C0E564C | `SW3566-V2:` | 一致 |
| 0x3C0E5658 | `BASIC` | 一致 |
| 0x3C0E5660 | `:2:` | 一致 |
| 0x3C0FB290 | `-----BEGIN PUBLIC KEY-----` | 一致 |
| 0x3C0E5594 | `ACTB2-` | 一致（反汇编在 0x4200D552 载入该地址） |

另外，Ghidra 对 `/api/status` 的反编译文本中出现 `&DAT_ram_3c0e5ec4`，与手工换算一致。

### 2.4 既有产物中是否混入 Xtensa 结果

- `analysis/` 下不存在任何 xtensa 反汇编/工程/JSON 文件（`find` 无命中）。
- `analysis/disassembly/*.lst` 均用 `riscv32-esp-elf-objdump` 生成。
- `analysis/functions.json`、`all_functions.c` 来自 Ghidra RISCV 工程。
- 早期只有一次终端内的对照输出，未落盘为分析产物。

因此**不需要重跑反汇编**；旧函数地址与伪代码可继续使用。

### 2.5 函数清单可信度

- 5,583 个函数全部位于可执行段（IRAM/IROM/RTC），0 个落在数据段。
- 关键函数入口的反汇编与反编译一致（如 0x4200D514 的 `addi sp,sp,-0x2E0`、0x420107D4 的
  `c.addi16sp sp,-0x80`）。
- 限制：
  - 无符号表，函数名除 73 个手工命名外均为 `FUN_xxx`；
  - 间接调用/虚函数可能导致调用图缺失边；
  - 库函数未做 FLIRT 签名匹配，语义靠行为推断；
  - 浮点/字符串辅助函数的重建参数可能不完整（Ghidra 软浮点 ROM 调用无法解析原型）。

### 2.6 本轮发现并修正的旧文档错误

`docs/03-code-analysis.md` 曾把 `ACTB2-` 的 VMA 写成 0x3C0E54FE；正确值为 **0x3C0E5594**
（文件 0x15594，反汇编 0x4200D552 载入）。已修正。其余激活相关地址复核无误。

## 3. 对旧分析的影响判定

| 旧产物 | 是否受影响 | 说明 |
|---|---|---|
| 镜像解析/分区/段表 | 不受影响 | 本轮全部复验通过 |
| 字符串与资源提取 | 不受影响 | VMA 映射逐项复验 |
| 函数清单/调用图 | 不受影响（保留间接调用限制） | 全部来自 RISCV Ghidra |
| 反编译伪代码 | 不受影响 | 抽样入口与反汇编一致 |
| `docs/03` 的 `ACTB2-` 地址笔误 | 已修正 | 0x3C0E54FE → 0x3C0E5594 |

## 4. 复核边界

- 未连接设备，未读取/修改任何实体 Flash。
- 未能验证运行时行为；指令是否为“数据误识别为代码”只做了抽样与结构检查，未做全量
  可达性/类型传播验证。
- 原工程使用 ESP-IDF v6.0.2，本机为 v6.1；库函数版本差异可能影响少量地址级结论，不影响应用层逻辑定位。
