#pragma once

#include <mutex>
#include <string>
#include <string_view>

#include "esp_err.h"

namespace sw3566 {

class SettingsStore;

// Offline activation: ECDSA P-256 / SHA-256 over
// "SW3566-V2:BASIC:2:<device id>"; token text is "ACTB2-" + base64url(signature).
class ActivationService {
  public:
    static constexpr const char* kEdition = "BASIC";
    static constexpr const char* kPrefix = "ACTB2-";

    esp_err_t initialize(SettingsStore* settings);

    bool is_activated() const;
    std::string device_id() const;
    std::string ap_ssid() const;    // "MyCharger_" + last 5 chars of device id
    std::string hostname() const;   // "my-charger-" + last 4 chars
    const char* edition() const { return kEdition; }
    const char* prefix() const { return kPrefix; }

    // Returns ESP_OK when the token verifies and was persisted.
    esp_err_t activate(std::string_view token);
    bool verify(std::string_view token) const;

  private:
    mutable std::mutex mutex_;
    SettingsStore* settings_ = nullptr;
    std::string device_id_;
    bool activated_ = false;
};

}  // namespace sw3566
