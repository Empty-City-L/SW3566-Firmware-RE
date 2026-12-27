#include "sw3566/charger.hpp"

#include <cstring>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sw3566/board.hpp"

namespace sw3566 {
namespace {
constexpr const char* kTag = "charger";
constexpr uint8_t kWarningVin = 0x01;
constexpr uint8_t kWarningChipTemp = 0x02;
constexpr uint8_t kWarningNtc = 0x04;
constexpr uint8_t kWarningPortA = 0x08;
constexpr uint8_t kWarningPortC = 0x10;
}  // namespace

esp_err_t ChargerService::initialize() {
    i2c_master_bus_config_t bus_cfg = {};
    bus_cfg.i2c_port = static_cast<i2c_port_num_t>(board::kI2cPort);
    bus_cfg.sda_io_num = static_cast<gpio_num_t>(board::kI2cSda);
    bus_cfg.scl_io_num = static_cast<gpio_num_t>(board::kI2cScl);
    bus_cfg.glitch_ignore_cnt = 10;
    bus_cfg.intr_priority = 7;
    bus_cfg.flags.enable_internal_pullup = 1;

    esp_err_t err = i2c_new_master_bus(&bus_cfg, &bus_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "I2C bus init failed: %s", esp_err_to_name(err));
        return err;
    }

