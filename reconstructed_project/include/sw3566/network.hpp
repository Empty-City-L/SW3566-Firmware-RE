#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace sw3566 {

class SettingsStore;
class ActivationService;

struct WifiApInfo {
    std::string ssid;
    int8_t rssi = 0;
    bool secure = false;
};

struct NetworkStatus {
    enum State { kIdle = 0, kConnecting = 1, kConnected = 2, kFailed = 3 };

    State state = kIdle;
    std::string ssid;
    std::string ip;
    std::string error;
    bool ap_active = false;
    uint32_t ap_shutdown_seconds = 0;
    std::string hostname;
};

class NetworkService {
  public:
    esp_err_t initialize(SettingsStore* settings, ActivationService* activation);
    esp_err_t start_provisioning();
    esp_err_t connect(std::string_view ssid, std::string_view password);
    std::vector<WifiApInfo> scan();
    NetworkStatus status() const;
    std::string ap_ip() const;

  private:
    static void wifi_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void ip_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void retry_timer_cb(void* arg);
    static void ap_handoff_task(void* arg);

    void on_station_connected(const wifi_event_sta_connected_t& event);
    void on_station_disconnected(int reason);
    void on_got_ip(const std::string& ip);
    void start_sntp();
    void schedule_retry();
    void set_error_locked(const char* code);

    mutable std::mutex mutex_;
    SettingsStore* settings_ = nullptr;
    ActivationService* activation_ = nullptr;
    esp_netif_t* sta_netif_ = nullptr;
    esp_netif_t* ap_netif_ = nullptr;
    esp_event_handler_instance_t wifi_handler_ = nullptr;
    esp_event_handler_instance_t ip_handler_ = nullptr;
    esp_timer_handle_t retry_timer_ = nullptr;
    TaskHandle_t handoff_task_ = nullptr;

    NetworkStatus status_{};
    std::string pending_ssid_;
    std::string pending_password_;
    std::string hostname_;
    uint32_t retry_count_ = 0;
    int64_t ap_shutdown_at_us_ = 0;
    bool sntp_started_ = false;
    bool initialized_ = false;
};

}  // namespace sw3566
