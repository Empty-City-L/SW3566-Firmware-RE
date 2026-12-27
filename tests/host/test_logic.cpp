// Portable host tests for the IDF-independent logic module.
// Build with any C++17 compiler:
//   g++ -std=c++17 -I include tests/host/test_logic.cpp src/logic.cpp -o test_logic
// (No host C++ compiler was available on the analysis machine; syntax was checked with
//  esp-clang, see docs/08-build-and-test-report.md.)
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "sw3566/logic.hpp"

using namespace sw3566;

static void test_protocol_names() {
    assert(std::string(protocol_name(0)) == "NONE");
    assert(std::string(protocol_name(1)) == "QC2.0");
    assert(std::string(protocol_name(18)) == "PD PPS");
    assert(std::string(protocol_name(20)) == "PD AVS");
    assert(std::string(protocol_name(21)) == "UNKNOWN");
}

static void test_ports() {
    PortTelemetry port;
    decode_port(static_cast<uint8_t>(0x80 | (18 << 1)), port);
    assert(port.online);
    assert(port.protocol_code == 18);
    decode_port(0x00, port);
    assert(!port.online);
}

static void test_ntc() {
    assert(ntc_c10(0) == 0);
    assert(ntc_c10(500) == 5);   // 0.5 degC
    assert(ntc_c10(100) > ntc_c10(1000));
    assert(ntc_c10(1000) > ntc_c10(5000));
}

static void test_sample() {
    RegisterBlock raw{};
    raw.vout_mv = 5000;
    raw.current_ma[0] = 1000;
    raw.current_ma[1] = 500;
    raw.vin_mv = 20000;
    raw.chip_temp_raw = 45;
    raw.port_status[0] = static_cast<uint8_t>(0x80 | (18 << 1));
    raw.port_status[1] = static_cast<uint8_t>(0x80 | (1 << 1));
    Telemetry out;
    decode_sample(raw, out);
    assert(out.valid);
    assert(out.vout_mv == 5000);
    assert(std::fabs(out.power_w - 7.5f) < 1e-6f);
    assert(out.chip_temp_c10 == 450);
    assert(out.ports[0].online && out.ports[0].protocol_code == 18);
}

static void test_energy() {
    Telemetry sample;
    sample.valid = true;
    sample.power_w = 10.0f;
    sample.ports[0].current_ma = 2000;
    EnergyIntegrator integrator;
    int64_t now = 0;
    for (int i = 0; i < 18; ++i) {
        now += 200000;
        integrator.update(sample, now);
    }
    // 3.4 s at 10 W = 0.009444 Wh
    assert(std::fabs(sample.energy_wh - (10.0f * 3.4f / 3600.0f)) < 1e-6f);
    assert(sample.charge_seconds == 3);
}

static void test_activation() {
    assert(activation_message("AABBCCDDEEFF") == "SW3566-V2:BASIC:2:AABBCCDDEEFF");
    std::vector<uint8_t> out;
    assert(base64url_decode("AAECAwQ", out));
    assert(out.size() == 5 && out[0] == 0 && out[4] == 4);
}

int main() {
    test_protocol_names();
    test_ports();
    test_ntc();
    test_sample();
    test_energy();
    test_activation();
    std::puts("host logic tests passed");
    return 0;
}
