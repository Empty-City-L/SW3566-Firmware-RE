#include "sw3566/network.hpp"

#include <algorithm>
#include <cstring>
#include <ctime>

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "lwip/inet.h"
#include "sw3566/activation.hpp"
#include "sw3566/settings.hpp"

namespace sw3566 {
namespace {

constexpr const char* kTag = "network";
constexpr int64_t kApHandoffDelayUs = 30 * 1000 * 1000;
constexpr int kMaxRetries = 3;
constexpr int kMaxScanResults = 20;

void copy_ssid(uint8_t* dst, size_t dst_len, const std::string& ssid) {
    std::memset(dst, 0, dst_len);
    const size_t n = std::min(ssid.size(), dst_len);
    std::memcpy(dst, ssid.data(), n);
}

std::string format_tz(int16_t offset_min) {
    char buf[24];
    const int hours = offset_min / 60;
    const int minutes = std::abs(static_cast<int>(offset_min) % 60);
    // POSIX sign is inverted: UTC+8 is written "UTC-8:00".
    snprintf(buf, sizeof(buf), "UTC%+d:%02d", -hours, minutes);
    return buf;
}

}  // namespace

esp_err_t NetworkService::initialize(SettingsStore* settings, ActivationService* activation) {
    if (settings == nullptr || activation == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    settings_ = settings;
    activation_ = activation;
    hostname_ = activation_->hostname();

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) {
        return err;
    }
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    sta_netif_ = esp_netif_create_default_wifi_sta();
    ap_netif_ = esp_netif_create_default_wifi_ap();
    if (sta_netif_ == nullptr || ap_netif_ == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    esp_netif_set_hostname(sta_netif_, hostname_.c_str());

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init_cfg);
    if (err != ESP_OK) {
        return err;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);

    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, this,
                                        &wifi_handler_);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &ip_event_handler, this,
                                        &ip_handler_);

    esp_timer_create_args_t timer_args = {};
    timer_args.callback = &retry_timer_cb;
    timer_args.arg = this;
    timer_args.name = "wifi_retry";
    err = esp_timer_create(&timer_args, &retry_timer_);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_wifi_start();
    if (err != ESP_OK) {
        return err;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.hostname = hostname_;
        status_.state = NetworkStatus::kIdle;
    }
    initialized_ = true;

    if (activation_->is_activated()) {
        const auto networks = settings_->networks();
        if (!networks.empty()) {
            connect(networks.front().ssid, networks.front().password);
        }
    }
    return ESP_OK;
}

esp_err_t NetworkService::start_provisioning() {
    if (!initialized_) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err != ESP_OK) {
        return err;
    }
    wifi_config_t ap_cfg = {};
    const std::string ssid = activation_->ap_ssid();
    copy_ssid(ap_cfg.ap.ssid, sizeof(ap_cfg.ap.ssid), ssid);
    ap_cfg.ap.ssid_len = static_cast<uint8_t>(ssid.size());
    copy_ssid(ap_cfg.ap.password, sizeof(ap_cfg.ap.password), settings_->ap_password());
    ap_cfg.ap.channel = 1;
    ap_cfg.ap.max_connection = 4;
    ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
    err = esp_wifi_set_config(WIFI_IF_AP, &ap_cfg);
    if (err != ESP_OK) {
        return err;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.ap_active = true;
    }
    ESP_LOGW(kTag, "Setup AP started: %s", ssid.c_str());
    return ESP_OK;
}

