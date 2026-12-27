# 激活相关函数清单与调用关系

地址为 app 镜像 VMA（ESP32-C3）。完整机读表还包含在 `analysis/function_map.csv`（73 项）。
“库函数”名称按 mbedtls/PSA 行为推断，未做签名库匹配。

## 1. 应用函数

| 函数（重建名） | 地址 | 大小 | 调用者 | 被调用 | 关键字符串/常量 | 输入 → 输出 / 状态变化 | 可信度 |
|---|---|---|---|---|---|---|---|
| `ActivationService::verify` | 0x4200D514 | 970 | 0x4200D8DE, 0x4200D9DC | 21（含 Base64/字符串/哈希/验签） | `ACTB2-`@0x3C0E5594；`SW3566-V2:`@0x3C0E564C；`BASIC`@0x3C0E5658；`:2:`@0x3C0E5660；PEM@0x3C0FB290；`ACTIVATION_*` 日志 | (obj, std::string token) → bool；不修改状态 | 高 |
| `ActivationService::initialize` | 0x4200D8DE | 254 | 0x4200CC58 (`app_main`) | 9 | `activation`/`initialize`/`MAC` | (obj, SettingsStore*) → err；生成 deviceId，调用 verify，写 `+0x1C` | 高 |
| `ActivationService::activate` | 0x4200D9DC | 104 | 0x4201163A (`POST /api/activation`) | 4 | `activate`/`save token` | (obj, token) → 0 / 0x109 / NVS 错误；成功后置位 `+0x1C` | 高 |
| `ActivationService::is_activated` | 0x4200D2EE | 6 | 10 处（见 §3） | 0 | — | (obj) → byte[+0x1C] | 高 |
| `device_id_string` | 0x4200D36E | 70 | 5 处（Web/显示/app_main） | 2 | `%02X%02X…` | (obj, out*) → 12 字符 deviceId 字符串 | 高 |
| `activation_prefix` | 0x4200D2FE | 10 | 0x42010C52 | 0 | `ACTB2-` | () → `"ACTB2-"` | 高 |
| `edition_string` | 0x4200D2F4 | 10 | 0x42010C52, 0x42010D2E | 0 | `basic` | () → `"basic"` | 高 |
| `settings_save_activation_token` | 0x4200FC66 | 66 | 0x4200D9DC | 4 | — | (settings, token) → err；长度 <256，写 `settings+0x38`，持久化 | 高 |
| `SettingsStore::persist` | 0x4200F862 | 396 | 4 处 | 8 | `sw3566_v2`,`settings`,`wifi_count`,`activation` | 写 NVS：settings/wifi*/ap_pwd/activation | 高 |
| `settings_copy_activation_string` | 0x4200FBB2 | 46 | 0x4200D8DE | 3 | — | (out, settings) → 复制 `settings+0x38` 到临时字符串 | 高 |
| `web_handle_activation_post` | 0x4201163A | 282 | 由 httpd 路由表注册 | 16 | `token`,`invalid_json`,`400 Bad Request`,`invalid_activation_code` 等 | (httpd_req) → 200/400/500；成功后 250 ms 重启 | 高 |

### 1.1 验证函数内部使用的辅助函数

| 函数 | 地址 | 大小 | 作用 | 证据 |
|---|---|---|---|---|
| `string_ctor_range` | 0x4200D324 | 74 | 由 `[begin,end)` 构造 std::string | 被 verify 用于 token[6:] 解码缓冲 |
| `string_append` | 0x4200D4A2 | 62 | `basic_string::append` 包装 | 断言字符串 `basic_string::append` |
| `activation_append_device_id` | 0x4200D452 | 80 | 把 deviceId 追加到消息 | verify 中在 `:2:` 后调用 |
| `string_replace_at` | 0x4200D3B4 | 158 | 字符串扩容/替换 | Base64 补 `=` 时调用 |
| `memcpy_wrapper` | 0x4200D308 | 28 | 1 字节/批量复制 | 多处字符串操作 |
| `buffer_zero` | 0x4200D4E0 | 52 | 清零缓冲区 | verify 中初始化哈希/签名缓冲 |
| `string_copy` | 0x4200D2A6 | 72 | std::string 拷贝 | 多处 |
| `string_alloc` | 0x4200D266 | 64 | `_M_create` 分配 | std::string 内部 |

