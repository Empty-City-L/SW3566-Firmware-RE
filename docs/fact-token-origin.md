# FACT 令牌的来源与适用范围追溯

对象数据：

```
FACT-MEQCIFFUzbw5qjnuUNRbfNzlZeYbVwmdpsS3Kf8fvjsoi/QfAiASB8tEAG8xoILSYwvo6uO7cGXYAjLepzGIAjctsdn9Sw==
```

关联设备 ID：`18DD800CDADC`（= MAC `18:DD:80:0C:DA:DC`）

本轮范围：只读追溯出处与适用范围，不重复已做的全镜像字符串扫描，不修改固件，不连接设备，
不推导私钥、不伪造签名。

---

## 0. 一句话结论

**这组 FACT 数据在本机任何文件、本工程、交付包和当前固件中都不存在**——它是本次会话由使用者
在外部提供的；固件的验证链要求 `ACTB2-` 前缀、唯一一把公钥和固定消息串，FACT 载荷在**前缀检查**
处即被拒，即便强行改前缀也在**签名检查**处失败。因此它不属于当前固件的授权体系，来源目前
**无法确证**，只能确定其格式属于"前缀 + Base64(DER ECDSA P-256 签名)"这一类方案。

---

## 1. 已知来源及证据

### 1.1 数据的出现位置（唯一确定的出处）

| 项 | 结论 | 证据 |
|---|---|---|
| 固件镜像内 | **不存在** | 全镜像（含 UTF-16、反序）无 `FACT`；无长度 ≥80 的 Base64/Base64URL 连续串（`docs/activation-mechanism-analysis.md` §5） |
| 本机文件系统 | **不存在** | 见 §1.2 检索结果 |
| 本工程 / 交付包 | 只存在于**本会话的分析产物**中：`docs/activation-*.md`、`analysis/activation/fact_signature.der`、`analysis/activation/message.bin`、`analysis/logs/activation_verification.txt` | `rg` 命中项全部位于 `SW3566_Firmware_RE_20261026` 自身分析文件 |
| 使用者输入 | **存在**（2026-10-27 会话消息中直接给出） | 会话记录 |

即：**FACT 数据是外部输入，不是从本地任何制品里提取出来的。**

数据自身不含任何可溯源元数据（见 §1.6）。

### 1.2 本地全文检索（负结果）

命令（只读）：

```
rg -uu -F -l "FACT-MEQCI"      "C:/Users/foam/Desktop"  ... 
rg -uu -F -l "MEQCIFFU"        "C:/Users/foam/Documents" ...
rg -uu -F -l "18DD800CDADC"    "C:/Users/foam/Downloads" ...
rg -uu -F -l "ACTB2-" "SW3566-V2" ...
```

覆盖根目录：`Desktop`、`Documents`、`Downloads`、`Documents/deepseek-harness`、`CodeBuddy`、
`EchoTrace`、`xwechat_files`、`.qoder`。

结果：**除本工程外零命中**。`18DD800CDADC` 在本机没有任何文件记录，无法据此确认它对应哪台设备。

检索局限（必须承认）：微信本地库为 SQLCipher 加密、单个 >3–5 MB 的文件、`.docx/.pdf/.zip`
内正文、图片内文字均未被覆盖。

### 1.3 当前固件自身的来源证据（NTFS 备用数据流）

`tools/provenance_check.ps1` → `analysis/logs/firmware_provenance.txt`：

| 文件 | 大小 | 本地创建 | 原始修改时间 | Zone.Identifier |
|---|---|---|---|---|
| `SW3566_v2_basic.merged.bin` | 1,277,680 | 2026-10-26 23:18:24 | 2026-08-06 11:51:55 | `ZoneId=3`，`HostUrl=https://oshwhub.com/` |
| `SW3566_v2_basic.merged.bin.zip` | 773,784 | 2026-10-26 23:18:11 | 2026-10-26 23:18:12 | 同上 |

- `ZoneId=3` = Internet 区域；`HostUrl=https://oshwhub.com/` 说明**固件（及其 zip）从立创开源平台
  下载**。zip 内只有该 bin 和 `__MACOSX`，即由 macOS 侧打包上传。