    i2c_device_config_t dev_cfg = {};
    dev_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev_cfg.device_address = board::kChargerAddress;
    dev_cfg.scl_speed_hz = 100000;
    dev_cfg.scl_wait_us = 2000;
    err = i2c_master_bus_add_device(bus_, &dev_cfg, &device_);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "I2C device add failed: %s", esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

esp_err_t ChargerService::read_reg8(uint8_t reg, uint8_t& value) {
    uint8_t buf[3] = {};
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; ++attempt) {
        err = i2c_master_transmit_receive(device_, &reg, 1, buf, sizeof(buf), 100);
        if (err == ESP_OK) {
            value = buf[1];  // the controller echoes the register, value is the middle byte
            std::lock_guard<std::mutex> lock(mutex_);
            fault_register_ = 0;
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    std::lock_guard<std::mutex> lock(mutex_);
    fault_register_ = reg;
    return err;
}

esp_err_t ChargerService::read_reg16(uint8_t reg, uint16_t& value) {
    uint8_t high = 0;
    uint8_t low = 0;
    esp_err_t err = read_reg8(static_cast<uint8_t>(reg - 1), high);
    if (err != ESP_OK) {
        return err;
    }
    err = read_reg8(reg, low);
    if (err != ESP_OK) {
        return err;
    }
    value = static_cast<uint16_t>((high << 8) | low);
    return ESP_OK;
}

esp_err_t ChargerService::write_reg8(uint8_t reg, uint8_t value) {
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(device_, buf, sizeof(buf), 100);
}

esp_err_t ChargerService::modify_reg8(uint8_t reg, uint8_t mask, uint8_t value) {
    uint8_t current = 0;
    esp_err_t err = read_reg8(reg, current);
    if (err != ESP_OK) {
        return err;
    }
    const uint8_t updated = static_cast<uint8_t>((current & ~mask) | (value & mask));
    return write_reg8(reg, updated);
}

esp_err_t ChargerService::bootstrap() {
    if (device_ == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    // Sequence and argument pairing recovered from 0x420104DC: writes are either
    // plain {reg,value} (0x420103EA) or masked read-modify-write (0x42010412).
    esp_err_t err = ESP_OK;
    vTaskDelay(pdMS_TO_TICKS(50));
    if ((err = modify_reg8(0x01, 0xE0, 0x60)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(5));
    if ((err = write_reg8(0x77, 0x02)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(50));
    if ((err = modify_reg8(0x71, 0xC0, 0xC0)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(50));
    if ((err = write_reg8(0x77, 0x01)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(5));

    if ((err = write_reg8(0x04, 0x8C)) != ESP_OK) return err;
    if ((err = write_reg8(0x05, 0x08)) != ESP_OK) return err;
    if ((err = write_reg8(0x06, 0x00)) != ESP_OK) return err;
    if ((err = modify_reg8(0x30, 0x08, 0x08)) != ESP_OK) return err;
    if ((err = modify_reg8(0x32, 0x80, 0x80)) != ESP_OK) return err;
    if ((err = modify_reg8(0x31, 0x08, 0x00)) != ESP_OK) return err;
    if ((err = modify_reg8(0x32, 0x10, 0x00)) != ESP_OK) return err;
    if ((err = modify_reg8(0x31, 0x04, 0x00)) != ESP_OK) return err;
    if ((err = modify_reg8(0x32, 0x20, 0x00)) != ESP_OK) return err;

    // 0x4201045A(dev, 1): select port-A sense path and load its calibration.
    if ((err = modify_reg8(0x31, 0x02, 0x02)) != ESP_OK) return err;
    if ((err = write_reg8(0x43, 0x21)) != ESP_OK) return err;
    if ((err = write_reg8(0x44, 0xD2)) != ESP_OK) return err;
    if ((err = write_reg8(0x45, 0x64)) != ESP_OK) return err;
    if ((err = modify_reg8(0x32, 0x40, 0x00)) != ESP_OK) return err;

    if ((err = modify_reg8(0x31, 0x01, 0x01)) != ESP_OK) return err;
    if ((err = write_reg8(0x46, 0x8C)) != ESP_OK) return err;
    if ((err = write_reg8(0x47, 0x64)) != ESP_OK) return err;
    if ((err = modify_reg8(0x33, 0x03, 0x00)) != ESP_OK) return err;
    if ((err = modify_reg8(0x02, 0x03, 0x03)) != ESP_OK) return err;
    if ((err = write_reg8(0x18, 0x78)) != ESP_OK) return err;
    if ((err = write_reg8(0x17, 0x1E)) != ESP_OK) return err;
    if ((err = write_reg8(0x19, 0x28)) != ESP_OK) return err;
    if ((err = write_reg8(0x02, 0xFF)) != ESP_OK) return err;
    if ((err = write_reg8(0x03, 0xFE)) != ESP_OK) return err;
    if ((err = write_reg8(0x78, 0x84)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(5));
    if ((err = modify_reg8(0x01, 0x01, 0x01)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(20));
    if ((err = modify_reg8(0x70, 0x40, 0x40)) != ESP_OK) return err;
    vTaskDelay(pdMS_TO_TICKS(10));

    uint8_t scratch = 0;
    if ((err = read_reg8(0x01, scratch)) != ESP_OK) return err;
    return read_reg8(0x98, scratch);
}

esp_err_t ChargerService::read_block(RegisterBlock& block) {
    uint32_t warnings = 0;
    esp_err_t err = read_reg16(0x93, block.vout_mv);
    if (err != ESP_OK) return err;
    err = read_reg16(0x95, block.current_ma[0]);
    if (err != ESP_OK) return err;
    err = read_reg16(0x97, block.current_ma[1]);
    if (err != ESP_OK) return err;
    if (read_reg16(0x99, block.vin_mv) != ESP_OK) warnings |= kWarningVin;
    if (read_reg16(0x9B, block.chip_temp_raw) != ESP_OK) warnings |= kWarningChipTemp;
    if (read_reg16(0xA1, block.ntc_raw) != ESP_OK) warnings |= kWarningNtc;
    if (read_reg8(0x85, block.port_status[0]) != ESP_OK) warnings |= kWarningPortA;
    if (read_reg8(0x86, block.port_status[1]) != ESP_OK) warnings |= kWarningPortC;
    block.warning_mask = warnings;
    return ESP_OK;
}

void ChargerService::publish(const Telemetry& sample) {
    std::lock_guard<std::mutex> lock(mutex_);
    telemetry_ = sample;
}

Telemetry ChargerService::telemetry() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return telemetry_;
}

uint8_t ChargerService::last_fault_register() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return fault_register_;
}

esp_err_t ChargerService::start() {
    if (device_ == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (started_) {
        return ESP_OK;
    }
    if (xTaskCreate(&ChargerService::task_entry, "charger", 4096, this, 8, nullptr) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    started_ = true;
    return ESP_OK;
}

void ChargerService::task_entry(void* arg) { static_cast<ChargerService*>(arg)->run(); }

void ChargerService::run() {
    uint32_t consecutive_errors = 0;
    while (true) {
        RegisterBlock raw{};
        const esp_err_t err = read_block(raw);
        const int64_t now_us = esp_timer_get_time();
        Telemetry sample = telemetry();
        sample.timestamp_us = now_us;

        if (err == ESP_OK) {
            consecutive_errors = 0;
            sample.consecutive_errors = 0;
            sample.sequence = ++sequence_;
            decode_sample(raw, sample);
            integrator_.update(sample, now_us);
            if (raw.warning_mask != 0 && (sequence_ == 1 || sequence_ % 25 == 0)) {
                ESP_LOGW(kTag, "optional telemetry warning mask=0x%02lx at register 0x%02x",
                         static_cast<unsigned long>(raw.warning_mask), last_fault_register());
            }
        } else {
            sample.valid = false;
            sample.consecutive_errors = ++consecutive_errors;
            if (consecutive_errors == 1 || consecutive_errors % 25 == 0) {
                ESP_LOGW(kTag, "SW3566 sample failed at register 0x%02x: %s",
                         last_fault_register(), esp_err_to_name(err));
            }
        }
        publish(sample);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

}  // namespace sw3566