## 2. 库函数（行为推断）

| 库函数 | 地址 | 大小 | 依据 |
|---|---|---|---|
| `mbedtls_pk_init` | 0x4206E640 | 56 | 被 verify 在解析前调用；0 参数结构体初始化 |
| `mbedtls_pk_parse_public_key` | 0x4206F572 | 322 | 含 `-----BEGIN PUBLIC KEY-----` 等 PEM 字符串；被 verify 以 PEM 指针+0xB3 调用 |
| `mbedtls_pk_verify` | 0x4206E76E | 6（thunk） | 被 verify 以 (pk, 9, hash, 32, sig, len) 调用 |
| `mbedtls_pk_free` | 0x4206E678 | 46 | pk 生命周期收尾 |
| `psa_hash_compute` | 0x42071D50 | 28（thunk） | 参数 `0x2000009`(PSA_ALG_SHA_256)、输入、长度、输出 32、输出长度 |

## 3. `is_activated` 的 10 个调用点

| 调用函数 | 地址 | 行为 |
|---|---|---|
| `app_main` | 0x4200CC58 | 未激活才启动 AP |
| `/api/device` | 0x42010C52 | 上报 activated |
| `/api/status` | 0x42010D2E | 423 |
| `/api/wifi/scan` | 0x420110AC | 423 |
| `/api/wifi/status` | 0x420119D0 | 423 |
| `/api/wifi/saved` GET | 0x4201123A | 423 |
| `/api/wifi/saved` DELETE | 0x420113F4 | 423 |
| `/api/wifi` POST | 0x42011502 | 423 |
| `DisplayService::run` | 0x420124F8 | 配网页 vs 仪表页 |
| `DisplayService` 页面构建 | 0x42011DBE | 首页选择 |

## 4. 调用关系（激活路径）

```
app_main 0x4200CC58
 ├─ 0x4200D8DE initialize(settings)
 │   ├─ esp_read_mac (0x42050262)
 │   ├─ 0x4200FBB2 读 settings.activation
 │   └─ 0x4200D514 verify(obj, token)
 │        ├─ memcmp("ACTB2-")
 │        ├─ 0x4200D324 base64url 文本处理
 │        ├─ 0x4200D4A2 / 0x4200D452 拼 "SW3566-V2:BASIC:2:"+deviceId
 │        ├─ 0x42071D50 psa_hash_compute(SHA-256)
 │        ├─ 0x4206E640 pk_init
 │        ├─ 0x4206F572 pk_parse_public_key(PEM@0x3C0FB290,179)
 │        ├─ 0x4206E76E pk_verify(md=9,hash32,sig)
 │        └─ 0x4206E678 pk_free
 └─ if (!is_activated) 0x4200E1B0 start_provisioning
     └─ 0x420117D2 web_start（注册 9 路由）
          └─ POST /api/activation → 0x4201163A
               └─ 0x4200D9DC activate
                    ├─ 0x4200D514 verify
                    ├─ 0x4200FC66 save_token
                    │    └─ 0x4200F862 NVS persist ("activation")
                    ├─ flag +0x1C = 1
                    └─ (Web) 250 ms 后 esp_restart
```

## 5. 未发现的函数/路径

- 没有本地“生成激活码”的函数（无签名私钥、无 HMAC key、无编码器）。
- 没有远程授权请求函数（无 HTTP 客户端、无 URL）。
- 没有把激活状态写入除 NVS `sw3566_v2/activation` 之外位置的代码。
- 没有 UART/蓝牙激活入口；激活只来自 Web `POST /api/activation`。

## 6. 可信度说明

- 地址、调用关系来自 Ghidra 自动分析 + 手工核对；应用层函数有字符串/常量/断言多重证据。
- 库函数名称是行为推断，不影响“做了什么”的结论。
- 间接调用可能遗漏调用边；上述激活路径均有直接 `jal` 证据，未依赖间接调用。