esp_err_t NetworkService::connect(std::string_view ssid, std::string_view password) {
    if (!initialized_ || ssid.empty() || ssid.size() > 32 || password.size() > 64) {
        return ESP_ERR_INVALID_ARG;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_ssid_.assign(ssid.data(), ssid.size());
        pending_password_.assign(password.data(), password.size());
        status_.state = NetworkStatus::kConnecting;
        status_.ssid.assign(ssid.data(), ssid.size());
        status_.ip.clear();
        status_.error.clear();
        retry_count_ = 0;
    }
    const bool ap_active = status_.ap_active;
    esp_wifi_set_mode(ap_active ? WIFI_MODE_APSTA : WIFI_MODE_STA);

    wifi_config_t sta_cfg = {};
    copy_ssid(sta_cfg.sta.ssid, sizeof(sta_cfg.sta.ssid), pending_ssid_);
    copy_ssid(sta_cfg.sta.password, sizeof(sta_cfg.sta.password), pending_password_);
    sta_cfg.sta.threshold.authmode =
        pending_password_.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_wifi_connect();
    if (err != ESP_OK) {
        std::lock_guard<std::mutex> lock(mutex_);
        set_error_locked("wifi_connection_failed");
        status_.state = NetworkStatus::kFailed;
    }
    return err;
}

void NetworkService::set_error_locked(const char* code) {
    status_.error = code;
}

void NetworkService::wifi_event_handler(void* arg, esp_event_base_t, int32_t id, void* data) {
    auto* self = static_cast<NetworkService*>(arg);
    switch (id) {
        case WIFI_EVENT_STA_CONNECTED:
            self->on_station_connected(*static_cast<wifi_event_sta_connected_t*>(data));
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
            self->on_station_disconnected(
                static_cast<wifi_event_sta_disconnected_t*>(data)->reason);
            break;
        case WIFI_EVENT_AP_START:
            ESP_LOGW(kTag, "AP beacon active");
            break;
        case WIFI_EVENT_AP_STOP:
            ESP_LOGW(kTag, "AP beacon stopped");
            break;
        default:
            break;
    }
}

void NetworkService::ip_event_handler(void* arg, esp_event_base_t, int32_t, void* data) {
    auto* self = static_cast<NetworkService*>(arg);
    auto* event = static_cast<ip_event_got_ip_t*>(data);
    char ip[16];
    snprintf(ip, sizeof(ip), IPSTR, IP2STR(&event->ip_info.ip));
    self->on_got_ip(ip);
}

void NetworkService::on_station_connected(const wifi_event_sta_connected_t& event) {
    std::string ssid(reinterpret_cast<const char*>(event.ssid), event.ssid_len);
    std::string password;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.state = NetworkStatus::kConnected;
        status_.ssid = ssid;
        status_.error.clear();
        retry_count_ = 0;
        password = pending_password_;
        if (status_.ap_active) {
            ap_shutdown_at_us_ = esp_timer_get_time() + kApHandoffDelayUs;
        }
    }
    if (settings_->remember_network(ssid, password) != ESP_OK) {
        ESP_LOGE(kTag, "Could not save connected Wi-Fi");
    }
    start_sntp();
    if (status_.ap_active && handoff_task_ == nullptr) {
        if (xTaskCreate(&NetworkService::ap_handoff_task, "ap_handoff", 3072, this, 5,
                        &handoff_task_) != pdPASS) {
            handoff_task_ = nullptr;
            std::lock_guard<std::mutex> lock(mutex_);
            ap_shutdown_at_us_ = 0;
        }
    }
}

void NetworkService::on_station_disconnected(int reason) {
    const bool auth_failure = (reason == WIFI_REASON_AUTH_FAIL ||
                               reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                               reason == WIFI_REASON_HANDSHAKE_TIMEOUT ||
                               reason == WIFI_REASON_MIC_FAILURE);
    const bool not_found = (reason == WIFI_REASON_NO_AP_FOUND ||
                            reason == WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD ||
                            reason == WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD);
    bool retry = false;
    uint32_t attempt = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (auth_failure || not_found) {
            status_.state = NetworkStatus::kFailed;
            set_error_locked(auth_failure ? "wifi_auth_failed" : "wifi_not_found");
        } else if (retry_count_ < kMaxRetries) {
            ++retry_count_;
            status_.state = NetworkStatus::kConnecting;
            retry = true;
            attempt = retry_count_;
        } else {
            status_.state = NetworkStatus::kFailed;
            set_error_locked("wifi_connection_failed");
        }
    }
    if (retry) {
        ESP_LOGW(kTag, "STA connection attempt %u failed (reason %d); retrying", attempt, reason);
        schedule_retry();
    }
}

