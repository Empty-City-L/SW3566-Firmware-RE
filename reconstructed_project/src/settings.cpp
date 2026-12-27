#include "sw3566/settings.hpp"

#include <algorithm>
#include <cstring>

#include "esp_log.h"
#include "nvs_flash.h"

namespace sw3566 {
namespace {
constexpr const char* kTag = "settings";
constexpr const char* kNamespace = "sw3566_v2";
constexpr const char* kBlobKey = "settings";
constexpr const char* kApPasswordDefault = "12345678";
}  // namespace

bool SettingsStore::validate(SettingsBlob& blob) {
    if (blob.version != 2) {
        return false;
    }
    blob.brightness = std::clamp<uint8_t>(blob.brightness, 10, 100);
    if (blob.orientation < 1 || blob.orientation > 8) {
        blob.orientation = 2;
    }
    blob.utc_offset_min = std::clamp<int16_t>(blob.utc_offset_min, -720, 840);
    if (blob.display_on == 0) {
        blob.flag9 = 0;
    }
    return true;
}

esp_err_t SettingsStore::initialize() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_open(kNamespace, NVS_READWRITE, &nvs_);
    if (err != ESP_OK) {
        return err;
    }
    return load_locked();
}

esp_err_t SettingsStore::load_locked() {
    SettingsBlob blob{};
    size_t len = sizeof(blob);
    esp_err_t err = nvs_get_blob(nvs_, kBlobKey, &blob, &len);
    if (err != ESP_OK || len != sizeof(blob) || !validate(blob)) {
        blob = SettingsBlob{};
        validate(blob);
        err = nvs_set_blob(nvs_, kBlobKey, &blob, sizeof(blob));
        if (err != ESP_OK) {
            return err;
        }
        nvs_commit(nvs_);
    }
    blob_ = blob;

    uint8_t count = 0;
    networks_.clear();
    if (nvs_get_u8(nvs_, "wifi_count", &count) == ESP_OK) {
        count = std::min<uint8_t>(count, kMaxNetworks);
        for (uint8_t i = 0; i < count; ++i) {
            char key[16];
            std::string ssid;
            std::string pwd;
            snprintf(key, sizeof(key), "wifi%us", i);
            if (read_string_locked(key, ssid) != ESP_OK) {
                continue;
            }
            snprintf(key, sizeof(key), "wifi%up", i);
            read_string_locked(key, pwd);
            if (!ssid.empty() && ssid.size() <= 32 && pwd.size() <= 64) {
                networks_.push_back({ssid, pwd});
            }
        }
    } else {
        // Pre-multi-network firmware used wifi_ssid / wifi_pwd.
        std::string ssid;
        std::string pwd;
        if (read_string_locked("wifi_ssid", ssid) == ESP_OK && !ssid.empty()) {
            read_string_locked("wifi_pwd", pwd);
            networks_.push_back({ssid, pwd});
            persist_networks_locked();
        }
    }

    read_string_locked("ap_pwd", ap_password_);
    read_string_locked("activation", activation_token_);
    return ESP_OK;
}

esp_err_t SettingsStore::read_string_locked(const char* key, std::string& out) {
    size_t len = 0;
    esp_err_t err = nvs_get_str(nvs_, key, nullptr, &len);
    if (err != ESP_OK || len == 0) {
        out.clear();
        return err;
    }
    std::string tmp(len, '\0');
    err = nvs_get_str(nvs_, key, tmp.data(), &len);
    if (err == ESP_OK) {
        tmp.resize(std::strlen(tmp.c_str()));
        out = tmp;
    }
    return err;
}

SettingsBlob SettingsStore::blob() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return blob_;
}

esp_err_t SettingsStore::set_blob(const SettingsBlob& blob) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    SettingsBlob copy = blob;
    if (!validate(copy)) {
        return ESP_ERR_INVALID_ARG;
    }
    blob_ = copy;
    return persist_blob_locked();
}

esp_err_t SettingsStore::persist_blob_locked() {
    esp_err_t err = nvs_set_blob(nvs_, kBlobKey, &blob_, sizeof(blob_));
    if (err == ESP_OK) {
        err = nvs_commit(nvs_);
    }
    return err;
}

uint8_t SettingsStore::brightness() const { return blob().brightness; }
int16_t SettingsStore::utc_offset_minutes() const { return blob().utc_offset_min; }
uint8_t SettingsStore::page() const { return blob().page; }

std::string SettingsStore::ap_password() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (ap_password_.size() < 8) {
        return kApPasswordDefault;
    }
    return ap_password_;
}

std::string SettingsStore::activation_token() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return activation_token_;
}

esp_err_t SettingsStore::set_activation_token(std::string_view token) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    activation_token_.assign(token.data(), token.size());
    esp_err_t err = nvs_set_str(nvs_, "activation", activation_token_.c_str());
    if (err == ESP_OK) {
        err = nvs_commit(nvs_);
    }
    return err;
}

std::vector<WifiCredential> SettingsStore::networks() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return networks_;
}

esp_err_t SettingsStore::persist_networks_locked() {
    esp_err_t err = ESP_OK;
    for (size_t i = 0; i < kMaxNetworks; ++i) {
        char skey[16];
        char pkey[16];
        snprintf(skey, sizeof(skey), "wifi%us", static_cast<unsigned>(i));
        snprintf(pkey, sizeof(pkey), "wifi%up", static_cast<unsigned>(i));
        if (i < networks_.size()) {
            if ((err = nvs_set_str(nvs_, skey, networks_[i].ssid.c_str())) != ESP_OK) {
                return err;
            }
            if ((err = nvs_set_str(nvs_, pkey, networks_[i].password.c_str())) != ESP_OK) {
                return err;
            }
        } else {
            nvs_erase_key(nvs_, skey);
            nvs_erase_key(nvs_, pkey);
        }
    }
    err = nvs_set_u8(nvs_, "wifi_count", static_cast<uint8_t>(networks_.size()));
    if (err == ESP_OK) {
        err = nvs_commit(nvs_);
    }
    return err;
}

esp_err_t SettingsStore::remember_network(std::string_view ssid, std::string_view password) {
    if (ssid.empty() || ssid.size() > 32 || password.size() > 64) {
        return ESP_ERR_INVALID_ARG;
    }
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    WifiCredential entry{std::string(ssid), std::string(password)};
    networks_.erase(std::remove_if(networks_.begin(), networks_.end(),
                                   [&](const WifiCredential& c) { return c.ssid == entry.ssid; }),
                    networks_.end());
    networks_.insert(networks_.begin(), entry);
    if (networks_.size() > kMaxNetworks) {
        networks_.resize(kMaxNetworks);
    }
    return persist_networks_locked();
}

esp_err_t SettingsStore::forget_network(std::string_view ssid) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    const auto it = std::remove_if(networks_.begin(), networks_.end(),
                                   [&](const WifiCredential& c) { return c.ssid == ssid; });
    if (it == networks_.end()) {
        return ESP_ERR_NOT_FOUND;
    }
    networks_.erase(it, networks_.end());
    return persist_networks_locked();
}

}  // namespace sw3566
