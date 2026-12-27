#include "sw3566/display.hpp"

#include <cstdio>
#include <cstring>
#include <string>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sw3566/activation.hpp"
#include "sw3566/board.hpp"
#include "sw3566/charger.hpp"
#include "sw3566/network.hpp"
#include "sw3566/settings.hpp"
#include "sw3566/web.hpp"

namespace sw3566 {
namespace {

constexpr const char* kTag = "display";

struct PanelCommand {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[4];
};

// 118-entry vendor init sequence, copied from the table at VMA 0x3C0F4C28.
constexpr PanelCommand kPanelInit[] = {
    {0xFF, 1, {0xA5}}, {0x9A, 1, {0x08}}, {0x9B, 1, {0x08}}, {0x9C, 1, {0xB0}},
    {0x9D, 1, {0x16}}, {0x9E, 1, {0xC4}}, {0x8F, 2, {0x55, 0x04}}, {0x84, 1, {0x90}},
    {0x83, 1, {0x7B}}, {0x85, 1, {0x33}}, {0x60, 1, {0x00}}, {0x70, 1, {0x00}},
    {0x61, 1, {0x02}}, {0x71, 1, {0x02}}, {0x62, 1, {0x04}}, {0x72, 1, {0x04}},
    {0x6C, 1, {0x29}}, {0x7C, 1, {0x29}}, {0x6D, 1, {0x31}}, {0x7D, 1, {0x31}},
    {0x6E, 1, {0x0F}}, {0x7E, 1, {0x0F}}, {0x66, 1, {0x21}}, {0x76, 1, {0x21}},
    {0x68, 1, {0x3A}}, {0x78, 1, {0x3A}}, {0x63, 1, {0x07}}, {0x73, 1, {0x07}},
    {0x64, 1, {0x05}}, {0x74, 1, {0x05}}, {0x65, 1, {0x02}}, {0x75, 1, {0x02}},
    {0x67, 1, {0x23}}, {0x77, 1, {0x23}}, {0x69, 1, {0x08}}, {0x79, 1, {0x08}},
    {0x6A, 1, {0x13}}, {0x7A, 1, {0x13}}, {0x6B, 1, {0x13}}, {0x7B, 1, {0x13}},
    {0x6F, 1, {0x00}}, {0x7F, 1, {0x00}}, {0x50, 1, {0x00}}, {0x52, 1, {0xD6}},
    {0x53, 1, {0x08}}, {0x54, 1, {0x08}}, {0x55, 1, {0x1E}}, {0x56, 1, {0x1C}},
    {0xA0, 3, {0x2B, 0x24, 0x00}}, {0xA1, 1, {0x87}}, {0xA2, 1, {0x86}}, {0xA5, 1, {0x00}},
    {0xA6, 1, {0x00}}, {0xA7, 1, {0x00}}, {0xA8, 1, {0x36}}, {0xA9, 1, {0x7E}},
    {0xAA, 1, {0x7E}}, {0xB9, 1, {0x85}}, {0xBA, 1, {0x84}}, {0xBB, 1, {0x83}},
    {0xBC, 1, {0x82}}, {0xBD, 1, {0x81}}, {0xBE, 1, {0x80}}, {0xBF, 1, {0x01}},
    {0xC0, 1, {0x02}}, {0xC1, 1, {0x00}}, {0xC2, 1, {0x00}}, {0xC3, 1, {0x00}},
    {0xC4, 1, {0x33}}, {0xC5, 1, {0x7E}}, {0xC6, 1, {0x7E}}, {0xC8, 2, {0x33, 0x33}},
    {0xC9, 1, {0x68}}, {0xCA, 1, {0x69}}, {0xCB, 1, {0x6A}}, {0xCC, 1, {0x6B}},
    {0xCD, 2, {0x33, 0x33}}, {0xCE, 1, {0x6C}}, {0xCF, 1, {0x6D}}, {0xD0, 1, {0x6E}},
    {0xD1, 1, {0x6F}}, {0xAB, 2, {0x03, 0x67}}, {0xAC, 2, {0x03, 0x6B}}, {0xAD, 2, {0x03, 0x68}},
    {0xAE, 2, {0x03, 0x6C}}, {0xB3, 1, {0x00}}, {0xB4, 1, {0x00}}, {0xB5, 1, {0x00}},
    {0xB6, 1, {0x32}}, {0xB7, 1, {0x7E}}, {0xB8, 1, {0x7E}}, {0xE0, 1, {0x00}},
    {0xE1, 2, {0x03, 0x0F}}, {0xE2, 1, {0x04}}, {0xE3, 1, {0x01}}, {0xE4, 1, {0x0E}},
    {0xE5, 1, {0x01}}, {0xE6, 1, {0x19}}, {0xE7, 1, {0x10}}, {0xE8, 1, {0x10}},
    {0xEA, 1, {0x12}}, {0xEB, 1, {0xD0}}, {0xEC, 1, {0x04}}, {0xED, 1, {0x07}},
    {0xEE, 1, {0x07}}, {0xEF, 1, {0x09}}, {0xF0, 1, {0xD0}}, {0xF1, 1, {0x0E}},
    {0xF9, 1, {0x17}}, {0xF2, 4, {0x2C, 0x1B, 0x0B, 0x20}}, {0xE9, 1, {0x29}},
    {0xEC, 1, {0x04}}, {0x35, 1, {0x00}}, {0x44, 2, {0x00, 0x10}}, {0x46, 1, {0x10}},
    {0xFF, 1, {0x00}}, {0x3A, 1, {0x05}}, {0x36, 1, {0xA8}},
};

std::string format_metric(float value) {
    char buf[16];
    if (value < 10.0f) {
        snprintf(buf, sizeof(buf), "%6.3f", value);
    } else if (value < 100.0f) {
        snprintf(buf, sizeof(buf), "%6.2f", value);
    } else {
        snprintf(buf, sizeof(buf), "%6.1f", value);
    }
    return buf;
}

lv_obj_t* make_label(lv_obj_t* parent, int x, int y, const lv_font_t* font, uint32_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

}  // namespace

esp_err_t DisplayService::start(SettingsStore* settings, ChargerService* charger,
                                NetworkService* network, ActivationService* activation,
                                WebService* web) {
    if (settings == nullptr || charger == nullptr || network == nullptr || activation == nullptr ||
        web == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    settings_ = settings;
    charger_ = charger;
    network_ = network;
    activation_ = activation;
    web_ = web;
    if (xTaskCreate(&DisplayService::task_entry, "display", board::kDisplayTaskStack, this,
                    board::kDisplayTaskPriority, nullptr) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void DisplayService::task_entry(void* arg) { static_cast<DisplayService*>(arg)->run(); }

esp_err_t DisplayService::init_gpio() {
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = (1ULL << board::kLcdRst) | (1ULL << board::kLcdCs) |
                       (1ULL << board::kLcdBacklight) | (1ULL << board::kLcdDc);
    cfg.mode = GPIO_MODE_OUTPUT;
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdCs), 1);
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdDc), 1);
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdBacklight), 0);
    return ESP_OK;
}

