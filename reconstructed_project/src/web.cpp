#include "sw3566/web.hpp"

#include <cmath>
#include <cstring>
#include <string>

#include "cJSON.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sw3566/activation.hpp"
#include "sw3566/charger.hpp"
#include "sw3566/network.hpp"
#include "sw3566/settings.hpp"
#include "web_index_html.hpp"

namespace sw3566 {
namespace {
constexpr const char* kTag = "web";
constexpr size_t kMaxBody = 512;

WebService* service_from(httpd_req_t* req) {
    return static_cast<WebService*>(req->user_ctx);
}

const char* network_state_name(NetworkStatus::State state) {
    switch (state) {
        case NetworkStatus::kConnecting:
            return "connecting";
        case NetworkStatus::kConnected:
            return "connected";
        case NetworkStatus::kFailed:
            return "failed";
        default:
            return "idle";
    }
}

const char* parse_string(cJSON* root, const char* key) {
    cJSON* item = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!cJSON_IsString(item) || item->valuestring == nullptr) {
        return nullptr;
    }
    return item->valuestring;
}
}  // namespace

esp_err_t WebService::initialize(SettingsStore* settings, ChargerService* charger,
                                 NetworkService* network, ActivationService* activation) {
    if (settings == nullptr || charger == nullptr || network == nullptr || activation == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    settings_ = settings;
    charger_ = charger;
    network_ = network;
    activation_ = activation;
    return ESP_OK;
}

bool WebService::running() const { return server_ != nullptr; }

esp_err_t WebService::send_json(httpd_req_t* req, const char* body) {
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, body);
}

esp_err_t WebService::send_error(httpd_req_t* req, const char* status, const char* code) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    char body[96];
    snprintf(body, sizeof(body), "{\"error\":\"%s\"}", code);
    return httpd_resp_sendstr(req, body);
}

bool WebService::read_body_json(httpd_req_t* req, char* buffer, size_t size) {
    if (req->content_len >= size) {
        return false;
    }
    size_t received = 0;
    while (received < req->content_len) {
        const int ret = httpd_req_recv(req, buffer + received, req->content_len - received);
        if (ret <= 0) {
            return false;
        }
        received += static_cast<size_t>(ret);
    }
    buffer[received] = '\0';
    return true;
}

esp_err_t WebService::handle_root(httpd_req_t* req) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, kIndexHtml, sizeof(kIndexHtml) - 1);
}