void NetworkService::schedule_retry() {
    esp_timer_stop(retry_timer_);
    esp_timer_start_once(retry_timer_, 1000 * 1000);
}

void NetworkService::retry_timer_cb(void* arg) {
    auto* self = static_cast<NetworkService*>(arg);
    esp_wifi_connect();
}

void NetworkService::on_got_ip(const std::string& ip) {
    std::lock_guard<std::mutex> lock(mutex_);
    status_.ip = ip;
}

void NetworkService::start_sntp() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (sntp_started_) {
            return;
        }
        sntp_started_ = true;
    }
    const std::string tz = format_tz(settings_->utc_offset_minutes());
    setenv("TZ", tz.c_str(), 1);
    tzset();
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    if (esp_netif_sntp_init(&config) != ESP_OK) {
        ESP_LOGW(kTag, "SNTP initialization failed");
    }
}

void NetworkService::ap_handoff_task(void* arg) {
    auto* self = static_cast<NetworkService*>(arg);
    int64_t deadline = 0;
    {
        std::lock_guard<std::mutex> lock(self->mutex_);
        deadline = self->ap_shutdown_at_us_;
    }
    while (esp_timer_get_time() < deadline) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        std::lock_guard<std::mutex> lock(self->mutex_);
        deadline = self->ap_shutdown_at_us_;
        if (deadline == 0) {
            break;
        }
    }
    bool should_stop = false;
    {
        std::lock_guard<std::mutex> lock(self->mutex_);
        should_stop = self->status_.ap_active && self->status_.state == NetworkStatus::kConnected;
        if (should_stop) {
            self->status_.ap_active = false;
            self->ap_shutdown_at_us_ = 0;
        }
        self->handoff_task_ = nullptr;
    }
    if (should_stop) {
        esp_wifi_set_mode(WIFI_MODE_STA);  // disable soft-AP, keep the station link
    }
    vTaskDelete(nullptr);
}

std::vector<WifiApInfo> NetworkService::scan() {
    std::vector<WifiApInfo> result;
    wifi_scan_config_t scan_cfg = {};
    scan_cfg.show_hidden = true;
    if (esp_wifi_scan_start(&scan_cfg, true) != ESP_OK) {
        return result;
    }
    uint16_t count = kMaxScanResults;
    wifi_ap_record_t records[kMaxScanResults] = {};
    if (esp_wifi_scan_get_ap_records(&count, records) != ESP_OK) {
        return result;
    }
    for (uint16_t i = 0; i < count; ++i) {
        const char* ssid = reinterpret_cast<const char*>(records[i].ssid);
        if (ssid[0] == '\0') {
            continue;
        }
        result.push_back({ssid, records[i].rssi, records[i].authmode != WIFI_AUTH_OPEN});
    }
    return result;
}

std::string NetworkService::ap_ip() const {
    if (ap_netif_ != nullptr) {
        esp_netif_ip_info_t info = {};
        if (esp_netif_get_ip_info(ap_netif_, &info) == ESP_OK && info.ip.addr != 0) {
            char buf[16];
            snprintf(buf, sizeof(buf), IPSTR, IP2STR(&info.ip));
            return buf;
        }
    }
    return "192.168.4.1";
}

NetworkStatus NetworkService::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    NetworkStatus out = status_;
    out.hostname = hostname_;
    if (ap_shutdown_at_us_ > 0) {
        const int64_t remaining = ap_shutdown_at_us_ - esp_timer_get_time();
        out.ap_shutdown_seconds =
            remaining > 0 ? static_cast<uint32_t>((remaining + 999999) / 1000000) : 0;
    } else {
        out.ap_shutdown_seconds = 0;
    }
    if (out.state == NetworkStatus::kIdle && !out.error.empty()) {
        out.state = NetworkStatus::kFailed;
    }
    return out;
}

}  // namespace sw3566