esp_err_t DisplayService::init_spi() {
    spi_bus_config_t bus = {};
    bus.mosi_io_num = board::kLcdMosi;
    bus.miso_io_num = -1;
    bus.sclk_io_num = board::kLcdSclk;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = board::kDrawBufBytes;
    esp_err_t err = spi_bus_initialize(static_cast<spi_host_device_t>(board::kSpiHost), &bus,
                                       SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        return err;
    }

    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = board::kLcdSpiHz;
    dev.mode = 0;
    dev.spics_io_num = board::kLcdCs;
    dev.queue_size = 1;
    return spi_bus_add_device(static_cast<spi_host_device_t>(board::kSpiHost), &dev, &spi_);
}

void DisplayService::write_cmd(uint8_t cmd) {
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdDc), 0);
    spi_transaction_t t = {};
    t.length = 8;
    t.flags = SPI_TRANS_USE_TXDATA;
    t.tx_data[0] = cmd;
    spi_device_polling_transmit(spi_, &t);
}

void DisplayService::write_data(const uint8_t* data, size_t len) {
    if (len == 0) {
        return;
    }
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdDc), 1);
    spi_transaction_t t = {};
    t.length = len * 8;
    t.tx_buffer = data;
    spi_device_polling_transmit(spi_, &t);
}

