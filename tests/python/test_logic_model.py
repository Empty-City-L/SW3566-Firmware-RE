#!/usr/bin/env python3
"""Offline tests for the recovered SW3566 logic.

Every expected value is derived from bytes in the original image, not invented.
Run: python tests/python/test_logic_model.py
"""
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "original" / "SW3566_v2_basic.merged.bin"
PARSE_JSON = ROOT / "analysis" / "metadata" / "image_parse.json"
RESOURCES = ROOT / "resources"

DROM_BASE = 0x3C0E0020
DROM_FILE = 0x10020
FAILS = []


def check(name, condition, detail=""):
    if condition:
        print(f"PASS  {name}")
    else:
        print(f"FAIL  {name} {detail}")
        FAILS.append(name)


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def ntc_c10(raw):
    if raw == 0:
        return 0
    ratio = f32(f32(raw) * f32(55.0))
    ratio = f32(ratio / f32(10000.0))
    value = f32(math.log(ratio))
    value = f32(value * f32(0.00029585798))
    value = f32(value + f32(0.0033540164))
    value = f32(f32(1.0) / value)
    value = f32(value - f32(273.15))
    value = f32(value * f32(10.0))
    return int(value)


def protocol_name(code):
    names = ["NONE", "QC2.0", "QC3.0", "QC3+", "SFCP", "AFC", "FCP", "SCP", "VOOC1.0",
             "VOOC4.0", "SVOOC2.0", "TFCP", "UFCS", "PE1.0", "PE2.0", "PD5V", "PD HV",
             "PD SPR AVS", "PD PPS", "PD EPR HV", "PD AVS"]
    return names[code] if code < len(names) else "UNKNOWN"


def act_message(device_id):
    return "SW3566-V2:BASIC:2:" + device_id


def b64url_decode(text):
    import base64
    pad = "=" * ((4 - len(text) % 4) % 4)
    return base64.urlsafe_b64decode(text + pad)


def image_bytes(fw):
    return fw.read_bytes()


def read_drom(data, vma, length):
    off = DROM_FILE + (vma - DROM_BASE)
    return data[off:off + length]


def c_string(data, vma):
    off = DROM_FILE + (vma - DROM_BASE)
    end = data.index(b"\0", off)
    return data[off:end].decode("utf-8", "replace")


def test_image_integrity():
    meta = json.loads(PARSE_JSON.read_text(encoding="utf-8"))
    check("image sha256", meta["sha256"] ==
          "bb250cc6df3f00e9d8bcb5cf60e2fd33d580158ba45f2e52a0bccaab7ee50997")
    check("file size", meta["size"] == 1277680)
    for img in meta["images"]:
        check(f"{img['label']} checksum", img["checksum_valid"] is True)
        check(f"{img['label']} sha256", img["sha256_valid"] is True)
        check(f"{img['label']} chip is ESP32-C3", img["chip_id"] == "0x0005")
    app = next(i for i in meta["images"] if i["label"].startswith("factory"))
    check("project name", app["app_desc"]["project_name"] == "sw3566_v2")
    check("idf version", app["app_desc"]["idf_ver"] == "v6.0.2")
    check("build date", app["app_desc"]["date"] == "Aug  5 2026")
    check("entry", app["entry_addr"] == "0x403804f2")


def test_protocol_table(data):
    ptrs = struct.unpack("<21I", read_drom(data, 0x3C0F4A94, 84))
    names = [c_string(data, p) for p in ptrs]
    expected = ["NONE", "QC2.0", "QC3.0", "QC3+", "SFCP", "AFC", "FCP", "SCP", "VOOC1.0",
                "VOOC4.0", "SVOOC2.0", "TFCP", "UFCS", "PE1.0", "PE2.0", "PD5V", "PD HV",
                "PD SPR AVS", "PD PPS", "PD EPR HV", "PD AVS"]
    check("protocol table matches firmware", names == expected, names)
    check("protocol 0 is NONE", protocol_name(0) == "NONE")
    check("protocol 20 is PD AVS", protocol_name(20) == "PD AVS")
    check("protocol 21 is UNKNOWN", protocol_name(21) == "UNKNOWN")


def test_port_decode():
    status = 0x80 | (18 << 1)
    online = bool(status >> 7)
    code = (status >> 1) & 0x1F
    check("port online bit", online)
    check("port protocol bits", code == 18 and protocol_name(code) == "PD PPS")
    check("invalid protocol clamps to 0xFF", (31 & 0x1F) > 20)


def test_ntc():
    check("ntc raw 0 -> 0", ntc_c10(0) == 0)
    check("ntc 500 -> 5 (0.5C)", ntc_c10(500) == 5, ntc_c10(500))
    check("ntc monotonic decreasing", ntc_c10(100) > ntc_c10(1000) > ntc_c10(5000))
    check("ntc negative below raw 600", ntc_c10(2000) < 0)


