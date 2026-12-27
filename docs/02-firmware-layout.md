# 02 固件布局与地址映射

（编号沿用任务书；本文件是“阶段 3”的布局报告，环境报告见 `02-analysis-environment.md`。）

## 1. 文件到地址的映射

拼接镜像按 Flash 偏移直接对应文件偏移：

| Flash/文件偏移 | 内容 | 地址（VMA） |
|---|---|---|
| 0x000000 | bootloader 镜像头 | — |
| 0x000018 | bootloader 段 1（DRAM 0x3FCD5830） | 0x3FCD5830 |
| 0x00157C | bootloader 段 2（IRAM 0x403CBF10） | 0x403CBF10 |
| 0x002264 | bootloader 段 3（IRAM 0x403CE710） | 0x403CE710 |
| 0x00523F | bootloader 校验和；0x5240..0x525F SHA-256 | — |
| 0x005260–0x007FFF | 填充（0x00/0xFF） | — |
| 0x008000 | 分区表（4 项 + EB EB MD5 项） | — |
| 0x008080–0x008FFF | 表后保留/填充 | — |
| 0x009000–0x00EFFF | nvs（文件内为空白/未提供） | — |
| 0x00F000–0x00FFFF | phy_init（未提供） | — |
| 0x010000 | factory app 镜像头 | — |
| 0x010020 | app 段 1 | 0x3C0E0020 |
| 0x048EA4 | app 段 2 | 0x3FC92400 |
| 0x04C3F0 | app 段 3 | 0x40380000 |
| 0x050020 | app 段 4 | 0x42000020 |
| 0x129870 | app 段 5 | 0x40383C28 |
| 0x137E9C | app 段 6 | 0x50000000 |
| 0x137ECF | app 校验和 | — |
| 0x137ED0–0x137EEF | app SHA-256 | — |
| 0x137EF0 | 文件结束 | — |

地址换算（用于任意文件偏移 f 求 VMA）：

```
VMA = 段.load_addr + (f - 段.data_off)
```

DROM 常用换算：`VMA = 0x3C0E0020 + (f - 0x10020)`；IROM：`VMA = 0x42000020 + (f - 0x50020)`。
本报告中所有“0x3C0Fxxxx”字符串地址均由该公式得到，并经 Ghidra 交叉验证。

## 2. 段的用途

| 段 | 内容 | 依据 |
|---|---|---|
| 1 DROM 0x3C0E0020 | app descriptor、全部 C 字符串、Web UI、协议名指针表、面板初始化表、PEM 公钥、浮点常量 | 字符串与常量均在此段命中 |
| 2 DRAM 0x3FC92400 | 已初始化全局（.data） | RW 标志；Ghidra 数据引用 |
| 3 IRAM 0x40380000 | 向量表（`jal` 表）、启动与高频代码 | 首 4 字节 `6f 00 20 10` = `j 0x40380020` |
| 4 IROM 0x42000020 | 应用与 IDF 库的主代码（含 main 组件） | 应用函数集中在 0x4200B000–0x42013300 |
| 5 IRAM 0x40383C28 | 追加的 IRAM 代码（与段 3 地址连续） | 段头声明 |
| 6 RTC 0x50000000 | RTC 段 0x24 字节 | 段头声明 |

## 3. 运行时全局对象（BSS）

由 `app_main`（0x4200CC58）传参恢复：

| 对象 | 地址 | 说明 |
|---|---|---|
| s_display | 0x3FC96530 | DisplayService |
| s_web | 0x3FC965E8 | WebService |
| s_network | 0x3FC96600 | NetworkService |
| s_charger | 0x3FC966C8 | ChargerService |
| s_settings | 0x3FC96744 | SettingsStore |
| s_activation | 0x3FC92918 | ActivationService（`gp-0x2E0`，gp=0x3FC92BF8） |

这些地址位于 DRAM 段之外（BSS，不占文件空间），仅用于解释代码，不是固件内容。

## 4. 已知与未知

已确认：

- 所有 6 个段的文件偏移、VMA、长度、权限。
- 两处镜像校验和与 SHA-256 覆盖范围，均实测验证。
- 分区表 4 项及 MD5 项，MD5 实测一致。
- app descriptor 全部字段。

未确认：

- nvs/phy_init/storage 分区的内容（文件未包含）。
- BSS 的完整大小与堆布局（链接脚本不在镜像内；只能从代码引用推断）。
- 芯片 revision 与 ECO 的具体对应关系（头部 min/max rev 为原始字段）。
- 是否存在安全启动/Flash 加密（无证据，但无法仅凭该镜像排除 efuse 侧配置）。
