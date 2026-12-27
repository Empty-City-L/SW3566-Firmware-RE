#include "sw3566/activation.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

#include "esp_log.h"
#include "esp_mac.h"
#include "mbedtls/pk.h"
#include "psa/crypto.h"
#include "sw3566/logic.hpp"
#include "sw3566/settings.hpp"

namespace sw3566 {
namespace {

constexpr const char* kTag = "activation";

// Public key embedded at image offset 0x2b290 (VMA 0x3C0FB290), 179 bytes.
constexpr char kPublicKeyPem[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEDKZA32NVq3ldOSs11pC9AztLa6nZ\n"
    "AhBhz6s+7sYX4CkVTDcWfJp4ZCuGGkxzyOeJrLUcyLehedCXef1K7m8Qvw==\n"
    "-----END PUBLIC KEY-----\n";

std::string suffix_of(const std::string& value, size_t count) {
    if (value.size() <= count) {
        return value;
    }
    return value.substr(value.size() - count);
}

}  // namespace

esp_err_t ActivationService::initialize(SettingsStore* settings) {
    if (settings == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    settings_ = settings;

    uint8_t mac[6] = {};
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "MAC read failed: %s", esp_err_to_name(err));
        return err;
    }
    char id[13] = {};
    snprintf(id, sizeof(id), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
             mac[5]);

    std::lock_guard<std::mutex> lock(mutex_);
    device_id_ = id;
    const std::string token = settings_->activation_token();
    activated_ = !token.empty() && verify(token);
    return ESP_OK;
}

bool ActivationService::is_activated() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activated_;
}

std::string ActivationService::device_id() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return device_id_;
}

std::string ActivationService::ap_ssid() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return "MyCharger_" + suffix_of(device_id_, 5);
}

std::string ActivationService::hostname() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return "my-charger-" + suffix_of(device_id_, 4);
}

bool ActivationService::verify(std::string_view token) const {
    if (token.size() <= std::strlen(kPrefix) ||
        token.compare(0, std::strlen(kPrefix), kPrefix) != 0) {
        ESP_LOGW(kTag, "rejected token prefix");
        return false;
    }

    std::vector<uint8_t> signature;
    if (!base64url_decode(token.substr(std::strlen(kPrefix)), signature) || signature.empty()) {
        ESP_LOGW(kTag, "base64 decode failed");
        return false;
    }

    std::string device;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        device = device_id_;
    }
    const std::string message = activation_message(device);
    uint8_t digest[32] = {};
    size_t digest_len = 0;
    if (psa_crypto_init() != PSA_SUCCESS ||
        psa_hash_compute(PSA_ALG_SHA_256, reinterpret_cast<const uint8_t*>(message.data()),
                         message.size(), digest, sizeof(digest),
                         &digest_len) != PSA_SUCCESS ||
        digest_len != sizeof(digest)) {
        ESP_LOGW(kTag, "hash failed");
        return false;
    }

    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    int rc = mbedtls_pk_parse_public_key(
        &pk, reinterpret_cast<const unsigned char*>(kPublicKeyPem), sizeof(kPublicKeyPem));
    if (rc == 0) {
        rc = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, digest, sizeof(digest), signature.data(),
                               signature.size());
    }
    mbedtls_pk_free(&pk);
    if (rc != 0) {
        ESP_LOGW(kTag, "signature rejected: -0x%04x", -rc);
        return false;
    }
    return true;
}

esp_err_t ActivationService::activate(std::string_view token) {
    if (!verify(token)) {
        return ESP_ERR_INVALID_ARG;  // firmware returns 0x109 here
    }
    const esp_err_t err = settings_->set_activation_token(token);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "persistence failed: %s", esp_err_to_name(err));
        return err;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    activated_ = true;
    return ESP_OK;
}

}  // namespace sw3566