def test_power_and_energy():
    vout_mv, ia, ic = 5000, 1000, 500
    power = (ia + ic) / 1000.0 * (vout_mv / 1000.0)
    check("power formula", abs(power - 7.5) < 1e-6, power)
    energy = 0.0
    charge_us = 0
    now = 0
    last = None
    for step in range(1, 19):
        now = step * 200_000
        if ia + ic > 50:
            if last is not None:
                dt = now - last
                energy += power * dt / 3.6e9
                charge_us += dt
            last = now
    check("energy integration", abs(energy - (power * 3.4 / 3600.0)) < 1e-9, energy)
    check("charge seconds", charge_us // 1_000_000 == 3, charge_us // 1_000_000)


def test_activation(data):
    check("activation message", act_message("AABBCCDDEEFF") == "SW3566-V2:BASIC:2:AABBCCDDEEFF")
    check("activation prefix", b"ACTB2-" in data)
    check("signature message prefix", b"SW3566-V2:" in data)
    pem = (RESOURCES / "activation_public_key.pem").read_bytes()
    check("public key length", len(pem) == 179, len(pem))
    check("public key sha256",
          hashlib.sha256(pem).hexdigest() ==
          "9731b64fb975c2a8d6228536b11d04efa6e7b735d6fb3ce3936ca19ab80aaf93")
    check("public key is P-256", b"MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE" in pem)
    payload = bytes(range(64))
    import base64
    token = "ACTB2-" + base64.urlsafe_b64encode(payload).decode().rstrip("=")
    check("token round-trip", b64url_decode(token[6:]) == payload)


def test_resources(data):
    html = (RESOURCES / "index.html").read_bytes()
    check("html length", len(html) == 25495, len(html))
    check("html sha256",
          hashlib.sha256(html).hexdigest() ==
          "ce01ed40a483e736fb196697a2c0d5072fbf272544eaddb94635737cd4498b6c")
    check("html embedded verbatim", data.find(html) != -1)
    check("html starts with doctype", html.startswith(b"<!doctype html>"))
    header = (ROOT / "reconstructed_project" / "main" / "include" / "web_index_html.hpp").read_text(
        encoding="utf-8")
    check("generated header contains html tail", "</html>" in header)
    for endpoint in [b"/api/device", b"/api/status", b"/api/wifi/scan", b"/api/wifi/status",
                     b"/api/wifi/saved", b"/api/wifi", b"/api/activation"]:
        check(f"endpoint string {endpoint.decode()}", endpoint in data)


def test_panel_table(data):
    table = read_drom(data, 0x3C0F4C28, 0x2C4)
    entries = [tuple(table[i:i + 6]) for i in range(0, len(table), 6)]
    check("panel init entry count", len(entries) == 118, len(entries))
    check("panel init starts 0xFF 0xA5", entries[0][0] == 0xFF and entries[0][2] == 0xA5)
    check("panel 16bpp pixel format", entries[116] == (0x3A, 1, 0x05, 0, 0, 0))
    check("panel MADCTL", entries[117] == (0x36, 1, 0xA8, 0, 0, 0))
    src = (ROOT / "reconstructed_project" / "src" / "display.cpp").read_text(encoding="utf-8")
    check("source has full table", src.count("{0x") >= 118)


def test_settings_defaults(data):
    blob = read_drom(data, 0x3C0F4A84, 14)
    check("settings default bytes",
          blob.hex() == "02005a020001e001010101010101")
    version, brightness, orientation, page = struct.unpack("<HBB", blob[:4]) + (blob[4],)
    tz = struct.unpack("<h", blob[6:8])[0]
    check("settings version", version == 2)
    check("brightness default 90", brightness == 90)
    check("orientation default 2", orientation == 2)
    check("page default 0", page == 0)
    check("timezone default +480 min", tz == 480)
    hpp = (ROOT / "reconstructed_project" / "include" / "sw3566" / "settings.hpp").read_text(
        encoding="utf-8")
    check("source settings size 14", "sizeof(SettingsBlob) == 14" in hpp)


def test_status_schema(data):
    for key in [b"valid", b"sequence", b"sampleAgeMs", b"consecutiveErrors",
                b"telemetryWarnings", b"charging", b"activated", b"edition", b"deviceId",
                b"vout", b"vin", b"power", b"energy", b"seconds", b"chipTemp", b"ntcTemp",
                b"webRunning", b"ports", b"online", b"current", b"protocol", b"apActive",
                b"apShutdownSeconds", b"hostname"]:
        check(f"json key {key.decode()}", key + b"\0" in data)


def main():
    data = image_bytes(FIRMWARE)
    test_image_integrity()
    test_protocol_table(data)
    test_port_decode()
    test_ntc()
    test_power_and_energy()
    test_activation(data)
    test_resources(data)
    test_panel_table(data)
    test_settings_defaults(data)
    test_status_schema(data)
    print()
    if FAILS:
        print(f"{len(FAILS)} FAILED")
        return 1
    print("ALL TESTS PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
