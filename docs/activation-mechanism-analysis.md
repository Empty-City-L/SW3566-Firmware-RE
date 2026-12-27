# 激活机制分析（ESP32-C3 / sw3566_v2）

对象固件：`original/SW3566_v2_basic.merged.bin`（SHA-256 `bb250cc6…50997`）
分析方法：Ghidra 12.1.4（RISCV:LE:32:default）反编译 + `riscv32-esp-elf-objdump` 交叉核对
结论级别：静态分析；未连接设备、未读取/修改 Flash、未尝试生成或伪造激活码。

## 0. 一句话结论

固件存在**离线、设备绑定、ECDSA P-256 签名**的激活机制：固件只内置**公钥**，
验证令牌 `ACTB2-<base64url>` 对 `SW3566-V2:BASIC:2:<deviceId>` 的签名；
有效令牌**不在固件中**，运行时保存在 NVS 的 `activation` 键。**固件内不存在可恢复的有效激活码**，
也没有可用的私钥或本地生成算法。

## 1. 相关对象与数据布局

`ActivationService` 全局对象地址 0x3FC92918（BSS，`gp-0x2E0`，gp=0x3FC92BF8）。

| 偏移 | 内容 | 证据 |
|---|---|---|
| +0x00 | `SettingsStore*` | 0x4200D8DE 首句 `*param_1 = param_2` |
| +0x04 | deviceId 字符串数据指针 | 0x4200D8DE 写 `param_1[1]` |
| +0x08 | deviceId 长度 | 0x4200D8DE 写 `param_1[2]`；verify 检查非 0 |
| +0x1C | `activated` 布尔 | 0x4200D2EE 读字节；0x4200D8DE/0x4200D9DC 写 `param_1+7`（int 下标 = +0x1C） |

`SettingsStore`（0x3FC96744）中：

| 偏移 | 内容 | 证据 |
|---|---|---|
| +0x38 | 激活令牌 `std::string` | 0x4200FC66 拷贝；0x4200F862 作为 NVS `activation` 写入 |
| +0x04 | 14 字节设置块 | 见 `docs/03-code-analysis.md` |

## 2. 流程

### 2.1 上电初始化（0x4200D8DE，由 `app_main` 调用）

```
esp_read_mac(ESP_MAC_WIFI_STA)                    // thunk 0x42050262
deviceId = sprintf("%02X%02X%02X%02X%02X%02X")    // 12 字符大写十六进制
tmp = settings.activation_token()                 // 0x4200FBB2，读对象 +0x38
activated = verify(deviceId, tmp)                 // 0x4200D514
activation->flag(+0x1C) = activated
```

失败（MAC 读取失败）仅打日志 `E ... activation: initialize: MAC`，不会崩溃。

### 2.2 激活提交（Web → 0x4200D9DC）

```
POST /api/activation {"token":"ACTB2-..."}   // 处理函数 0x4201163A
   → activate(token)                          // 0x4200D9DC
        if (!verify(token)) return 0x109;     // → 400 invalid_activation_code
        settings.save_activation_token(token) // 0x4200FC66 → 0x4200F862
        flag(+0x1C) = 1
   → 200 {"ok":true}
   → vTaskDelay(250ms); esp_restart()
```

`/api/activation` **不检查**当前是否已激活（否则无法首次激活）；其余业务接口检查。

### 2.3 令牌验证（0x4200D514，970 字节）

按执行顺序：

1. `token.length > 5`（`bgeu`，失败跳到拒绝路径）。
2. `memcmp(token, "ACTB2-", 6) == 0`
   —— 前缀地址 **0x3C0E5594**（反汇编 0x4200D552 载入），长度 6（0x4200D550）。
3. `activation->deviceId.length != 0`（`lw a5,8(s5); beqz`）。
4. Base64URL 解码 `token[6:]`（0x4200D324 构造字符串；随后扫描替换 `-`→`+`、`_`→`/`，
   补 `=` 到 4 的倍数；0x4200D578 起）。
5. 拼接待签消息（0x4200D700–0x4200D73A）：
   - `[0x3C0E564C, 0x3C0E5656)` = `"SW3566-V2:"`
   - append `0x3C0E5658` = `"BASIC"`
   - append `0x3C0E5660` = `":2:"`
   - append `deviceId`
   - 即 **`SW3566-V2:BASIC:2:<12 位 MAC>`**
6. SHA-256：`0x42071D50`，第一个参数 **0x2000009 = PSA_ALG_SHA_256**；
   输出 32 字节，长度检查 `digest_len == 0x20`（0x4200D828）。
7. 解析公钥：`mbedtls_pk_init`（0x4206E640）→ `mbedtls_pk_parse_public_key`
   （0x4206F572），PEM 指针 **0x3C0FB290**，长度 **0xB3 = 179**（0x4200D834–0x4200D844）。
8. 验签：`mbedtls_pk_verify(pk, md_alg=9, hash, 32, sig, sig_len)`（0x4206E76E）。
   在 mbedtls 4.1 中 `MBEDTLS_MD_SHA256 = 0x09`，即 **ECDSA P-256 + SHA-256**。
9. 释放 pk（0x4206E678），失败返回 false；成功返回 true。

失败日志（地址均为 DROM 字符串）：

| 字符串 | VMA | 触发条件 |
|---|---|---|
| `Rejected token prefix/identity: length=%u device=%s` | 0x3C0E55B4 | 长度/前缀/deviceId 检查失败 |
| `Activation Base64 decode failed: -0x%04X` | 0x3C0E55F8 | Base64 解码失败 |
| `Activation hash failed: init=%ld hash=%ld length=%u` | 0x3C0E5664 | psa_hash_compute 失败/长度异常 |
| `Activation signature rejected: result=-0x%04X sig=%u device=%s` | 0x3C0E56A8 | `mbedtls_pk_verify` 失败 |

