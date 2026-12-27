# 授权数据离线验签报告

对象固件：`original/SW3566_v2_basic.merged.bin`
SHA-256：`bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997`（未修改）
待验数据：`FACT-MEQCIFFUzbw5qjnuUNRbfNzlZeYbVwmdpsS3Kf8fvjsoi/QfAiASB8tEAG8xoILSYwvo6uO7cGXYAjLepzGIAjctsdn9Sw==`
设备 ID：`18DD800CDADC`（MAC 18:DD:80:0C:DA:DC）

## 1. 结论

- 该数据的载荷是**结构完整的 70 字节 DER ECDSA 签名**（SEQUENCE{INTEGER r, INTEGER s}）。
- 使用**固件内嵌公钥**、按**固件实际消息格式** `SW3566-V2:BASIC:2:18DD800CDADC` 验签：
  **失败**。Node.js 与 OpenSSL 3.5.9 结果一致，且同流程的对照签名验证通过。
- 固件中**不存在** `FACT` 字符串；即使签名有效，`FACT-` 前缀也会在第一步被拒绝。
- 因此：**这组数据不能通过当前固件的激活校验**。

## 2. 公钥来源（复核）

| 项 | 值 | 证据 |
|---|---|---|
| VMA | 0x3C0FB290 | 文件偏移 0x2B290，映射 `VMA = 0x3C0E0020 + (off-0x10020)` |
| 长度 | 179 字节（0xB3） | 验签代码以起止指针相减得到 |
| 内容 | PEM `BEGIN PUBLIC KEY` | 字节逐项校验 |
| 曲线 | prime256v1 / P-256 | DER OID `1a8648ce3d030107`；`openssl pkey -text` 显示 P-256 |
| SHA-256 | `9731b64fb975c2a8d6228536b11d04efa6e7b735d6fb3ce3936ca19ab80aaf93` | `resources/activation_public_key.pem` |
| 公钥点 | 04 || X || Y（65 字节） | DER 91 字节解析 |

该公钥由 `0x4200D514` 在验签时传给 `mbedtls_pk_parse_public_key`（0x4206F572），
参数为 `(ctx, 0x3C0FB290, 0xB3)`（0x4200D834–0x4200D844）。

## 3. 校验函数与流程（复核）

验签主体：**0x4200D514**（970 字节）。调用者只有两处：
- 0x4200D8DE（启动初始化，`app_main` 调用）
- 0x4200D9DC（Web 提交激活时调用）

实际执行顺序：

1. `token.length > 5`（0x4200D546 `bgeu`，边界值 5）。
2. `memcmp(token, "ACTB2-", 6) == 0`：前缀地址 **0x3C0E5594**（0x4200D552 载入）。
3. `activation->deviceId.length != 0`。
4. Base64URL 解码（`-`→`+`、`_`→`/`、补 `=`）。
5. 拼消息：`"SW3566-V2:"`(0x3C0E564C) + `"BASIC"`(0x3C0E5658) + `":2:"`(0x3C0E5660) + deviceId。
6. SHA-256：`0x42071D50`，参数 1 = **0x2000009 = PSA_ALG_SHA_256**；输出 32 字节。
7. `mbedtls_pk_init` → `mbedtls_pk_parse_public_key(PEM,179)`。
8. `mbedtls_pk_verify(pk, md_alg=9, digest, 32, sig, sig_len)`（0x4206E76E）。
   mbedtls 4.1 中 `MBEDTLS_MD_SHA256 = 0x09`。
9. 失败返回 false；成功写 `+0x1C` 标志。

**签名编码要求**：该路径把解码后的整段字节直接交给 `mbedtls_pk_verify`，
mbedtls 期望 **DER 编码的 ECDSA-Sig-Value**（`SEQUENCE{r,s}`）。

## 4. 消息摘要独立计算

```
printf 'SW3566-V2:BASIC:2:18DD800CDADC' | openssl dgst -sha256
SHA2-256(stdin)= ddc64d1befcfef0d72c3ca8fd1d460a7ed602072b65f841537832773323ff399
```

与既有摘要一致。消息中**没有**结尾 NUL、没有额外时间戳/随机数/版本字段：
固件以 `std::string` 长度传入 `psa_hash_compute`。

## 5. 待验数据解析

```
前缀        FACT-（5 字符）
Base64 部分 96 字符，末尾 '=='，标准字母表
解码长度    70 字节
十六进制    304402205154cdbc39aa39ee50d45b7cdce565e61b57099da6c4b729ff1fbe3b288bf41f
            02201207cb44006f31a082d2630be8eae3bb7065d80232dea7318802372db1d9fd4b
DER         30 44 02 20 <r 32B> 02 20 <s 32B>
r = 5154cdbc39aa39ee50d45b7cdce565e61b57099da6c4b729ff1fbe3b288bf41f
s = 1207cb44006f31a082d2630be8eae3bb7065d80232dea7318802372db1d9fd4b
```

- `r`、`s` 均在 `[1, n-1]` 内；`s ≤ n/2`（low-s），可被常见实现接受。
- 结构上完全符合固件对签名的期望（DER、P-256 长度）。
- 但“结构正确”不等于“签名有效”。

