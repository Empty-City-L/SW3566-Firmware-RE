# 04 函数清单与调用关系

## 1. 统计

- Ghidra 自动识别函数总数：**5,583**
- 应用代码区（0x4200B000–0x42013300）函数：**184**
- 已人工命名并给出用途/证据的函数：**71**（完整机读表：`analysis/function_map.csv`）
- 反编译全文：`analysis/all_functions.c`；应用函数单文件：`analysis/decompilation/app/`
- Ghidra 工程：`analysis/ghidra_project`（RISCV:LE:32:default）

可信度定义：
- **confirmed**：有字符串/断言/直接常量/调用链多重证据
- **inferred**：由调用关系与行为推断，未见直接字符串

## 2. 关键函数表（按地址）

| 名称 | 地址 | 大小 | 调用者 | 被调用 | 用途/证据 | 可信度 |
|---|---|---|---|---|---|---|
| `app_main` | 0x4200cc58 | 612 | 1 | 19 | assert strings "void app_main()", "./main/app_main.cpp" | confirmed |
| `std_string_assign_helper` | 0x4200d266 | 64 | 3 | 2 | std::string internals | inferred |
| `std_string_copy` | 0x4200d2a6 | 72 | 9 | 1 | string copy helper | inferred |
| `edition_string_basic` | 0x4200d2f4 | 10 | 2 | 0 | returns "basic" literal | confirmed |
| `activation_prefix` | 0x4200d2fe | 10 | 1 | 0 | returns "ACTB2-" literal | confirmed |
| `device_id_from_mac` | 0x4200d36e | 70 | 5 | 2 | formats "%02X%02X..." | confirmed |
| `activation_append_device_id` | 0x4200d452 | 80 | 2 | 2 | appends device id to signature message | inferred |
| `string_append` | 0x4200d4a2 | 62 | 1 | 2 | calls basic_string::append path | confirmed |
| `activation_verify_signature` | 0x4200d514 | 970 | 2 | 21 | Base64/signature logs, embedded ECDSA key | confirmed |
| `activation_initialize` | 0x4200d8de | 254 | 1 | 9 | esp_read_mac, device id, verify stored token | confirmed |
| `activation_activate` | 0x4200d9dc | 104 | 1 | 4 | persists token, logs save token | confirmed |
| `charger_start` | 0x4200da58 | 70 | 1 | 1 | creates task "charger" 0x1000 prio 8 | confirmed |
| `charger_telemetry_snapshot` | 0x4200da9e | 58 | 2 | 3 | copies sample struct under mutex | inferred |
| `charger_sampling_task` | 0x4200dad8 | 628 | 1 | 9 | SW3566 warning logs, energy integration | confirmed |
| `charger_task_entry` | 0x4200dd4c | 8 | 0 | 1 | 8-byte thunk to 0x4200DD54 | confirmed |
| `charger_run_loop` | 0x4200dd54 | 274 | 2 | 1 | task body | inferred |
| `network_ap_handoff_task` | 0x4200e010 | 230 | 0 | 6 | waits AP deadline, disables AP | confirmed |
| `network_configure_ap` | 0x4200e0f6 | 186 | 2 | 7 | assert "APSTA mode" | confirmed |
| `network_start_provisioning` | 0x4200e1b0 | 124 | 2 | 3 | "Setup AP started" | confirmed |
| `network_ap_active` | 0x4200e2f4 | 38 | 1 | 2 | returns AP-active flag | inferred |
| `network_ap_ip` | 0x4200e34e | 98 | 2 | 3 | formats "%d.%d.%d.%d", 192.168.4.1 | inferred |
| `network_start_sntp` | 0x4200e3da | 154 | 1 | 9 | "SNTP initialization failed", TZ string | confirmed |
| `network_connect` | 0x4200e6b4 | 402 | 2 | 12 | STA config + connect; wifi_connection_failed | confirmed |
| `network_status` | 0x4200e846 | 314 | 3 | 6 | idle/connecting/connected/failed + ip/ssid/error | confirmed |
| `network_sta_connected_handler` | 0x4200ec92 | 258 | 0 | 11 | save creds, 30 s AP deadline, SNTP | confirmed |
| `network_scan` | 0x4200efa8 | 812 | 2 | 19 | Wi-Fi scan logs | confirmed |
| `network_initialize` | 0x4200f38c | 878 | 1 | 23 | MyCharger_ SSID, event loop, wifi init | confirmed |
| `settings_validate` | 0x4200f7c6 | 130 | 1 | 0 | version==2, brightness 10..100, tz bounds | confirmed |
| `settings_persist` | 0x4200f862 | 396 | 4 | 8 | writes settings blob and wifi keys | inferred |
| `settings_read_string` | 0x4200f9ee | 180 | 1 | 4 | NVS string read helper | inferred |
| `settings_forget_network` | 0x4200fcfe | 178 | 1 | 6 | ESP_ERR_NOT_FOUND -> wifi_not_remembered | confirmed |
| `settings_load` | 0x4200fe9e | 540 | 1 | 17 | NVS "sw3566_v2"/"settings"/wifi0s..p | confirmed |
| `settings_initialize` | 0x420100ba | 118 | 1 | 6 | assert "esp_err_t SettingsStore::initialize()" | confirmed |
| `settings_save_wifi` | 0x42010130 | 468 | 1 | 13 | saves ssid/pwd on STA connect | confirmed |
| `protocol_name` | 0x42010304 | 32 | 2 | 0 | 21-entry pointer table at 0x3C0F4A94 | confirmed |
| `charger_add_device` | 0x42010324 | 58 | 1 | 1 | I2C device 0x45 @100 kHz | inferred |
| `sw3566_read_reg8` | 0x4201035e | 140 | 4 | 2 | 3-byte transceive, 3 retries, fault register | confirmed |
| `sw3566_write_reg8` | 0x420103ea | 40 | 3 | 1 | transmit {reg,val} | inferred |
| `sw3566_modify_reg8` | 0x42010412 | 72 | 3 | 2 | read-modify-write helper | inferred |
| `sw3566_bootstrap_port_a` | 0x4201045a | 116 | 1 | 2 | 0x31/0x43..0x45 calibration | inferred |
| `sw3566_bootstrap_commit` | 0x420104ce | 14 | 1 | 1 | sets 0x70 bit6 | inferred |
| `charger_bootstrap` | 0x420104dc | 612 | 1 | 8 | fixed register sequence + failure log | confirmed |
| `sw3566_read_reg16` | 0x42010740 | 82 | 2 | 1 | reads reg-1/reg, big-endian combine | confirmed |
| `sw3566_read_aux` | 0x42010792 | 66 | 1 | 1 | aux read with warning bit | inferred |
| `charger_read_sample` | 0x420107d4 | 700 | 1 | 8 | reads 0x93/0x95/0x97/0x99/0x9B/0xA1/0x85/0x86 | confirmed |
| `web_send_json` | 0x42010ac2 | 96 | 9 | 6 | application/json response | confirmed |
| `web_send_error` | 0x42010b22 | 70 | 7 | 4 | status line + {"error":code} | inferred |
| `web_read_json_body` | 0x42010b68 | 130 | 3 | 4 | httpd_req_recv + cJSON parse | inferred |
| `web_register_route` | 0x42010bea | 24 | 1 | 1 | httpd_register_uri_handler wrapper | inferred |
| `web_initialize` | 0x42010c02 | 42 | 1 | 0 | stores 4 service pointers | inferred |
| `web_handle_device` | 0x42010c52 | 220 | 0 | 11 | /api/device JSON keys | confirmed |
| `web_handle_status` | 0x42010d2e | 894 | 0 | 17 | /api/status JSON keys, 423 Locked | confirmed |
| `web_handle_scan` | 0x420110ac | 354 | 0 | 15 | /api/wifi/scan | confirmed |
| `web_handle_saved_get` | 0x4201123a | 356 | 0 | 15 | /api/wifi/saved GET | confirmed |
| `web_handle_saved_delete` | 0x420113f4 | 270 | 0 | 12 | /api/wifi/saved DELETE | confirmed |
| `web_handle_wifi_post` | 0x42011502 | 312 | 0 | 13 | /api/wifi POST | confirmed |
| `web_handle_activation_post` | 0x4201163a | 282 | 0 | 16 | /api/activation POST | confirmed |
| `web_start` | 0x420117d2 | 510 | 1 | 15 | httpd start + 9 routes + hostname | confirmed |
| `web_handle_wifi_status` | 0x420119d0 | 402 | 0 | 17 | /api/wifi/status | confirmed |
| `board_i2c_bus_init` | 0x42011b62 | 72 | 1 | 1 | SDA4 SCL5, internal pull-up | inferred |
| `lcd_write_data` | 0x42011bb0 | 66 | 4 | 2 | DC=1 then SPI transmit | inferred |
| `lcd_write_cmd` | 0x42011bf2 | 26 | 3 | 1 | DC=0 then SPI transmit | inferred |
| `display_start` | 0x42011d4c | 114 | 1 | 1 | creates task "display" 0x2000 prio 6 | confirmed |
| `display_set_backlight` | 0x42011e5e | 56 | 2 | 2 | LEDC duty = pct*0x1fff/100 | inferred |
| `display_initialize_panel` | 0x42011e96 | 1160 | 1 | 13 | assert "initialize_panel()" | confirmed |
| `display_apply_page` | 0x4201231e | 88 | 1 | 5 | applies page/theme | inferred |
| `display_show_connecting` | 0x4201240e | 234 | 1 | 8 | CONNECTING page | inferred |
| `display_run` | 0x420124f8 | 492 | 1 | 24 | assert "void DisplayService::run()", LVGL loop | confirmed |
| `display_show_ap_info` | 0x420128b8 | 438 | 1 | 14 | AP/PASSWORD/IP preparing strings | confirmed |
| `display_show_password` | 0x42012e0e | 234 | 1 | 5 | PASSWORD label update | inferred |
| `display_render_page` | 0x42012ef8 | 1068 | 1 | 6 | dashboard/port format strings | confirmed |