esp_err_t WebService::handle_device(httpd_req_t* req) {
    WebService* self = service_from(req);
    ActivationService& act = self->activation();
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "edition", "basic");
    cJSON_AddBoolToObject(root, "activated", act.is_activated());
    cJSON_AddStringToObject(root, "deviceId", act.device_id().c_str());
    cJSON_AddStringToObject(root, "activationPrefix", act.prefix());
    cJSON_AddStringToObject(root, "profile", "hardware");
    cJSON_AddStringToObject(root, "apSsid", act.ap_ssid().c_str());
    cJSON_AddStringToObject(root, "apIp", self->network().ap_ip().c_str());

    char* body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    const esp_err_t err = send_json(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t WebService::handle_status(httpd_req_t* req) {
    WebService* self = service_from(req);
    ActivationService& act = self->activation();
    if (!act.is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }

    const Telemetry sample = self->charger().telemetry();
    const NetworkStatus net = self->network().status();
    const int64_t now_us = esp_timer_get_time();

    cJSON* root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "valid", sample.valid);
    cJSON_AddNumberToObject(root, "sequence", static_cast<double>(sample.sequence));
    double age_ms = -1;
    if (sample.valid && sample.timestamp_us > 0) {
        age_ms = static_cast<double>(now_us - sample.timestamp_us) / 1000.0;
    }
    cJSON_AddNumberToObject(root, "sampleAgeMs", age_ms);
    cJSON_AddNumberToObject(root, "consecutiveErrors", sample.consecutive_errors);
    cJSON_AddNumberToObject(root, "telemetryWarnings", sample.warnings);
    const bool charging =
        (sample.ports[0].current_ma + sample.ports[1].current_ma) > kChargingThresholdMa;
    cJSON_AddBoolToObject(root, "charging", charging);
    cJSON_AddBoolToObject(root, "activated", true);
    cJSON_AddStringToObject(root, "edition", "basic");
    cJSON_AddStringToObject(root, "deviceId", act.device_id().c_str());
    cJSON_AddNumberToObject(root, "vout", sample.vout_mv / 1000.0);
    cJSON_AddNumberToObject(root, "vin", sample.vin_mv / 1000.0);
    cJSON_AddNumberToObject(root, "power", std::isfinite(sample.power_w) ? sample.power_w : 0.0);
    cJSON_AddNumberToObject(root, "energy", std::isfinite(sample.energy_wh) ? sample.energy_wh : 0.0);
    cJSON_AddNumberToObject(root, "seconds", sample.charge_seconds);
    cJSON_AddNumberToObject(root, "chipTemp", sample.chip_temp_c10 / 10.0);
    cJSON_AddNumberToObject(root, "ntcTemp", sample.ntc_temp_c10 / 10.0);
    cJSON_AddStringToObject(root, "ip", net.ip.c_str());
    cJSON_AddBoolToObject(root, "webRunning", self->server_up());

    cJSON* ports = cJSON_AddArrayToObject(root, "ports");
    for (const PortTelemetry& port : sample.ports) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddBoolToObject(item, "online", port.online);
        cJSON_AddNumberToObject(item, "current", port.current_ma / 1000.0);
        cJSON_AddStringToObject(item, "protocol", protocol_name(port.protocol_code));
        cJSON_AddItemToArray(ports, item);
    }

    char* body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    const esp_err_t err = send_json(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t WebService::handle_scan(httpd_req_t* req) {
    WebService* self = service_from(req);
    if (!self->activation().is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }
    const auto networks = self->network().scan();
    cJSON* root = cJSON_CreateObject();
    cJSON* items = cJSON_AddArrayToObject(root, "networks");
    for (const WifiApInfo& ap : networks) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", ap.ssid.c_str());
        cJSON_AddNumberToObject(item, "rssi", ap.rssi);
        cJSON_AddBoolToObject(item, "secure", ap.secure);
        cJSON_AddItemToArray(items, item);
    }
    char* body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    const esp_err_t err = send_json(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t WebService::handle_wifi_status(httpd_req_t* req) {
    WebService* self = service_from(req);
    if (!self->activation().is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }
    const NetworkStatus st = self->network().status();
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "state", network_state_name(st.state));
    cJSON_AddStringToObject(root, "ssid", st.ssid.c_str());
    cJSON_AddStringToObject(root, "ip", st.ip.c_str());
    cJSON_AddStringToObject(root, "error", st.error.c_str());
    cJSON_AddBoolToObject(root, "apActive", st.ap_active);
    cJSON_AddNumberToObject(root, "apShutdownSeconds", st.ap_shutdown_seconds);
    cJSON_AddStringToObject(root, "hostname", (st.hostname + ".local").c_str());
    char* body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    const esp_err_t err = send_json(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t WebService::handle_saved_get(httpd_req_t* req) {
    WebService* self = service_from(req);
    if (!self->activation().is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }
    const auto saved = self->settings().networks();
    const NetworkStatus net = self->network().status();
    cJSON* root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "limit", SettingsStore::kMaxNetworks);
    cJSON* items = cJSON_AddArrayToObject(root, "networks");
    for (const WifiCredential& cred : saved) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", cred.ssid.c_str());
        cJSON_AddBoolToObject(item, "connected",
                              net.state == NetworkStatus::kConnected && net.ssid == cred.ssid);
        cJSON_AddItemToArray(items, item);
    }
    char* body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    const esp_err_t err = send_json(req, body);
    cJSON_free(body);
    return err;
}

esp_err_t WebService::handle_saved_delete(httpd_req_t* req) {
    WebService* self = service_from(req);
    if (!self->activation().is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }
    char buffer[kMaxBody];
    if (!read_body_json(req, buffer, sizeof(buffer))) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    const char* ssid = parse_string(root, "ssid");
    if (ssid == nullptr || ssid[0] == '\0') {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "ssid_required");
    }
    const esp_err_t err = self->settings().forget_network(ssid);
    cJSON_Delete(root);
    if (err == ESP_ERR_NOT_FOUND) {
        return send_error(req, "404 Not Found", "wifi_not_remembered");
    }
    if (err != ESP_OK) {
        return send_error(req, "500 Internal Server Error", "wifi_forget_failed");
    }
    return send_json(req, "{\"ok\":true}");
}

