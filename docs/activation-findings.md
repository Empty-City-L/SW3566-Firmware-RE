# FACT 授权数据分析结论

## 1. 汇总表

| 检查项目 | 结果 | 证据 | 下一步 |
|---|---|---|---|
| 固件架构 | **已确认** | ESP32-C3（chip_id 0x0005）；RISC-V；Ghidra `RISCV:LE:32:default`；`analysis/logs/architecture_verification.txt` | — |
| 公钥位置 | **已确认** | VMA 0x3C0FB290，179 B，PEM，prime256v1；文件 0x2B290；SHA-256 `9731b64f…` | — |
| 验签算法 | **已确认** | 0x4200D514；`psa_hash_compute(0x2000009)`；`mbedtls_pk_verify(md=9,…)`；md=9=SHA-256 | — |
| FACT- 格式 | **已识别** | 前缀 `FACT-` + 96 字符标准 Base64；解码 70 B；`30 44 02 20 r 02 20 s` | 确认数据出处 |
| 数据结构 | **符合** | DER `SEQUENCE{r,s}`，r/s 各 32 B，范围合法、low-s、无多余字节 | — |
| 签名验证 | **无效（对当前固件）** | Node 与 OpenSSL 均失败；对照签名通过；6.4/6 节测试的 15 种消息均失败 | 向厂商索取正确令牌 |
| 设备绑定 | **已确认** | 消息 `SW3566-V2:BASIC:2:<12位MAC>`；MAC 来自 `esp_read_mac` | — |
| 授权来源 | **未找到** | BIN 无 `FACT`；无私钥/签发代码/工具/授权服务器/示例令牌；本地同系列 BIN 也无 | 询问 FACT 来源或联系厂商 |
| 下一步行动 | — | 见 §4 | — |

## 2. 七个问题的直接回答

**1）这组 `FACT-…` 数据究竟是什么格式？**
它是 **`FACT-` 前缀 + 标准 Base64**，解码后是 **70 字节 DER 编码的 ECDSA 签名**
（`SEQUENCE{INTEGER r, INTEGER s}`，r/s 各 32 字节）。不是证书、公钥、私钥或压缩容器。

**2）它与 `ACTB2-…` 是否属于同一授权机制？**
**格式同族，但不是当前固件支持的同一令牌类型。** 两者都是“前缀 + Base64(DER 签名)”，
但当前固件只识别 `ACTB2-`（0x3C0E5594），全镜像没有 `FACT` 字符串或第二条解析路径；
且把前缀改为 `ACTB2-` 后，签名对当前公钥仍然验证失败。它更可能来自另一产品/另一密钥，
或同一密钥的另一消息格式，现有材料无法进一步区分。

**3）这组数据能否通过当前固件的验签？**
**不能。** 两条独立原因：
- 按原样提交：在 `0x4200D514` 的前缀 memcmp 处失败（固件不认 `FACT-`）；
- 去掉/替换前缀为 `ACTB2-`：Base64 与 DER 检查可通过，但在 `mbedtls_pk_verify` 处失败。

**4）失败具体在哪一步？**
- 原样：第 2 步“前缀比较”（0x4200D558 调 memcmp，参照 `ACTB2-`）。
- 强制当作 ACTB2：第 8 步“签名验证”（0x4200D85E 调 `mbedtls_pk_verify`），
  返回非 0；随后打印 `Activation signature rejected`。

**5）设备 ID 是否确实参与签名验证？**
**对 ACTB2 机制：是。** 消息为 `SW3566-V2:BASIC:2:18DD800CDADC`，设备 ID 是签名消息的一部分；
SHA-256 实测 `ddc64d1befcfef0d72c3ca8fd1d460a7ed602072b65f841537832773323ff399`。
**对 FACT：未知**，其消息格式与绑定规则没有证据。

**6）是否找到了合法的授权恢复渠道？**
**没有。** 固件、已提取资源、本机同系列固件中都没有签发端代码、授权工具、示例令牌、
FACT 相关字符串或授权服务器。合法渠道只有厂商（针对该 MAC 签发 `ACTB2-` 令牌）。

**7）现在还缺什么、下一步具体做什么？**
缺少：FACT 的数据出处、与该数据对应的固件/公钥、厂商私钥或正式令牌、以及（可选）设备 NVS 读回。
建议顺序：
1. 先确认 FACT 数据从哪里获得（哪个产品/工具/卖家/网页）；
2. 若目标是本机激活，向厂商申请与 `18DD800CDADC` 绑定的 `ACTB2-` 令牌；
3. 若你本人是签发方，用私钥对上面的 SHA-256 摘要做 P-256 签名（DER + Base64URL + `ACTB2-`）；
4. 拿到任何候选令牌后可发我做离线验签复核（不接触设备）。

## 3. 实际执行的验证命令与关键输出

完整日志：`analysis/logs/activation_verification.txt`

```bash
# 1. 结构解析
python - <<'PY'
import base64
s="FACT-MEQCIFFUzbw5qjnuUNRbfNzlZeYbVwmdpsS3Kf8fvjsoi/QfAiASB8tEAG8xoILSYwvo6uO7cGXYAjLepzGIAjctsdn9Sw=="
raw=base64.b64decode(s[5:]); print(len(raw), raw.hex())
PY
# 70
# 304402205154cdbc…b288bf41f02201207cb44…d1d9fd4b

# 2. Node 验签（固件消息）
node analysis/scripts/verify_activation_token.js "FACT-MEQCI…Sw==" 18DD800CDADC
# DER struct : true
# verify(der) : false
# verify(ieee-p1363) : false

# 3. OpenSSL 独立验签
openssl pkey -pubin -in resources/activation_public_key.pem -text -noout
# ASN1 OID: prime256v1 / NIST CURVE: P-256
openssl dgst -sha256 -verify resources/activation_public_key.pem \
  -signature analysis/activation/fact_signature.der analysis/activation/message.bin
# Verification failure / exit=1

# 4. 验证器自检
node analysis/scripts/control_verify.js
# control verify : true

# 5. 消息变体（15 种）全部 invalid
node analysis/scripts/verify_variants.js
node analysis/scripts/verify_variants2.js
```

关键事实：

- 消息摘要独立复算与既有值一致：`ddc64d1b…ff399`。
- 签名 `r`/`s` 均在 `[1, n-1]`，且 low-s；DER 无冗余字节。
- 对照签名可验证通过 → 失败不是工具/API 误用。

## 4. 重要边界

- 上述“无效”严格指：**对当前固件公钥 + 当前设备消息**无效。
  不能据此断言该签名在其原始签发上下文中无效（可能属于另一把密钥/另一条消息）。
- 未连接设备、未读取/修改 Flash、未烧录、未修改原始 BIN。
- 未生成、未伪造任何厂商签名；未提供绕过授权的方法。
- 结论均来自实际执行；未验证的内容已明确标注为未知。

## 5. 报告文件

| 文件 | 内容 |
|---|---|
| `docs/activation-verification.md` | 公钥/函数/流程/摘要/编码/验签结果 |
| `docs/activation-data-analysis.md` | FACT 数据解码、DER 结构、类型判定 |
| `docs/activation-mechanism.md` | 机制全貌、绑定、存储、失败行为、FACT vs ACTB2 |
| `docs/activation-recovery-options.md` | 已查来源、合法恢复路径、缺失材料 |
| `docs/activation-findings.md` | 本文件（汇总表与最终回答） |
