#pragma once

#include <cstdint>
#include <mutex>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "lvgl.h"

namespace sw3566 {

class SettingsStore;
class ChargerService;
class NetworkService;
class ActivationService;
class WebService;

// SPI panel (ST7701-family DCS init, 428x168 RAM window) + LVGL 9 UI.
class DisplayService {
  public:
    esp_err_t start(SettingsStore* settings, ChargerService* charger, NetworkService* network,
                    ActivationService* activation, WebService* web);

  private:
    static void task_entry(void* arg);
    static void flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map);

    void run();
    esp_err_t init_gpio();
    esp_err_t init_spi();
    esp_err_t init_panel();
    esp_err_t init_backlight();
    void write_cmd(uint8_t cmd);
    void write_data(const uint8_t* data, size_t len);
    void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
    void clear_gram();
    void set_backlight(uint8_t percent);
    void build_ui();
    void update_ui();
    void apply_page();

    SettingsStore* settings_ = nullptr;
    ChargerService* charger_ = nullptr;
    NetworkService* network_ = nullptr;
    ActivationService* activation_ = nullptr;
    WebService* web_ = nullptr;

    spi_device_handle_t spi_ = nullptr;
    lv_display_t* display_ = nullptr;
    lv_obj_t* page_dashboard_ = nullptr;
    lv_obj_t* page_ports_ = nullptr;
    lv_obj_t* page_ap_ = nullptr;
    lv_obj_t* labels_[12] = {};
    uint8_t current_page_ = 0;
    bool panel_ready_ = false;
};

}  // namespace sw3566
