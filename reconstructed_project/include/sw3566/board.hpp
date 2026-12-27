// Hardware constants recovered from the firmware. Pin numbers are literal
// immediates passed to GPIO/I2C/SPI/LEDC configuration (see docs/05).
#pragma once

#include <cstdint>

namespace sw3566::board {

// I2C bus for the SW3566 charger controller (0x45, 100 kHz).
inline constexpr int kI2cPort = 0;
inline constexpr int kI2cSda = 4;
inline constexpr int kI2cScl = 5;
inline constexpr uint16_t kChargerAddress = 0x45;

// LCD on SPI2 (host id 1). MISO is unused.
inline constexpr int kSpiHost = 1;
inline constexpr int kLcdSclk = 0;
inline constexpr int kLcdMosi = 1;
inline constexpr int kLcdCs = 6;
inline constexpr int kLcdDc = 10;
inline constexpr int kLcdRst = 3;
inline constexpr int kLcdBacklight = 7;
inline constexpr int kLcdSpiHz = 40 * 1000 * 1000;

inline constexpr int kLcdWidth = 428;
inline constexpr int kLcdRamHeight = 168;  // row window written at init
inline constexpr int kUiHeight = 142;      // LVGL display height
inline constexpr int kDrawBufBytes = 428 * 20 * 2;

inline constexpr int kBacklightTimer = 0;
inline constexpr int kBacklightChannel = 0;
inline constexpr int kBacklightHz = 5000;
inline constexpr int kBacklightBits = 13;

inline constexpr int kDisplayTaskStack = 8 * 1024;
inline constexpr int kDisplayTaskPriority = 6;
inline constexpr int kChargerTaskPriority = 8;

}  // namespace sw3566::board
