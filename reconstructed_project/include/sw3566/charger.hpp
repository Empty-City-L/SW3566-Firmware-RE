#pragma once

#include <mutex>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "sw3566/logic.hpp"

namespace sw3566 {

class ChargerService {
  public:
    esp_err_t initialize();
    esp_err_t bootstrap();
    esp_err_t start();

    Telemetry telemetry() const;
    uint8_t last_fault_register() const;
    bool ready() const { return device_ != nullptr; }

  private:
    static void task_entry(void* arg);
    void run();
    esp_err_t read_reg8(uint8_t reg, uint8_t& value);
    esp_err_t read_reg16(uint8_t reg, uint16_t& value);
    esp_err_t write_reg8(uint8_t reg, uint8_t value);
    esp_err_t modify_reg8(uint8_t reg, uint8_t mask, uint8_t value);
    esp_err_t read_block(RegisterBlock& block);
    void publish(const Telemetry& sample);

    bool started_ = false;
    bool sampling_ = false;
    i2c_master_bus_handle_t bus_ = nullptr;
    i2c_master_dev_handle_t device_ = nullptr;
    mutable std::mutex mutex_;
    Telemetry telemetry_{};
    EnergyIntegrator integrator_{};
    uint64_t sequence_ = 0;
    uint8_t fault_register_ = 0;
};

}  // namespace sw3566