### 2.4 持久化（0x4200FC66 → 0x4200F862）

- 令牌长度必须 `< 0x101`（256 字符）；
- 拷贝到 `settings+0x38`；
- 调用 `SettingsStore::persist`（0x4200F862），NVS：
  - 命名空间 **`sw3566_v2`**
  - 键 **`activation`**（字符串）
  - 同时写回 `settings`（14 B）、`wifi_count`、`wifi0s/0p…wifi4s/4p`、`ap_pwd`。
- NVS 写入失败时 `activate` 返回底层错误，Web 映射为 **500 `activation_save_failed`**。

## 3. 设备绑定与版本字段

- 绑定标识：**Wi-Fi STA MAC**，12 位大写十六进制，随签名消息一起被哈希/签名。
- 换 MAC（换芯片/改 MAC）后旧令牌必然失效。
- 消息中的 `BASIC` 与 `:2:` 是硬编码字面量（0x3C0E5658、0x3C0E5660），
  不是从设置读取；`edition` 在 Web 上显示的小写 `basic`（0x4200D2F4）。
- 未见 `pro`/其它 edition 的分支；固件只认这一种消息格式。

## 4. 激活状态对功能的影响

`activation_is_activated`（0x4200D2EE，读 +0x1C）共有 10 个调用点：

| 调用函数 | 地址 | 影响 |
|---|---|---|
| `app_main` | 0x4200CC58 | 未激活 → 启动配网 AP；已激活 → 不启动 AP |
| `/api/device` | 0x42010C52 | 仅上报 `activated` 字段（不封锁） |
| `/api/status` | 0x42010D2E | 未激活 → **423 Locked** `device_not_activated` |
| `/api/wifi/scan` | 0x420110AC | 未激活 → 423 |
| `/api/wifi/saved` GET | 0x4201123A | 未激活 → 423 |
| `/api/wifi/saved` DELETE | 0x420113F4 | 未激活 → 423 |
| `/api/wifi` POST | 0x42011502 | 未激活 → 423 |
| `/api/wifi/status` | 0x420119D0 | 未激活 → 423 |
| `DisplayService` | 0x420124F8 | 未激活 → 显示 AP/密码/IP 配网页；已激活 → 仪表页 |
| `DisplayService`（页面构建） | 0x42011DBE | 首页选择/状态文字 |

未受影响：

- **充电与遥测**：`ChargerService` 中没有任何 `is_activated` 调用；I2C 采样、bootstrap、
  能量累计照常运行。
- 显示仍会刷新，只是内容变为配网信息。
- Web 根页面与 `/api/activation` 始终可访问（否则无法激活）。

补充：已激活设备若没有任何已保存 Wi-Fi，固件不会再自动开 AP（`app_main` 只在未激活时开 AP），
此时设备可能只能通过已保存网络访问 —— 这是固件行为，不是分析推断错误。

## 5. “是否存在激活码/授权数据”的核查

| 检查 | 结果 |
|---|---|
| 固件中 `ACTB2-` 出现次数 | 2 次：0x15594 字面量；0x281E0 Web 页面 `placeholder="ACTB2-..."` |
| 长度 ≥80 的 Base64/Base64URL 连续串 | **0 个**（全镜像扫描） |
| 私钥 / HMAC 密钥 / 本地生成函数 | 未发现（`PRIVATE KEY`、`hmac` 均无命中） |
| 固定授权表/白名单 | 未发现 |
| 远程授权 URL / HTTP 客户端 | 未发现（全镜像无 `http://`/`https://`；无 `esp_http_client`；唯一外呼为 SNTP `pool.ntp.org`） |
| 激活绕过分支/调试后门 | 未发现（验签失败路径直接返回 false；无固定令牌比较） |
| 令牌有效期/撤销 | 未发现时间或撤销检查；激活一次后长期有效 |

内置的 179 字节 PEM 是**公钥**（DER 中 OID `1.2.840.10045.3.1.7` = prime256v1），
可公开；它只能验证签名，不能生成签名。

## 6. 安全评估（静态）

- 无法从固件推导私钥，也无法离线生成通过验证的令牌；ECDSA 的安全性依赖厂商私钥保管。
- 令牌与 MAC 绑定，复制到另一台设备无效（除非同时克隆 MAC，属于另一层面的问题）。
- 未见签名算法降级、未见“跳过验签”的编译开关或运行时开关。
- 潜在运维风险（非漏洞）：NVS 被擦除（含 `nvs_flash_erase` 分支）会丢失激活状态；
  无恢复/离线重放机制说明，需重新输入令牌。

## 7. 可信度

| 结论 | 可信度 | 依据 |
|---|---|---|
| 存在激活机制 | 高 | 完整代码路径 + 字符串 + Web 接口 |
| 验证在 0x4200D514 | 高 | 两处调用 + 全部错误分支 |
| ECDSA P-256 / SHA-256 | 高 | PEM 曲线 OID + PSA_ALG_SHA_256 + md_alg=9 |
| 消息格式 | 高 | 0x4200D700–0x4200D73A 直接常量 |
| 令牌存 NVS `activation` | 高 | 0x4200FC66 / 0x4200F862 |
| 签名载荷编码（DER 或 r‖s） | 中 | 固件用 `mbedtls_pk_verify`，按库约定应为 DER；无样本实测 |
| 无远程授权 | 高 | 全镜像无 URL/HTTP 客户端 |
| 无后门/绕过 | 中高 | 静态检查未发现，但无法证明不存在 |