void DisplayService::set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    const uint8_t cols[4] = {static_cast<uint8_t>(x0 >> 8), static_cast<uint8_t>(x0),
                             static_cast<uint8_t>(x1 >> 8), static_cast<uint8_t>(x1)};
    const uint8_t rows[4] = {static_cast<uint8_t>(y0 >> 8), static_cast<uint8_t>(y0),
                             static_cast<uint8_t>(y1 >> 8), static_cast<uint8_t>(y1)};
    write_cmd(0x2A);
    write_data(cols, sizeof(cols));
    write_cmd(0x2B);
    write_data(rows, sizeof(rows));
}

void DisplayService::clear_gram() {
    static uint8_t zeros[512] = {};
    write_cmd(0x2C);
    size_t remaining = 0x231C0;
    while (remaining > 0) {
        const size_t chunk = remaining > sizeof(zeros) ? sizeof(zeros) : remaining;
        write_data(zeros, chunk);
        remaining -= chunk;
    }
}

esp_err_t DisplayService::init_panel() {
    esp_err_t err = init_gpio();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "LCD GPIO: %s", esp_err_to_name(err));
        return err;
    }
    err = init_spi();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "SPI: %s", esp_err_to_name(err));
        return err;
    }

    gpio_set_level(static_cast<gpio_num_t>(board::kLcdRst), 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(static_cast<gpio_num_t>(board::kLcdRst), 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    for (const PanelCommand& entry : kPanelInit) {
        write_cmd(entry.cmd);
        if (entry.len > 0) {
            write_data(entry.data, entry.len);
        }
    }

    write_cmd(0x11);  // sleep out
    vTaskDelay(pdMS_TO_TICKS(100));
    set_window(0, 0, board::kLcdWidth - 1, board::kLcdRamHeight - 1);
    clear_gram();
    write_cmd(0x29);  // display on
    vTaskDelay(pdMS_TO_TICKS(100));
    return ESP_OK;
}

esp_err_t DisplayService::init_backlight() {
    ledc_timer_config_t timer = {};
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = static_cast<ledc_timer_bit_t>(board::kBacklightBits);
    timer.timer_num = static_cast<ledc_timer_t>(board::kBacklightTimer);
    timer.freq_hz = board::kBacklightHz;
    timer.clk_cfg = LEDC_AUTO_CLK;
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) {
        return err;
    }
    ledc_channel_config_t channel = {};
    channel.gpio_num = board::kLcdBacklight;
    channel.speed_mode = LEDC_LOW_SPEED_MODE;
    channel.channel = static_cast<ledc_channel_t>(board::kBacklightChannel);
    channel.intr_type = LEDC_INTR_DISABLE;
    channel.timer_sel = static_cast<ledc_timer_t>(board::kBacklightTimer);
    channel.duty = 0;
    channel.hpoint = 0;
    return ledc_channel_config(&channel);
}

void DisplayService::set_backlight(uint8_t percent) {
    const uint32_t capped = percent > 100 ? 100 : percent;
    const uint32_t duty = (capped * ((1u << board::kBacklightBits) - 1)) / 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(board::kBacklightChannel), duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, static_cast<ledc_channel_t>(board::kBacklightChannel));
}

void DisplayService::flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    auto* self = static_cast<DisplayService*>(lv_display_get_user_data(disp));
    const int32_t width = area->x2 - area->x1 + 1;
    const int32_t height = area->y2 - area->y1 + 1;
    if (self != nullptr && self->spi_ != nullptr) {
        self->set_window(static_cast<uint16_t>(area->x1), static_cast<uint16_t>(area->y1),
                         static_cast<uint16_t>(area->x2), static_cast<uint16_t>(area->y2));
        self->write_cmd(0x2C);
        // The panel expects RGB565 big-endian; LVGL renders little-endian.
        lv_draw_sw_rgb565_swap(px_map, static_cast<uint32_t>(width * height));
        self->write_data(px_map, static_cast<size_t>(width) * height * 2);
    }
    lv_display_flush_ready(disp);
}