- 固件哈希始终未变：`bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997`。

对应公开项目（仅作为**产品背景**，不构成 FACT 出处的证据）：

- [140W全协议+彩屏数显+协议开关，这款掌中快充，美翻了！](https://oshwhub.com/eda_uahyxtbgs/project_gsdzbjyi)
  —— 摘要明确写到"**不激活也不影响全协议快充和屏显功能，但没有操控功能**"，与本固件实测的门控
  行为（`/api/status`、`/api/wifi*` 返回 423 `device_not_activated`，充电部分不受影响）完全吻合。
- [基于SW3566H 的140W 双C口全协议快充模块](https://oshwhub.com/chuckyan/project_fzbfskgk)
- [140W，5-28V可调！我花6.8元，做了个这样的快充……](https://www.szlcsc.com/info/16336.html)

用 WebFetch 抓取 oshwhub 项目页**未取得正文**（页面为前端渲染，返回内容只有样式与脚本），
因此"官方是否另有工具/配套程序、其令牌格式是否用 `FACT-`"**未能核实**。

### 1.4 本机其它固件（按要求只做指纹，不做分析）

| 文件 | 大小 | SHA-256 | 芯片架构 | 构建 | 是否含 FACT/ACTB2 |
|---|---|---|---|---|---|
| `Desktop/ChargeProMax-4AC-140_V1.0.bin` | 3,090,144 | `90bc6a8ab6020751a22e23b0bb6560712a9eb8bb34eb3f242f0806210c9a8773` | **ESP32-S3**（Xtensa，app entry 0x40377638） | `project arduino-lib-builder`，IDF `v4.4.7-dirty`，2024-03-05 构建 | 无（也没有 `SW3566`） |

结论：与当前固件不同芯片、不同产品、不同工具链，**不是 FACT 的签发方**。

### 1.5 本机已有的"激活/授权"类程序

| 程序 | 指纹 | 机制 | 能否产出 `FACT-<base64 DER>` |
|---|---|---|---|
| `Desktop/ChargeProMax_激活工具_20261025/`（README + ps1/bat/py） | 目录内 `activation_code.ps1` 等；README 记载"原开发机 SSD 损坏后按固件已验证算法重建" | `activationCode = BE64(SHA256(BE64(deviceId)‖"6392571840619527")[0:8])`，**十进制**输出，盐在固件偏移 0x12583；含真机验证向量 | **不能**：该方案输出一个 20 位内十进制数，不是签名、不含前缀、无 Base64/DER |
| `Downloads/V2.2_授权令牌免费获取工具,禁止商业.exe` | 14,832,128 B，SHA-256 `1c89a234427cc8493315e341bacbd06fee96c7176deaccce91dc096006890d27`，2026-02-17 18:16，**无 Zone.Identifier**（仅 `:$DATA` 流） | 静态字符串扫描未命中 `FACT`/`ACTB2`/`BEGIN PUBLIC KEY`/`prime256`；**未执行**（未知来源可执行文件，遵守不运行原则） | **不确定**：文本段无标记，可能加壳；不能据此判定 |
| `Desktop/ChargeProMax_*` 其余目录/zip | V1.0/V1.1/V1.0-120psram/New_38Hz 等 PlatformIO 工程与仓库快照（`platformio.ini`、`partitions.csv`、构建脚本） | 属 ChargeProMax 产品线，与 SW3566 无关 | 不涉及 |

指纹明细：`analysis/logs/candidate_provenance.txt`（由 `analysis/scripts/provenance_candidates.ps1` 生成）。

### 1.6 FACT 载荷自身能读出什么（不靠前缀推断）

| 属性 | 值 |
|---|---|
| 前缀后的正文 | 96 字符，标准 Base64 字母表（含 `/`，末尾 `==`），非 URL-safe |
| 解码长度 | 70 字节（`analysis/activation/fact_signature.der`，SHA-256 `45708889df6a521ea4540756c6080d6025221692a97fcbe35d918b90841e15f7`） |
| 结构 | `SEQUENCE { INTEGER r(32B), INTEGER s(32B) }` = ECDSA 签名 DER，`r`/`s` 均在 `[1, n-1]`，且为 low-s |
| 元数据 | **无** issuer/组织、无产品名、无版本号、无序列号、无 keyid、无设备 ID、无有效期 |
| 自描述能力 | 只能说明"这是一枚格式正确的 P-256 ECDSA 签名"，**不能**说明谁签的、签的是什么消息 |

因为载荷里不含消息本身，"它签的是什么"只能靠外部约定；这也是来源无法自证的根本原因。

---

## 2. 可能的产品或授权体系（均为假设，未证实）

| # | 假设 | 支持点 | 反证 / 缺口 | 我的判断 |
|---|---|---|---|---|
| H1 | 同一开源作品的**另一版本/另一版本标识**（工程名、edition、消息版本号 ≠ `SW3566-V2`/`BASIC`/`2`）的激活令牌 | 令牌形状与 `ACTB2-` 完全同族：前缀 + Base64(DER)；本固件 DROM 里只有 `BASIC` 一个字面量 | 本机不存在任何 `FACT` 文件的痕迹；没有第二个候选 BIN | 最可能，但需要厂商源码或对应 BIN 才能证实 |
| H2 | 立创开源生态里**同作者/同系列的另一款产品**自建的授权体系 | §1.3 的 oshwhub 项目页证实存在"激活"发放行为（不激活则无操控功能） | 项目页正文抓不到，未看到工具/格式说明 | 可能，待项目页/作者说明 |
| H3 | 第三方"令牌获取工具"产出的**样例/占位/无效**令牌 | 本机确有 `V2.2_授权令牌免费获取工具,禁止商业.exe`（2026-02-17），说明此类工具在流通 | 该 exe 静态扫描无相关标记，未执行；FACT 的 `r`/`s` 是随机值还是真签名无法区分 | 可能，不能排除 |
| H4 | 厂商为**别的设备**（MAC ≠ 18:DD:80:0C:DA:DC）签发的真令牌 | 结构合法、low-s、验签失败——与"签名真但设备不符"完全一致 | 与 H5 在当前证据下不可区分 | 可能 |
| H5 | 人为构造/演示数据（DER 合法、签名随意） | 无需任何私钥即可造出这种字节串；本机无任何签发记录 | 无法证伪 | 可能 |

**没有一项得到证实。** FACT 的出处目前只能记为"外部提供、来源未知"。

---

## 3. 与当前固件不匹配的具体原因

| # | 层次 | 具体原因 | 证据地址 / 实测 |
|---|---|---|---|
| 1 | 前缀 | 固件只接受 `ACTB2-`（长度 6），FACT 前缀直接不匹配，在密码学之前就被拒 | `memcmp` 前缀字面量 VMA **0x3C0E5594**，引用点仅 **0x4200D2FE**、**0x4200D552**；长度参数 0x4200D550 |
| 2 | 镜像内容 | 全镜像无 `FACT`（含 UTF-16、反序），也无任何 Base64 长串 | 见 `docs/activation-mechanism-analysis.md` §5；本轮未重复扫描 |
| 3 | 单一验证路径 | 不存在第二条验签分支或第二把公钥，因此"FACT 走另一条路"在代码上不成立 | `mbedtls_pk_verify` thunk **0x4206E76E** 只被 **0x4200D85E** 引用；PEM **0x3C0FB290** 只被 **0x4200D83C** 引用；verify **0x4200D514** 只被 init **0x4200D8DE** / activate **0x4200D9DC** 调用（`analysis/logs/ghidra_refs.log`） |
| 4 | 密码学 | 对消息 `SW3566-V2:BASIC:2:18DD800CDADC`（SHA-256 = `ddc64d1b…3ff399`），用内置 179 字节 P-256 公钥验签**失败**：Node（DER 与 ieee-p1363 两种编码）+ OpenSSL 3.5.9 双通道一致，对照组（临时密钥自签）通过，说明方法本身有效 | `analysis/logs/activation_verification.txt` |
| 5 | 消息格式 | 已试 15 种消息拼法变体（含大小写、分隔符、版本、deviceId 十进制/裸 MAC 等），**全部无效**，不是"消息串猜错了"这么简单 | 同上（`verify_variants.js` / `verify_variants2.js`） |
| 6 | 编码（**非阻断**，仅体现签发方差异） | FACT 用标准 Base64（`/`、`==`），固件解码器先把 `-`→`+`、`_`→`/` 再按标准表解码，因此标准 Base64 **同样能解出 70 字节**。编码差异只说明它出自另一个编码器，不构成解码失败的原因 | 固件替换逻辑 0x4200D578 起 |
| 7 | 设备绑定 | 消息里的 deviceId 由固件运行时用 **STA MAC** 现算（0x4200D36E，12 位大写十六进制），非本机 MAC 的令牌必然失败；所以"FACT 属于别的设备"与"FACT 无效"在当前证据下**无法区分** | `docs/activation-mechanism-analysis.md` §3 |

---

## 4. 尚未确认的问题

1. **谁签发的** FACT 令牌——公钥指纹、签发方身份、是否为该开源作品作者，全部未知。
2. FACT 对应的**待签消息格式**究竟是什么（工程名 / edition / 版本号 / deviceId 的编码与大小写规则）。载荷不自带消息。
3. FACT 对应的**设备 ID** 是哪一个；`18DD800CDADC` 是否是它的目标设备（本机无此 MAC 的任何记录）。
4. 是否存在**另一版固件**（例如 edition 非 `BASIC`、或前缀为 `FACT-` 的构建），以及它是否在别处。
5. 官方是否发布过**配套算号/发号工具**及其格式说明——oshwhub 页面正文未能抓取，公开文档现状未知。
6. `V2.2_授权令牌免费获取工具,禁止商业.exe` 与该令牌是否有任何关系（静态扫描无结论，且我不会执行它）。
7. FACT 到底是**真实签名**（对某设备/某消息有效）还是**构造出来的合法形状数据**——没有对应公钥前不可判定。
8. 本机的 ChargeProMax 体系（十进制 SHA-256+盐）与 SW3566 体系是否由同一人维护、是否存在版本迁移关系（若迁移，FACT 更可能属于哪一支）。

---

## 5. 下一步需要获取的资料

按"能一锤定音"的程度排序：

| 优先级 | 需要的资料 | 拿到后能确认什么 |
|---|---|---|
| 1 | **签发方公钥**（PEM/DER）或与 FACT 配套的**公钥列表** | 直接离线验签，判定 FACT 真伪。这是唯一能让"FACT 有效"成立的必要条件 |
| 2 | FACT 方案的**待签消息规范**（作者说明/源码/文档） | 与 1 配合即可完成验签；缺 1 时只能证明格式约定 |
| 3 | **FACT 版固件 BIN**（`FACT-` 前缀出现在其 DROM 中） | 证明它属于另一版本，并能直接读出消息拼接规则与公钥，无需作者配合 |
| 4 | 立创开源项目页的**正文/固件源码仓库**（含 README、发号说明） | 确认官方是否有工具与另一版本；说明中若给出公钥即可验签 |
| 5 | FACT 令牌的**取得过程记录**（在哪个页面/工具、输入了什么 ID、什么时间） | 把 §2 的五个假设压缩到一两个；若来自第三方"令牌工具"则 H3 立刻胜出 |
| 6 | 目标设备**真实 MAC** 或已激活设备列表 | 判定 FACT 是否是为别的机器签的（H4） |
| 7 | ChargeProMax 与 SW3566 两条产品线的**授权体系说明** | 判定 FACT 是否属于同作者的第三条产品线 |

在拿到 **1 + 2** 之前，任何"FACT 是可用的激活码"的说法都没有证据支撑；而**把前缀改成 `ACTB2-`
再塞进设备**属于篡改令牌、绕过授权，我不会做，也不建议（实测该操作只会在校验处返回 false，
见 §3 第 4 行）。

---

## 6. 本轮声明

- 原始固件未被修改：SHA-256 仍为 `bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997`（本轮重测）。
- 全程只读：未连接设备，未读写实体 Flash，未烧录，未执行来源不明的 exe。
- 未推导私钥、未伪造签名、未生成可用令牌。
- 本轮新增文件：`docs/fact-token-origin.md`、`analysis/scripts/provenance_candidates.ps1`、
  `analysis/logs/candidate_provenance.txt`。
