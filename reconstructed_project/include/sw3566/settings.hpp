#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "esp_err.h"
#include "nvs.h"

namespace sw3566 {

// 14-byte blob stored under NVS key "settings" (namespace "sw3566_v2").
// Field roles: offsets 0..4 verified by SettingsStore::validate (0x4200F7C6) and
// DisplayService (0x420124F8); bytes 5..13 are preserved but their meaning is not proven.
struct SettingsBlob {
    uint16_t version = 2;
    uint8_t brightness = 90;       // 10..100 (%)
    uint8_t orientation = 2;       // validated range 1..8
    uint8_t page = 0;              // display page index
    uint8_t mode_b = 1;            // unknown, default 1
    int16_t utc_offset_min = 480;  // minutes; -720..+840, default UTC+8
    uint8_t display_on = 1;
    uint8_t flag9 = 1;
    uint8_t reserved[4] = {1, 1, 1, 1};
} __attribute__((packed));

static_assert(sizeof(SettingsBlob) == 14, "settings blob must stay 14 bytes");

struct WifiCredential {
    std::string ssid;
    std::string password;
};

class SettingsStore {
  public:
    static constexpr size_t kMaxNetworks = 5;

    esp_err_t initialize();

    SettingsBlob blob() const;
    esp_err_t set_blob(const SettingsBlob& blob);

    uint8_t brightness() const;
    int16_t utc_offset_minutes() const;
    uint8_t page() const;

    std::string ap_password() const;
    std::string activation_token() const;
    esp_err_t set_activation_token(std::string_view token);

    std::vector<WifiCredential> networks() const;
    esp_err_t remember_network(std::string_view ssid, std::string_view password);
    esp_err_t forget_network(std::string_view ssid);

  private:
    static bool validate(SettingsBlob& blob);
    esp_err_t load_locked();
    esp_err_t persist_blob_locked();
    esp_err_t persist_networks_locked();
    esp_err_t read_string_locked(const char* key, std::string& out);

    mutable std::recursive_mutex mutex_;
    nvs_handle_t nvs_ = 0;
    SettingsBlob blob_{};
    std::vector<WifiCredential> networks_;
    std::string ap_password_;
    std::string activation_token_;
};

}  // namespace sw3566
