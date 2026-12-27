# 06 通信协议分析

## 1. I2C 寄存器协议（SW3566）

### 1.1 传输格式

```
读 8 位：
  START | addr+W | reg | repeated START | addr+R | b0 b1 b2 | STOP
  值 = b1（b0 为回显/状态，b2 未使用）

读 16 位（寄存器 R）：
  hi = read8(R-1); lo = read8(R); value = (hi<<8) | lo

写 8 位：
  START | addr+W | reg | value | STOP

读改写：
  v = read8(reg); write8(reg, (v & ~mask) | (value & mask))
```

- 地址 0x45（7 位），100 kHz，单次超时 100 ms，读失败重试 3 次（间隔 1 ms）。
- 读失败时固件记录“故障寄存器”，日志为 `SW3566 sample failed at register 0x%02x: %s`。

### 1.2 上电初始化序列（bootstrap）

见 `docs/03-code-analysis.md` §4.2 与 `resources/sw3566_bootstrap.csv`。

### 1.3 遥测与状态

| 量 | 寄存器 | 单位/编码 |
|---|---|---|
| VOUT | 0x92/0x93 | mV |
| A 口电流 | 0x94/0x95 | mA |
| C 口电流 | 0x96/0x97 | mA |
| VIN | 0x98/0x99 | mV |
| 芯片温度 | 0x9A/0x9B | 原始值，×10 = 0.1 °C |
| NTC | 0xA0/0xA1 | 原始值，按 Steinhart-Hart 换算 |
| A 口状态 | 0x85 | bit7 在线；bit5:1 协议号；bit0 未被固件读取 |
| C 口状态 | 0x86 | 同上 |

协议号表（21 项，指针表 0x3C0F4A94）：

```
 0 NONE        1 QC2.0      2 QC3.0      3 QC3+       4 SFCP
 5 AFC         6 FCP        7 SCP        8 VOOC1.0    9 VOOC4.0
10 SVOOC2.0   11 TFCP      12 UFCS      13 PE1.0     14 PE2.0
15 PD5V       16 PD HV     17 PD SPR AVS 18 PD PPS   19 PD EPR HV
20 PD AVS     其它 → UNKNOWN
```

### 1.4 派生量

```
power_w = (iA_mA + iC_mA) / 1000 * vout_mV / 1000
energy_wh += power_w * dt_us / 3.6e9      （仅当 iA+iC > 50 mA）
seconds = 累计充电微秒 / 1e6
```

## 2. 设备身份与激活协议

| 项 | 值 | 依据 |
|---|---|---|
| deviceId | STA MAC 的大写十六进制（12 字符） | 0x4200D8DE `%02X%02X...` |
| edition（Web） | `basic` | 0x4200D2F4 |
| edition（签名消息） | `BASIC` | 0x3C0E5658 |
| 令牌前缀 | `ACTB2-` | 0x4200D2FE |
| 令牌载荷 | Base64URL(签名) | `-`→`+`，`_`→`/`，补 `=` |
| 待签消息 | `SW3566-V2:BASIC:2:<deviceId>` | 0x4200D514 拼接 |
| 摘要 | SHA-256 | `mbedtls` 调用形态 |
| 签名算法 | ECDSA P-256 | 公钥 PEM 为 `id-ecPublicKey` + `prime256v1` |
| 公钥位置 | 文件 0x2B290，179 字节 | `resources/activation_public_key.pem` |

该机制只能由持有私钥的一方签发激活码；本分析不包含、也不会生成私钥或伪造令牌。

## 3. HTTP API

服务端口：80（`httpd_config_t` 默认）。响应类型 `application/json`（根路径为 HTML）。
未激活时，除 `/`、`/api/device`、`/api/activation` 外均返回：

```
HTTP/1.1 423 Locked
{"error":"device_not_activated"}
```

### 3.1 GET `/`

返回内嵌单页（`resources/index.html`，25,495 字节，`text/html; charset=utf-8`）。

### 3.2 GET `/api/device`

```json
{
  "edition": "basic",
  "activated": false,
  "deviceId": "AABBCCDDEEFF",
  "activationPrefix": "ACTB2-",
  "profile": "hardware",
  "apSsid": "MyCharger_CDEEFF",
  "apIp": "192.168.4.1"
}
```

证据：0x42010C52。`apSsid` = `MyCharger_` + deviceId 末 5 位。