## 6. 实际验签结果

### 6.1 Node.js（同一流程）

```
prefix      : FACT-
sig bytes   : 70 30440220…d9fd4b
message     : SW3566-V2:BASIC:2:18DD800CDADC
sha256      : ddc64d1befcfef0d72c3ca8fd1d460a7ed602072b65f841537832773323ff399
DER struct  : true
verify(der) : false
verify(ieee-p1363) : false
```

### 6.2 OpenSSL 3.5.9（独立实现）

```
openssl pkey -pubin -in resources/activation_public_key.pem -text -noout
  Public-Key: (256 bit)  NIST CURVE: P-256

openssl dgst -sha256 -verify resources/activation_public_key.pem \
    -signature analysis/activation/fact_signature.der analysis/activation/message.bin
Verification failure
exit=1
```

### 6.3 验证器自检（排除工具误判）

用临时生成的 P-256 密钥对、同一段消息、同一代码路径签名并验签：

```
control signature bytes: 72
control verify         : true
```

说明 Node 验证流程本身工作正常；失败不是 PEM 解析或 API 用法问题。

### 6.4 消息假设测试（仅限有证据依据的少量变体）

| 假设消息 | 结果 |
|---|---|
| `SW3566-V2:BASIC:2:18DD800CDADC` | 无效 |
| 末尾追加 NUL | 无效 |
| 设备 ID 小写 | 无效 |
| `:1:` / `:0:` schema | 无效 |
| edition `PRO` | 无效 |
| MAC 带冒号 | 无效 |
| 全小写消息 | 无效 |
| 消息含 `FACT:` | 无效 |
| 仅 deviceId / 无 schema | 无效 |
| `FACT` edition / 含 `ACTB2-` 前缀 | 无效 |

注意：这只排除了**已测试的消息候选**；无法据此推断签名对其“本来的消息”是否有效。

## 7. 失败点判定

- **按原样提交**：在 0x4200D514 第 2 步（前缀 memcmp）失败——固件只认 `ACTB2-`，
  且全镜像无 `FACT` 字符串，没有第二条解析路径。
- **若人为把前缀改为 `ACTB2-`**：可通过前缀/长度/Base64/DER 检查，但在
  `mbedtls_pk_verify`（第 8 步）失败。
- 因此失败不是编码、长度或 DER 结构问题，而是**密钥或消息不匹配**。

## 8. 结论边界

- 无法证明该签名“整体无效”：它可能是另一把私钥、另一条消息（另一设备/另一产品）的合法签名。
- 可以确定的是：**它不能用于当前固件的当前设备**。
- 设备 ID 是否参与其签发：如果使用 ACTB2 消息格式，则参与；FACT 方案未知。


## 9. 追加复核（2026-10-27）：是否存在第二套授权路径

针对“FACT 是否可能由另一条代码路径处理”做了全量交叉引用复核：

| 检查 | 结果 |
|---|---|
| 固件是否被替换 | 否。SHA-256 仍为 `bb250cc6…50997`，大小 1,277,680 |
| `FACT` 字符串（ASCII/小写/UTF-16LE/反序） | 均 **0** 次 |
| 全部“短横线前缀”字面量 | 仅 `ACTB2-` 属于授权前缀；其余为 RTOS/TCB/TIME/KEY/AES/WPA 等库文本 |
| `ACTB2-`（0x3C0E5594）交叉引用 | 仅 2 处：`activation_prefix`（0x4200D2FE）与 `verify`（0x4200D552） |
| PEM 公钥（0x3C0FB290）交叉引用 | **仅 1 处**：`verify`（0x4200D83C） |
| 消息字面量 0x3C0E564C/5658/5660 交叉引用 | 各 **仅 1 处**，全部在 `verify` 内 |
| `mbedtls_pk_verify` thunk（0x4206E76E）交叉引用 | **仅 1 处**：`verify`（0x4200D85E）；其真实实现 0x4206E706 也仅被该 thunk 调用 |
| `verify`（0x4200D514）交叉引用 | 仅 2 处：`initialize`（0x4200D9CC）与 `activate`（0x4200D9E8） |
| Web 端是否改写/接受 FACT | 否。JS 原样 POST `{token}`，占位符仅 `ACTB2-...` |
| 使用 `token` 字符串的函数 | 仅 `/api/activation` 处理函数 0x4201163A |
| 其它 PEM | 镜像内另有 2 个 PEM 头字符串，属 mbedtls 解析器/测试数据；应用只引用 0x3C0FB290 |
| x509 侧的 `pk_parse_public_key` 调用 | 0x420BAE16（证书解析库路径），不构成激活入口 |

结论：固件中**只有一条**激活验签路径，且只接受 `ACTB2-`。不存在隐藏的 `FACT` 解析器、
第二把 P-256 授权公钥或第二个签名验证调用点。此前的验签结论不变。

证据文件：`analysis/logs/ghidra_refs.log`（交叉引用）、`analysis/logs/activation_verification.txt`（验签）。
