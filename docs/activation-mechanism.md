# 授权机制说明（含 FACT 与 ACTB2 关系判定）

更详细的逐地址分析见 `docs/activation-mechanism-analysis.md` 与 `docs/activation-function-map.md`；
本文按本任务要求给出机制全貌与 FACT 数据定位。

## 1. 整体流程

```
┌──────────────┐   上电     ┌─────────────────────────────────────┐
│ app_main     │──────────▶│ ActivationService::initialize        │
│ 0x4200CC58   │            │ 0x4200D8DE                          │
└──────────────┘            │  读 MAC → deviceId(12 hex)          │
                            │  读 NVS "activation"                │
                            │  verify() 0x4200D514 → flag +0x1C   │
                            └──────────────┬──────────────────────┘
                                           │
                     ┌─────────────────────┴─────────────────────┐
                     │ 未激活                                     │ 已激活
                     ▼                                            ▼
       启动配网 AP (0x4200E1B0)                        正常仪表页
       Web 业务接口 423 Locked                          Web Wi-Fi 配置可用
                     │
                     │ 手机连 AP → 打开 http://192.168.4.1
                     ▼
       POST /api/activation  (0x4201163A)
         → ActivationService::activate (0x4200D9DC)
             → verify (0x4200D514)
             → 保存令牌 NVS "activation"(0x4200FC66→0x4200F862)
             → flag=1
         → 200 {"ok":true} → 250 ms 后重启
```

## 2. 设备绑定规则

- 绑定标识：Wi-Fi STA MAC，由 `esp_read_mac(ESP_MAC_WIFI_STA)` 读取，格式化为
  **12 位大写十六进制**（例：`18DD800CDADC`）。
- 待签消息：**`SW3566-V2:BASIC:2:<deviceId>`**（ASCII，无结尾 NUL）。
- 因此令牌与 MAC 强绑定：换设备/换 MAC 即失效。
- 大小写敏感；`BASIC`、`:2:` 为硬编码字面量。

## 3. 令牌格式与验证

| 项 | 值 |
|---|---|
| 文本格式 | `ACTB2-` + Base64URL(签名) |
| 签名 | DER ECDSA-Sig-Value（`SEQUENCE{r,s}`） |
| 曲线 | P-256（prime256v1） |
| 摘要 | SHA-256（PSA_ALG_SHA_256） |
| 验签 API | `mbedtls_pk_verify(pk, MBEDTLS_MD_SHA256, digest, 32, sig, len)` |
| 令牌长度上限 | 256 字符（0x4200FC66） |

验证失败 → `verify` 返回 false → 激活接口返回 `400 invalid_activation_code`；
启动时验证失败 → 状态保持未激活。

## 4. 授权状态的读取与保存

| 项 | 位置 |
|---|---|
| 内存标志 | `ActivationService +0x1C`（`0x4200D2EE` 读取） |
| 磁盘 | NVS 命名空间 `sw3566_v2`，键 `activation`（字符串，<256 字符） |
| 其他键 | `settings`、`wifi_count`、`wifi0s/0p…wifi4s/4p`、`ap_pwd` |
| NVS 擦除风险 | `SettingsStore::initialize` 在 `NO_FREE_PAGES`/`NEW_VERSION_FOUND` 时会 `nvs_flash_erase`，激活状态随之丢失 |

NVS 分区数据不在 BIN 内，因此无法从固件判断某台设备是否已激活。

## 5. 授权失败后的程序行为

- `app_main`：未激活 → 启动配网 AP（`MyCharger_<末5位>`，密码 `12345678` 或 NVS `ap_pwd`）。
- Web：`/api/status`、`/api/wifi*` 返回 **423 Locked** `device_not_activated`；
  `/`、`/api/device`、`/api/activation` 仍可用。
- 显示：显示 AP SSID/密码/IP 配网提示，而不是仪表数据。
- 充电：**不受影响**，`ChargerService` 没有任何激活检查。
- 已激活但无已保存 Wi-Fi：不再自动开 AP（`app_main` 只在未激活时开 AP）。

## 6. FACT 与 ACTB2 是否属于同一机制？

### 6.1 相同点（格式层）

- 都是“前缀 + Base64”的文本令牌；
- 前缀后的载荷都解码为 **70 字节左右的 DER ECDSA 签名**结构；
- 都可能是某套“离线签名授权”体系的产物。

### 6.2 不同点（固件层）

| 项 | ACTB2 | FACT |
|---|---|---|
| 固件中是否存在该前缀 | 是（0x3C0E5594） | **否（全镜像 0 次）** |
| 固件是否有解析/验签路径 | 是（0x4200D514） | 无 |
| 能否直接提交给当前固件 | 可以进入验签 | 前缀检查即失败 |
| 是否与当前公钥匹配 | 取决于签名 | **实测不匹配** |

### 6.3 判定

**结论：同属“DER ECDSA 签名令牌”这一类格式，但不是当前固件支持的同一令牌类型。**
更准确地说：

1. 当前固件只认 `ACTB2-`，没有 `FACT-` 的解析逻辑；
2. 即使把 FACT 载荷改成 `ACTB2-` 前缀，它对当前公钥的验签仍然失败；
3. 因此无法证明 FACT 与本固件共享同一签发密钥；它更可能来自：
   - 同一厂商另一产品/另一代固件（不同前缀、可能不同密钥），或
   - 同一密钥但消息格式不同（例如另一产品型号/另一字段布局）。

要区分这两种情况，需要 FACT 对应的固件/公钥或签发端信息。

## 7. 结论表

| 问题 | 结论 |
|---|---|
| 是否存在授权机制 | 是，离线 ECDSA P-256 + 设备 MAC 绑定 |
| 验证逻辑位置 | 0x4200D514；启动 0x4200D8DE；提交 0x4200D9DC |
| 状态存储 | NVS `sw3566_v2/activation`；内存 +0x1C |
| FACT 是否被支持 | 否 |
| FACT 与 ACTB2 关系 | 格式同族，但非本固件令牌；签名与当前公钥/消息不匹配 |
| 失败影响 | Web 423、显示配网页、AP 启动；充电不受影响 |