### 3.3 GET `/api/status`

```json
{
  "valid": true,
  "sequence": 123,
  "sampleAgeMs": 20,
  "consecutiveErrors": 0,
  "telemetryWarnings": 0,
  "charging": true,
  "activated": true,
  "edition": "basic",
  "deviceId": "AABBCCDDEEFF",
  "vout": 20.001,
  "vin": 19.998,
  "power": 65.32,
  "energy": 1.23,
  "seconds": 540,
  "chipTemp": 45.0,
  "ntcTemp": 38.5,
  "ip": "192.168.1.50",
  "webRunning": true,
  "ports": [
    {"online": true, "current": 3.100, "protocol": "PD PPS"},
    {"online": false, "current": 0.000, "protocol": "NONE"}
  ]
}
```

证据：0x42010D2E。`sampleAgeMs` 在无有效样本时为 `-1`；`charging` 阈值为总电流 > 50 mA。

### 3.4 GET `/api/wifi/scan`

```json
{"networks":[{"ssid":"MyAP","rssi":-57,"secure":true}]}
```

失败：`503 Service Unavailable` + `{"error":"wifi_scan_failed"}`。

### 3.5 GET `/api/wifi/status`

```json
{
  "state": "idle|connecting|connected|failed",
  "ssid": "...",
  "ip": "192.168.1.50",
  "error": "wifi_auth_failed|wifi_not_found|wifi_connection_failed|wifi_save_failed|",
  "apActive": true,
  "apShutdownSeconds": 27,
  "hostname": "my-charger-EEFF.local"
}
```

### 3.6 GET `/api/wifi/saved`

```json
{"limit":5,"networks":[{"ssid":"MyAP","connected":true}]}
```

### 3.7 DELETE `/api/wifi/saved`

请求体：`{"ssid":"MyAP"}`

| 情况 | 响应 |
|---|---|
| 成功 | 200 `{"ok":true}` |
| JSON 非法 | 400 `invalid_json` |
| ssid 缺失/空 | 400 `ssid_required` |
| 未记忆 | 404 `wifi_not_remembered` |
| 删除失败 | 500 `wifi_forget_failed` |

### 3.8 POST `/api/wifi`

请求体：`{"ssid":"MyAP","password":"...."}`

| 情况 | 响应 |
|---|---|
| 已发起连接 | 200 `{"state":"connecting"}` |
| ssid 缺失 | 400 `ssid_required` |
| 启动失败 | 400 `connect_failed` |
| JSON 非法 | 400 `invalid_json` |

随后前端每秒轮询 `/api/wifi/status`；连接成功后返回
`{"state":"connected","ssid":...,"ip":...,"hostname":...,"apShutdownSeconds":30}`。

### 3.9 POST `/api/activation`

请求体：`{"token":"ACTB2-...."}`

| 情况 | 响应 |
|---|---|
| 成功 | 200 `{"ok":true}`，250 ms 后重启 |
| 签名错误/前缀错误 | 400 `invalid_activation_code` |
| 保存失败 | 500 `activation_save_failed` |
| JSON 非法 | 400 `invalid_json` |

## 4. Wi-Fi 配网流程

1. 未激活（或需要配网）时启动 AP：SSID `MyCharger_<末5位>`，密码 8 位（默认 `12345678`），
   信道 1，WPA2，IP 192.168.4.1。
2. 手机连接该 AP，访问 `http://192.168.4.1/`，输入激活码 → 设备验签、写 NVS、重启。
3. 激活后页面可扫描并连接路由器：设备切到 APSTA，STA 连接成功后保存凭据（最多 5 组），
   30 秒后关闭 AP，仅保留 STA。
4. 已保存网络在下次上电时自动连接；连接后启用 SNTP（`pool.ntp.org`），时区来自设置（默认 UTC+8）。

## 5. 可信度与限制

- HTTP 路由、方法、JSON 键、错误码：**高**（字符串与分支直接对应）。
- Wi-Fi 重试次数、AP 关闭任务优先级：**中**（由分支/调用参数推断）。
- 签名载荷是 DER 还是原始 64 字节：**未确认**（无有效令牌；固件走 `mbedtls_pk_verify`）。
- SW3566 寄存器业务含义（0x30–0x47、0x70）：**低**（只知道写入值）。