esp_err_t WebService::handle_wifi_post(httpd_req_t* req) {
    WebService* self = service_from(req);
    if (!self->activation().is_activated()) {
        return send_error(req, "423 Locked", "device_not_activated");
    }
    char buffer[kMaxBody];
    if (!read_body_json(req, buffer, sizeof(buffer))) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    const char* ssid = parse_string(root, "ssid");
    const char* password = parse_string(root, "password");
    if (ssid == nullptr || ssid[0] == '\0') {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "ssid_required");
    }
    const esp_err_t err = self->network().connect(ssid, password ? password : "");
    cJSON_Delete(root);
    if (err != ESP_OK) {
        return send_error(req, "400 Bad Request", "connect_failed");
    }
    return send_json(req, "{\"state\":\"connecting\"}");
}

esp_err_t WebService::handle_activation_post(httpd_req_t* req) {
    WebService* self = service_from(req);
    char buffer[kMaxBody];
    if (!read_body_json(req, buffer, sizeof(buffer))) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    cJSON* root = cJSON_Parse(buffer);
    if (root == nullptr) {
        return send_error(req, "400 Bad Request", "invalid_json");
    }
    const char* token = parse_string(root, "token");
    if (token == nullptr) {
        cJSON_Delete(root);
        return send_error(req, "400 Bad Request", "invalid_activation_code");
    }
    const esp_err_t err = self->activation().activate(token);
    cJSON_Delete(root);
    if (err == ESP_ERR_INVALID_ARG) {
        return send_error(req, "400 Bad Request", "invalid_activation_code");
    }
    if (err != ESP_OK) {
        return send_error(req, "500 Internal Server Error", "activation_save_failed");
    }
    const esp_err_t send_err = send_json(req, "{\"ok\":true}");
    vTaskDelay(pdMS_TO_TICKS(250));
    esp_restart();
    return send_err;
}

esp_err_t WebService::start() {
    if (server_ != nullptr) {
        return ESP_OK;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.max_uri_handlers = 16;
    config.stack_size = 8192;

    esp_err_t err = httpd_start(&server_, &config);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "%s(%d): HTTP start", "start", __LINE__);
        return err;
    }

    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = &handle_root, .user_ctx = this},
        {.uri = "/api/device", .method = HTTP_GET, .handler = &handle_device, .user_ctx = this},
        {.uri = "/api/status", .method = HTTP_GET, .handler = &handle_status, .user_ctx = this},
        {.uri = "/api/wifi/scan", .method = HTTP_GET, .handler = &handle_scan, .user_ctx = this},
        {.uri = "/api/wifi/status", .method = HTTP_GET, .handler = &handle_wifi_status, .user_ctx = this},
        {.uri = "/api/wifi/saved", .method = HTTP_GET, .handler = &handle_saved_get, .user_ctx = this},
        {.uri = "/api/wifi/saved", .method = HTTP_DELETE, .handler = &handle_saved_delete, .user_ctx = this},
        {.uri = "/api/wifi", .method = HTTP_POST, .handler = &handle_wifi_post, .user_ctx = this},
        {.uri = "/api/activation", .method = HTTP_POST, .handler = &handle_activation_post, .user_ctx = this},
    };
    for (const httpd_uri_t& route : routes) {
        err = httpd_register_uri_handler(server_, &route);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "register %s failed: %s", route.uri, esp_err_to_name(err));
            return err;
        }
    }
    return ESP_OK;
}

}  // namespace sw3566
