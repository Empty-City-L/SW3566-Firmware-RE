// Entry point reconstructed from app_main at 0x4200CC58.
#include "esp_err.h"
#include "esp_log.h"
#include "sw3566/activation.hpp"
#include "sw3566/charger.hpp"
#include "sw3566/display.hpp"
#include "sw3566/network.hpp"
#include "sw3566/settings.hpp"
#include "sw3566/web.hpp"

namespace {
constexpr const char* kTag = "app_main";

sw3566::SettingsStore s_settings;
sw3566::ChargerService s_charger;
sw3566::NetworkService s_network;
sw3566::ActivationService s_activation;
sw3566::WebService s_web;
sw3566::DisplayService s_display;
}  // namespace

extern "C" void app_main() {
    ESP_ERROR_CHECK(s_settings.initialize());
    ESP_ERROR_CHECK(s_activation.initialize(&s_settings));
    ESP_ERROR_CHECK(s_web.initialize(&s_settings, &s_charger, &s_network, &s_activation));
    ESP_ERROR_CHECK(s_display.start(&s_settings, &s_charger, &s_network, &s_activation, &s_web));

    const esp_err_t network_err = s_network.initialize(&s_settings, &s_activation);
    if (network_err != ESP_OK) {
        ESP_LOGE(kTag, "Network initialization failed: %s", esp_err_to_name(network_err));
    } else {
        if (!s_activation.is_activated()) {
            const esp_err_t ap_err = s_network.start_provisioning();
            if (ap_err != ESP_OK) {
                ESP_LOGE(kTag, "Activation AP failed: %s", esp_err_to_name(ap_err));
            }
        }
        const esp_err_t web_err = s_web.start();
        if (web_err != ESP_OK) {
            ESP_LOGE(kTag, "Web service failed: %s", esp_err_to_name(web_err));
        }
    }

    const esp_err_t charger_err = s_charger.initialize();
    if (charger_err != ESP_OK) {
        ESP_LOGE(kTag, "Charger initialization failed: %s", esp_err_to_name(charger_err));
        return;
    }
    const esp_err_t bootstrap_err = s_charger.bootstrap();
    if (bootstrap_err != ESP_OK) {
        ESP_LOGW(kTag, "SW3566 fixed bootstrap failed: %s; polling will continue",
                 esp_err_to_name(bootstrap_err));
    }
    const esp_err_t start_err = s_charger.start();
    if (start_err != ESP_OK) {
        ESP_LOGE(kTag, "Charger initialization failed: %s", esp_err_to_name(start_err));
    }
}
