// Reads the temperature from a Sensirion SHT30, SHT31, SHT35, SHT40, SHT41 or SHT45 board, and finds
// out by itself which kind it is. Between readings these chips sleep, with less than 1 uA.
#pragma once
#include "i2c_bus.h"
#include "trip_log.h"

class ShtSensor {
 public:
  explicit ShtSensor(I2cBus& bus) : bus_(bus) {}

  // The temperature in tenths of a degree, or kUnknown.
  int16_t read() {
    for (int attempt = 0; attempt < 3; attempt++) {
      // The SHT4x is tried first, because it would take the SHT3x's command for "heat yourself".
      // Once a kind has answered, the other one is not tried any more.
      for (const uint8_t kind : {4, 3}) {
        if (kind_ && kind_ != kind) continue;
        for (const uint8_t address : {0x44, 0x45}) {
          int16_t tenths;
          if (!measure(kind, address, tenths)) continue;
          kind_ = kind;
          return tenths;
        }
      }
      bus_.begin();
    }
    return trip::kUnknown;
  }

 private:
  bool measure(uint8_t kind, uint8_t address, int16_t& tenths) {
    bus_.start();
    // Highest precision: 0xFD for the SHT4x, 0x2400 for the SHT3x
    const bool asked = bus_.write(address << 1) && (kind == 4 ? bus_.write(0xFD) : bus_.write(0x24) && bus_.write(0x00));
    bus_.stop();
    if (!asked) return false;
    delay(kind == 4 ? 10 : 17);
    bus_.start();
    const bool ready = bus_.write(address << 1 | 1);
    uint8_t d[3] = {};
    if (ready) bus_.read(d, sizeof(d));
    bus_.stop();
    if (!ready || crc8(d, 2) != d[2]) return false;
    tenths = static_cast<int16_t>(lroundf((d[0] << 8 | d[1]) * 1750.0f / 65535) - 450);
    return true;
  }

  // The checksum that Sensirion's chips put after every two bytes
  static uint8_t crc8(const uint8_t* data, size_t size) {
    uint8_t crc = 0xFF;
    while (size--) {
      crc ^= *data++;
      for (int i = 0; i < 8; i++) crc = crc & 0x80 ? (crc << 1) ^ 0x31 : crc << 1;
    }
    return crc;
  }

  I2cBus& bus_;
  uint8_t kind_ = 0;
};
