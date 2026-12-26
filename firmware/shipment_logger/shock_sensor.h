// Feels shocks with an Analog Devices ADXL375 (up to 200 g each way) on I2C. The chip compares 800
// readings a second by itself while the processor sleeps. When one differs by more than about 6 g from
// before, it keeps the 10 ms before and the 30 ms after, and raises its INT1 wire until it is read.
// shaken() is then called and follows the shock until it is quiet.
#pragma once
#include <math.h>

#include "i2c_bus.h"
#include "trip_log.h"

class ShockSensor {
 public:
  ShockSensor(I2cBus& bus, uint8_t interruptPin) : bus_(bus), pin_(interruptPin) {}

  // Finds the chip and starts it. The box should lie still, but it need not lie flat.
  bool begin() {
    pinMode(pin_, INPUT_PULLDOWN);  // a missing sensor must not look like a shock
    good_ = false;
    for (const uint8_t address : {0x53, 0x1D}) {
      uint8_t id = 0;
      address_ = address;
      if (!read(kDeviceId, &id, 1) || id != 0xE5) continue;
      // Full speed for the chip's own filter is 800 readings a second, the most that I2C can carry
      good_ = set(kPower, 0) && set(kRate, 0x0D) && set(kFormat, 0x0B) && set(kInterruptMap, 0) && set(kThreshold, kTriggerSteps) && set(kPower, 0x08);
      delay(5);
      haveRest_ = false;
      if (good_) good_ = rest();
      return good_;
    }
    return false;
  }
  void stop() {
    set(kInterruptEnable, 0);
    set(kPower, 0);
    good_ = false;
  }
  bool good() const { return good_; }
  bool waiting() const { return good_ && digitalRead(pin_) == HIGH; }

  // Call it every few minutes: checks that the chip still answers with its settings, learns how it
  // lies, and makes it ready for the next shock.
  bool rest() {
    uint8_t rate = 0, power = 0;
    good_ = read(kRate, &rate, 1) && rate == 0x0D && read(kPower, &power, 1) && power == 0x08;
    if (!good_) return false;
    set(kFifo, 0x00);  // no memory: the newest reading only
    float low[3], high[3], sum[3] = {};
    for (int n = 0; n < 16; n++) {
      delay(2);
      float g[3];
      if (!sample(g)) return good_ = false;
      for (int i = 0; i < 3; i++) {
        if (n == 0 || g[i] < low[i]) low[i] = g[i];
        if (n == 0 || g[i] > high[i]) high[i] = g[i];
        sum[i] += g[i];
      }
    }
    // The chip's own error can be several g, but it hardly changes. So a shock is counted from how the
    // chip reads at rest. While something shakes it, the old values are kept.
    bool still = true;
    for (int i = 0; i < 3; i++) still = still && high[i] - low[i] < 2;
    if (still || !haveRest_) {
      for (int i = 0; i < 3; i++) rest_[i] = sum[i] / 16;
      haveRest_ = true;
    }
    return good_ = arm();
  }

  // Reads what the chip kept and goes on until 0.1 s was quiet. Returns the strongest shock in tenths
  // of g, 0 if there was none, or kUnknown if the chip does not answer. Takes 2 s at the most.
  int16_t shaken() {
    const uint32_t start = millis();
    float strongest = 0;
    // Let the memory fill up
    uint8_t held = 0;
    while (read(kFifoStatus, &held, 1) && (held & 0x3F) < 32 && millis() - start < 60) delay(5);
    if (!take(held & 0x3F, strongest)) return fail();
    set(kFifo, 0x80);  // from now on the memory only bridges the time between two looks
    uint32_t moved = millis();
    while (millis() - moved < 100 && millis() - start < kLongestMs) {
      delay(10);
      float now = 0;
      if (!read(kFifoStatus, &held, 1) || !take(held & 0x3F, now)) return fail();
      if (now > kQuietG) moved = millis();
      if (now > strongest) strongest = now;
    }
    endless_ = millis() - start >= kLongestMs;
    if (!arm()) return fail();
    return static_cast<int16_t>(lroundf(strongest * 10));
  }
  // True when the last shock was still going on after 2 s: better wait a while, to spare the battery.
  bool endless() const { return endless_; }

  static constexpr float kGPerStep = 0.049f;
  static constexpr uint8_t kTriggerSteps = 8;  // of 0.78 g each

 private:
  enum : uint8_t {
    kDeviceId = 0x00, kThreshold = 0x24, kActivity = 0x27, kRate = 0x2C, kPower = 0x2D, kInterruptEnable = 0x2E,
    kInterruptMap = 0x2F, kInterruptSource = 0x30, kFormat = 0x31, kData = 0x32, kFifo = 0x38, kFifoStatus = 0x39,
  };
  static constexpr uint32_t kLongestMs = 2000;
  static constexpr float kQuietG = 3;

  bool set(uint8_t number, uint8_t value) { return bus_.writeRegister(address_, number, value); }
  bool read(uint8_t number, uint8_t* to, size_t size) { return bus_.readRegisters(address_, number, to, size); }
  int16_t fail() {
    good_ = false;
    return trip::kUnknown;
  }

  // One reading. In the chip's memory mode this is the oldest one it holds.
  bool sample(float g[3]) {
    uint8_t d[6];
    if (!read(kData, d, sizeof(d))) return false;
    for (int i = 0; i < 3; i++) g[i] = static_cast<int16_t>(d[2 * i + 1] << 8 | d[2 * i]) * kGPerStep;
    return true;
  }
  bool take(int count, float& strongest) {
    while (count-- > 0) {
      float g[3], sum = 0;
      if (!sample(g)) return false;
      for (int i = 0; i < 3; i++) sum += (g[i] - rest_[i]) * (g[i] - rest_[i]);
      const float size = sqrtf(sum);
      if (size > strongest) strongest = size;
    }
    return true;
  }
  bool arm() {
    uint8_t ignored;
    // Switching the comparison off and on makes the chip compare with how it lies now
    return set(kInterruptEnable, 0) && set(kActivity, 0x00) && set(kFifo, 0x00) && set(kFifo, 0xC0 | 8) && set(kActivity, 0xF0) &&
           read(kInterruptSource, &ignored, 1) && set(kInterruptEnable, 0x10);
  }

  I2cBus& bus_;
  uint8_t pin_, address_ = 0x53;
  bool good_ = false, haveRest_ = false, endless_ = false;
  float rest_[3] = {};
};