## 3. 应用模块边界

| 模块 | 函数地址范围 | 说明 |
|---|---|---|
| app_main | 0x4200CC58 | 启动与错误处理 |
| Activation | 0x4200D308–0x4200D9DC | 设备 ID、令牌解码、ECDSA 验签、持久化 |
| Charger | 0x4200DA44–0x4200DF1E, 0x42010324–0x420107D4 | I2C、bootstrap、采样、能量积分 |
| Network | 0x4200E010–0x4200F38C | AP/STA、事件、扫描、SNTP、AP 关闭 |
| Settings | 0x4200F6FA–0x42010304 | NVS 读写、校验、Wi-Fi 列表 |
| Web | 0x42010AC2–0x42011C0C | HTTP 路由与 JSON |
| Display | 0x42011D0C–0x420132FF | 面板、背光、LVGL UI |

## 4. 调用关系要点

- `app_main` → settings/activation/web/display/network/charger 六个服务；display 与 charger 通过任务并发运行。
- `ChargerService::run`（0x4200DD54）→ `charger_read_sample`（0x420107D4）→ `sw3566_read_reg16`（0x42010740）→ `sw3566_read_reg8`（0x4201035E）。
- `NetworkService::initialize`（0x4200F38C）注册事件；STA 连接成功事件（0x4200EC92）→ `settings_save_wifi`（0x42010130）+ `network_start_sntp`（0x4200E3DA）+ `ap_handoff`（0x4200E010）。
- `WebService::start`（0x420117D2）注册 9 条路由；每个 handler 读取 `WebService` 保存的 4 个服务指针访问状态。
- `DisplayService::run`（0x420124F8）→ `initialize_panel`（0x42011E96）→ LVGL 初始化 → 循环 `display_render_page`（0x42012EF8）。

## 5. 未能命名/未分析的函数

- 0x4200B000–0x4200CC00、0x42013300 之后：主要为 IDF 驱动（SPI/I2C/LEDC）与库；已确认归属，未逐一命名。
- IROM 其余 0x42014000–0x420D9xxx：Wi-Fi、LWIP、mbedtls、LVGL、newlib 等库函数；Ghidra 已识别但未人工标注。
- 未做符号级库匹配（无 FLIRT/签名库），库函数名称为行为推断。