void DisplayService::build_ui() {
    lv_obj_t* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    page_dashboard_ = lv_obj_create(screen);
    lv_obj_remove_style_all(page_dashboard_);
    lv_obj_set_size(page_dashboard_, board::kLcdWidth, board::kUiHeight);
    lv_obj_set_pos(page_dashboard_, 0, 0);
    lv_obj_remove_flag(page_dashboard_, LV_OBJ_FLAG_SCROLLABLE);

    labels_[0] = make_label(page_dashboard_, 6, 2, &lv_font_montserrat_28, 0x6FD3FF);
    labels_[1] = make_label(page_dashboard_, 156, 6, &lv_font_montserrat_20, 0xFFFFFF);
    labels_[2] = make_label(page_dashboard_, 286, 6, &lv_font_montserrat_20, 0x9BE28F);
    labels_[3] = make_label(page_dashboard_, 6, 40, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[4] = make_label(page_dashboard_, 116, 40, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[5] = make_label(page_dashboard_, 236, 40, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[6] = make_label(page_dashboard_, 6, 64, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[7] = make_label(page_dashboard_, 116, 64, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[8] = make_label(page_dashboard_, 236, 64, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[9] = make_label(page_dashboard_, 6, 88, &lv_font_montserrat_14, 0xC9D4DE);
    labels_[10] = make_label(page_dashboard_, 236, 88, &lv_font_montserrat_14, 0xC9D4DE);

    page_ports_ = lv_obj_create(screen);
    lv_obj_remove_style_all(page_ports_);
    lv_obj_set_size(page_ports_, board::kLcdWidth, board::kUiHeight);
    lv_obj_set_pos(page_ports_, 0, 0);
    lv_obj_add_flag(page_ports_, LV_OBJ_FLAG_HIDDEN);
    labels_[11] = make_label(page_ports_, 6, 4, &lv_font_montserrat_20, 0x6FD3FF);

    // The AP page text is filled in update_ui(); positions are approximate.
    page_ap_ = lv_obj_create(screen);
    lv_obj_remove_style_all(page_ap_);
    lv_obj_set_size(page_ap_, board::kLcdWidth, board::kUiHeight);
    lv_obj_set_pos(page_ap_, 0, 0);
    lv_obj_add_flag(page_ap_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t* ap_label = make_label(page_ap_, 6, 8, &lv_font_montserrat_14, 0xFFFFFF);
    lv_label_set_text_static(ap_label, "AP: preparing...");
}

void DisplayService::apply_page() {
    current_page_ = settings_->page();
    lv_obj_add_flag(page_dashboard_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(page_ports_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(page_ap_, LV_OBJ_FLAG_HIDDEN);
    if (!activation_->is_activated()) {
        lv_obj_remove_flag(page_ap_, LV_OBJ_FLAG_HIDDEN);
    } else if (current_page_ == 0) {
        lv_obj_remove_flag(page_dashboard_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(page_ports_, LV_OBJ_FLAG_HIDDEN);
    }
}

void DisplayService::update_ui() {
    const Telemetry sample = charger_->telemetry();
    const NetworkStatus net = network_->status();

    if (!activation_->is_activated()) {
        lv_obj_t* label = lv_obj_get_child(page_ap_, 0);
        if (label != nullptr) {
            lv_label_set_text_fmt(label, "AP: %s\nPASSWORD: %s\nIP: http://192.168.4.1",
                                  activation_->ap_ssid().c_str(),
                                  settings_->ap_password().c_str());
        }
        return;
    }

    if (!sample.valid) {
        lv_label_set_text(labels_[0], "--");
        lv_label_set_text(labels_[1], "");
        lv_label_set_text(labels_[2], "");
        lv_label_set_text(labels_[3], "SW3566 DATA INVALID");
        lv_label_set_text(labels_[4], "");
        lv_label_set_text(labels_[5], "");
        return;
    }

    const uint32_t total_ma = sample.ports[0].current_ma + sample.ports[1].current_ma;
    lv_label_set_text(labels_[0], (format_metric(sample.vout_mv / 1000.0f) + "V").c_str());
    lv_label_set_text(labels_[1], (format_metric(total_ma / 1000.0f) + "A").c_str());
    lv_label_set_text(labels_[2], (format_metric(sample.power_w) + "W").c_str());
    lv_label_set_text_fmt(labels_[3], "VIN:   %.1fV", sample.vin_mv / 1000.0f);
    lv_label_set_text_fmt(labels_[4], "PROTO: %s", protocol_name(sample.ports[0].protocol_code));
    lv_label_set_text_fmt(labels_[5], "CHIP:  %.1f", sample.chip_temp_c10 / 10.0f);
    lv_label_set_text_fmt(labels_[6], "NTC:   %.1f", sample.ntc_temp_c10 / 10.0f);
    lv_label_set_text_fmt(labels_[7], "NRG:   %.2fWh", sample.energy_wh);
    if (net.state == NetworkStatus::kConnected && !net.ssid.empty()) {
        lv_label_set_text_fmt(labels_[9], "WIFI:  %s", net.ssid.c_str());
    } else {
        lv_label_set_text_fmt(labels_[9], "TIME:  %02lu:%02lu:%02lu",
                              static_cast<unsigned long>(sample.charge_seconds / 3600),
                              static_cast<unsigned long>((sample.charge_seconds % 3600) / 60),
                              static_cast<unsigned long>(sample.charge_seconds % 60));
    }
    lv_label_set_text_fmt(labels_[10], "VOUT:   %.2fV", sample.vout_mv / 1000.0f);

    lv_label_set_text_fmt(labels_[11], "PORT A: %s   PORT C: %s\nPROTO: %s   PROTO: %s\n%.3fA  %.3fA",
                          sample.ports[0].online ? "ONLINE" : "OFFLINE",
                          sample.ports[1].online ? "ONLINE" : "OFFLINE",
                          protocol_name(sample.ports[0].protocol_code),
                          protocol_name(sample.ports[1].protocol_code),
                          sample.ports[0].current_ma / 1000.0f,
                          sample.ports[1].current_ma / 1000.0f);
}

void DisplayService::run() {
    esp_err_t err = init_panel();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "initialize_panel() failed");
        vTaskDelete(nullptr);
        return;
    }
    panel_ready_ = true;

    lv_init();
    uint8_t* buf1 =
        static_cast<uint8_t*>(heap_caps_malloc(board::kDrawBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    uint8_t* buf2 =
        static_cast<uint8_t*>(heap_caps_malloc(board::kDrawBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (buf1 == nullptr || buf2 == nullptr) {
        ESP_LOGE(kTag, "buffer1 && buffer2 ? ESP_OK : ESP_ERR_NO_MEM");
        vTaskDelete(nullptr);
        return;
    }

    display_ = lv_display_create(board::kLcdWidth, board::kUiHeight);
    lv_display_set_user_data(display_, this);
    lv_display_set_flush_cb(display_, &DisplayService::flush_cb);
    lv_display_set_buffers(display_, buf1, buf2, board::kDrawBufBytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    esp_timer_create_args_t tick_args = {};
    tick_args.callback = [](void*) { lv_tick_inc(1); };
    tick_args.arg = nullptr;
    tick_args.name = "lv_tick";
    esp_timer_handle_t tick_timer = nullptr;
    if (esp_timer_create(&tick_args, &tick_timer) != ESP_OK ||
        esp_timer_start_periodic(tick_timer, 1000) != ESP_OK) {
        ESP_LOGE(kTag, "esp_timer_start_periodic(tick_timer, 1000) failed");
        vTaskDelete(nullptr);
        return;
    }

    if (init_backlight() != ESP_OK) {
        ESP_LOGW(kTag, "backlight init failed");
    }
    build_ui();
    apply_page();
    set_backlight(settings_->brightness());

    uint8_t last_brightness = settings_->brightness();
    while (true) {
        const uint8_t brightness = settings_->brightness();
        if (brightness != last_brightness) {
            set_backlight(brightness);
            last_brightness = brightness;
        }
        update_ui();
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

}  // namespace sw3566
