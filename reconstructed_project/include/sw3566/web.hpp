#pragma once

#include <mutex>

#include "esp_err.h"
#include "esp_http_server.h"

namespace sw3566 {

class SettingsStore;
class ChargerService;
class NetworkService;
class ActivationService;

class WebService {
  public:
    esp_err_t initialize(SettingsStore* settings, ChargerService* charger, NetworkService* network,
                         ActivationService* activation);
    esp_err_t start();
    bool running() const;

    // Used by the status payload ("webRunning").
    bool server_up() const { return server_ != nullptr; }

    SettingsStore& settings() { return *settings_; }
    ChargerService& charger() { return *charger_; }
    NetworkService& network() { return *network_; }
    ActivationService& activation() { return *activation_; }

  private:
    static esp_err_t handle_root(httpd_req_t* req);
    static esp_err_t handle_device(httpd_req_t* req);
    static esp_err_t handle_status(httpd_req_t* req);
    static esp_err_t handle_scan(httpd_req_t* req);
    static esp_err_t handle_wifi_status(httpd_req_t* req);
    static esp_err_t handle_saved_get(httpd_req_t* req);
    static esp_err_t handle_saved_delete(httpd_req_t* req);
    static esp_err_t handle_wifi_post(httpd_req_t* req);
    static esp_err_t handle_activation_post(httpd_req_t* req);

    static esp_err_t send_json(httpd_req_t* req, const char* body);
    static esp_err_t send_error(httpd_req_t* req, const char* status, const char* code);
    static bool read_body_json(httpd_req_t* req, char* buffer, size_t size);

    httpd_handle_t server_ = nullptr;
    SettingsStore* settings_ = nullptr;
    ChargerService* charger_ = nullptr;
    NetworkService* network_ = nullptr;
    ActivationService* activation_ = nullptr;
};

}  // namespace sw3566
