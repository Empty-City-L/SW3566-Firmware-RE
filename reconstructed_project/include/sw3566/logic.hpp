// Pure (IDF-independent) logic recovered from the firmware image.
// Every constant here traces back to a concrete address; see docs/03-code-analysis.md.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sw3566 {

// Raw register block polled from the SW3566 charger controller (I2C 0x45).
struct RegisterBlock {
    uint16_t vout_mv = 0;         // regs 0x92/0x93
    uint16_t current_ma[2] = {};  // regs 0x94/0x95 (A), 0x96/0x97 (C)
    uint16_t vin_mv = 0;          // regs 0x98/0x99
    uint16_t chip_temp_raw = 0;   // regs 0x9A/0x9B
    uint16_t ntc_raw = 0;         // regs 0xA0/0xA1
    uint8_t port_status[2] = {};  // regs 0x85 (port A), 0x86 (port C)
    uint32_t warning_mask = 0;    // bit0: vin, bit1: chip temp, bit2: ntc, bit3/4: port status
};

struct PortTelemetry {
    bool online = false;
    uint16_t current_ma = 0;
    uint8_t protocol_code = 0xFF;
};

struct Telemetry {
    uint64_t sequence = 0;
    int64_t timestamp_us = 0;
    bool valid = false;
    uint32_t consecutive_errors = 0;
    uint32_t warnings = 0;
    uint16_t vout_mv = 0;
    uint16_t vin_mv = 0;
    int16_t chip_temp_c10 = 0;
    int16_t ntc_temp_c10 = 0;
    PortTelemetry ports[2] = {};
    float power_w = 0.0f;
    float energy_wh = 0.0f;
    uint32_t charge_seconds = 0;
};

// Protocol byte layout (regs 0x85/0x86): bit7 = online, bits5:1 = protocol index.
constexpr uint8_t kProtocolMask = 0x1F;
constexpr uint8_t kProtocolMax = 20;  // above this the firmware reports "UNKNOWN"
constexpr uint16_t kChargingThresholdMa = 50;

const char* protocol_name(uint8_t code);

// NTC conversion performed by the firmware: Steinhart-Hart with B = 3950 style
// coefficients, result scaled by 10 (0.1 degC).
int16_t ntc_c10(uint16_t raw);

void decode_port(uint8_t status, PortTelemetry& out);
void decode_sample(const RegisterBlock& raw, Telemetry& out);

// Energy/time accumulation loop semantics of the 200 ms polling task.
class EnergyIntegrator {
  public:
    void reset();
    void update(Telemetry& sample, int64_t now_us);

  private:
    bool active_ = false;
    int64_t last_us_ = 0;
    double energy_wh_ = 0.0;
    uint64_t charge_us_ = 0;
};

// Activation: token = "ACTB2-" + base64url(ECDSA P-256 signature) over
// "SW3566-V2:BASIC:2:" + <device id> (SHA-256 digest).
std::string activation_message(std::string_view device_id);
bool base64url_decode(std::string_view text, std::vector<uint8_t>& out);

}  // namespace sw3566
