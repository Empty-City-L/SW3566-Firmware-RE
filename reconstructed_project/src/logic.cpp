#include "sw3566/logic.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sw3566 {
namespace {

// String table resolved from the pointer array at 0x3C0F4A94.
constexpr const char* kProtocolNames[] = {
    "NONE",   "QC2.0", "QC3.0", "QC3+",     "SFCP",       "AFC",        "FCP",
    "SCP",    "VOOC1.0", "VOOC4.0", "SVOOC2.0", "TFCP",   "UFCS",       "PE1.0",
    "PE2.0",  "PD5V",  "PD HV", "PD SPR AVS", "PD PPS",   "PD EPR HV",  "PD AVS",
};

// Float constants loaded from 0x3C0F49AC..0x3C0F49C4 by the sampling routine.
constexpr float kNtcScale = 55.0f;          // 0x425c0000
constexpr float kNtcDivisor = 10000.0f;     // 0x461c4000
constexpr float kNtcB = 0.00029585798f;     // 0x399b1d63
constexpr float kNtcA = 0.0033540164f;      // 0x3b5bcf0f
constexpr float kKelvin = 273.15f;          // 0x43889333
constexpr float kNtcOutputScale = 10.0f;    // 0x41200000
constexpr double kUsPerWh = 3.6e9;          // 3600 s * 1e6 us

}  // namespace

const char* protocol_name(uint8_t code) {
    if (code < sizeof(kProtocolNames) / sizeof(kProtocolNames[0])) {
        return kProtocolNames[code];
    }
    return "UNKNOWN";
}

int16_t ntc_c10(uint16_t raw) {
    if (raw == 0) {
        return 0;
    }
    const float ratio = static_cast<float>(raw) * kNtcScale / kNtcDivisor;
    const float inv_t = 1.0f / (kNtcA + kNtcB * std::log(ratio));
    const float celsius = inv_t - kKelvin;
    const float scaled = celsius * kNtcOutputScale;
    if (!std::isfinite(scaled)) {
        return 0;
    }
    return static_cast<int16_t>(scaled);
}

void decode_port(uint8_t status, PortTelemetry& out) {
    out.online = (status >> 7) != 0;
    const uint8_t code = static_cast<uint8_t>((status >> 1) & kProtocolMask);
    out.protocol_code = (code <= kProtocolMax) ? code : 0xFF;
}

void decode_sample(const RegisterBlock& raw, Telemetry& out) {
    out.valid = true;
    out.warnings = raw.warning_mask;
    out.vout_mv = raw.vout_mv;
    out.vin_mv = raw.vin_mv;
    out.ports[0].current_ma = raw.current_ma[0];
    out.ports[1].current_ma = raw.current_ma[1];
    const uint32_t chip = static_cast<uint32_t>(raw.chip_temp_raw) * 10u;
    out.chip_temp_c10 = static_cast<int16_t>(std::min<uint32_t>(chip, 0x7FFF));
    out.ntc_temp_c10 = ntc_c10(raw.ntc_raw);
    // Online/protocol bits come from the per-port status registers.
    PortTelemetry a = out.ports[0];
    PortTelemetry c = out.ports[1];
    decode_port(raw.port_status[0], a);
    decode_port(raw.port_status[1], c);
    out.ports[0] = a;
    out.ports[1] = c;
    // 0x420107D4: (currentA + currentC) / 1000 * (vout / 1000)
    out.power_w = (static_cast<float>(a.current_ma + c.current_ma) / 1000.0f) *
                  (static_cast<float>(raw.vout_mv) / 1000.0f);
}

void EnergyIntegrator::reset() {
    active_ = false;
    last_us_ = 0;
    energy_wh_ = 0.0;
    charge_us_ = 0;
}

void EnergyIntegrator::update(Telemetry& sample, int64_t now_us) {
    const uint32_t total_ma = sample.ports[0].current_ma + sample.ports[1].current_ma;
    if (sample.valid && total_ma > kChargingThresholdMa) {
        if (active_ && last_us_ > 0 && now_us > last_us_) {
            const int64_t dt_us = now_us - last_us_;
            energy_wh_ += static_cast<double>(sample.power_w) * static_cast<double>(dt_us) / kUsPerWh;
            charge_us_ += static_cast<uint64_t>(dt_us);
        }
        active_ = true;
        last_us_ = now_us;
    } else {
        active_ = false;
        last_us_ = 0;
    }
    sample.energy_wh = static_cast<float>(energy_wh_);
    sample.charge_seconds = static_cast<uint32_t>(charge_us_ / 1000000ULL);
}

std::string activation_message(std::string_view device_id) {
    std::string msg = "SW3566-V2:BASIC:2:";
    msg.append(device_id.data(), device_id.size());
    return msg;
}

bool base64url_decode(std::string_view text, std::vector<uint8_t>& out) {
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int8_t table[256];
    std::memset(table, -1, sizeof(table));
    for (int8_t i = 0; i < 64; ++i) {
        table[static_cast<uint8_t>(kAlphabet[i])] = i;
    }

    std::string input;
    input.reserve(text.size() + 4);
    for (char c : text) {
        if (c == '-') {
            input.push_back('+');
        } else if (c == '_') {
            input.push_back('/');
        } else {
            input.push_back(c);
        }
    }
    while (input.size() % 4 != 0) {
        input.push_back('=');
    }

    out.clear();
    uint32_t acc = 0;
    int bits = 0;
    for (char c : input) {
        if (c == '=') {
            break;
        }
        const int8_t v = table[static_cast<uint8_t>(c)];
        if (v < 0) {
            return false;
        }
        acc = (acc << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((acc >> bits) & 0xFF));
        }
    }
    return true;
}

}  // namespace sw3566
