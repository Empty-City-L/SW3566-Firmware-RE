# FACT 授权数据格式分析

输入：

```
FACT-MEQCIFFUzbw5qjnuUNRbfNzlZeYbVwmdpsS3Kf8fvjsoi/QfAiASB8tEAG8xoILSYwvo6uO7cGXYAjLepzGIAjctsdn9Sw==
```

## 1. 字符串结构

| 项 | 值 |
|---|---|
| 总长度 | 101 字符 |
| 前缀 | `FACT-`（5 字符，ASCII） |
| 其余部分 | 96 字符 |
| 字符集 | `A–Z a–z 0–9 + / =`（标准 Base64，非 URL-safe） |
| 填充 | 末尾 `==`，符合 4 的倍数 |
| 空白/换行/隐藏字符 | 无 |
| 截断迹象 | 无（Base64 长度与填充自洽） |

前缀在固件中的出现次数：**0**（全镜像检索 `FACT`、`FACT-`、`MEQCI` 均为 0）。
固件只认 `ACTB2-`（字面量 0x3C0E5594）和 Web 占位符 `ACTB2-...`。

## 2. Base64 解码

```
payload = base64_decode(s[5:])          # 96 chars -> 70 bytes
hex     = 304402205154cdbc39aa39ee50d45b7cdce565e61b57099da6c4b729ff1fbe3b288bf41f
          02201207cb44006f31a082d2630be8eae3bb7065d80232dea7318802372db1d9fd4b
```

- 解码长度 **70 字节**，无多余尾随字节。
- 固件的令牌长度上限为 256 字符，`ACTB2-` + 96 = 102 字符，不超限。

## 3. ASN.1 / DER 解析

```
30 44                          SEQUENCE, length 0x44 = 68
   02 20 <32 bytes>            INTEGER r = 0x5154cdbc…8bf41f
   02 20 <32 bytes>            INTEGER s = 0x1207cb44…d9fd4b
```

| 检查 | 结果 |
|---|---|
| 顶层标签 | `SEQUENCE`（0x30） |
| 总长度自洽 | 是（2 + 68 = 70） |
| 字段数量/类型 | 2 个 INTEGER，各 32 字节 |
| 是否含 OID / BIT STRING / 时间 | 否 |
| 是否含版本号或额外封装层 | 否 |
| r、s 范围 | 均在 `[1, n-1]` 内（P-256 阶） |
| low-s | 是（s ≤ n/2） |
| 余留字节 | 无 |

### 3.1 数据类型判定

这是 **ECDSA 签名（DER 编码的 `SEQUENCE{r,s}`）**，不是：

- 证书（无 TBSCertificate 结构/OID/有效期）；
- 公钥（无 SubjectPublicKeyInfo / BIT STRING）；
- 私钥（无 ECPrivateKey 结构）；
- 压缩/加密容器（无通用压缩头，DER 完全自洽）。

仅从签名本身**无法确定曲线**：`r`、`s` 各 32 字节与任意 256 位曲线兼容
（P-256、secp256k1、brainpoolP256 等）。固件要求的是 P-256。

## 4. 与固件格式要求的匹配度

| 固件要求（0x4200D514） | FACT 数据 | 匹配 |
|---|---|---|
| 总长 > 5 | 101 | 是 |
| 前缀 == `ACTB2-` | `FACT-` | **否** |
| 余下部分 Base64URL（`-_` 会替换） | 标准 Base64 | 可解码（`+`/`/` 原样保留） |
| 解码结果作为 mbedtls 签名（DER） | 70 B DER SEQUENCE{r,s} | 是 |
| 曲线 P-256（由公钥决定） | 未标注曲线，长度兼容 | 不确定 |
| 长度上限 < 256 字符 | 101 | 是 |

结论：**编码与签名结构符合固件对“签名载荷”的期望，但前缀不符合；
即使忽略前缀，签名本身也未通过固件公钥验证。**

## 5. 可能的其它解释（均无证据支持）

| 假设 | 判定 |
|---|---|
| 另一产品线的 ECDSA 授权令牌 | 可能（FACT 前缀 + 同构签名），未验证 |
| 另一把私钥签发的同格式令牌 | 可能，无法用现有公钥验证 |
| 同一把密钥、但消息不是 ACTB2 格式 | 可能，消息未知 |
| 其它 256 位曲线签名 | 结构可能，固件只支持 P-256 |
| 证书/公钥/密钥材料 | 否（DER 结构不符） |
| 被截断/编码损坏的数据 | 否（Base64 与 DER 均自洽） |

## 6. 证据与复现

- 解码/解析：见 `analysis/logs/activation_verification.txt` 与
  `analysis/scripts/verify_activation_token.js`。
- 原始签名副本：`analysis/activation/fact_signature.der`（70 字节）。
- 原始消息副本：`analysis/activation/message.bin`。

## 7. 重要提醒

Base64 解码成功、DER 结构正确，**都不代表签名有效**。本数据的最终判定必须依赖第 4 节的
实际验签结果：对当前固件公钥与当前设备消息**验证失败**。
