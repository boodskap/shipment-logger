// Two wires for the temperature sensor and the shock sensor. The radio uses the XIAO's usual I2C pins,
// so this speaks I2C on two others in plain code. Both wires need pull-up resistors to 3.3 V.
#pragma once
#include <Arduino.h>

class I2cBus {
 public:
  I2cBus(uint8_t clock, uint8_t data) : clock_(clock), data_(data) {}

  // Also frees a sensor that was cut off in the middle of an answer, by a restart of the chip.
  void begin() {
    digitalWrite(clock_, LOW);
    digitalWrite(data_, LOW);
    release(data_);
    for (int i = 0; i < 9; i++) {
      low(clock_);
      release(clock_);
    }
    start();
    stop();
  }

  void start() {
    release(data_);
    release(clock_);
    low(data_);
    low(clock_);
  }
  void stop() {
    low(data_);
    release(clock_);
    release(data_);
  }
  // Returns whether somebody acknowledged it.
  bool write(uint8_t byte) {
    for (int i = 7; i >= 0; i--) {
      if (byte >> i & 1) release(data_);
      else low(data_);
      release(clock_);
      low(clock_);
    }
    return !readBit();
  }
  void read(uint8_t* to, size_t size) {
    for (size_t n = 0; n < size; n++) {
      uint8_t byte = 0;
      for (int i = 0; i < 8; i++) byte = byte << 1 | readBit();
      if (n + 1 < size) low(data_);  // "more, please"
      else release(data_);
      release(clock_);
      low(clock_);
      to[n] = byte;
    }
  }

  bool writeRegister(uint8_t address, uint8_t number, uint8_t value) {
    start();
    const bool good = write(address << 1) && write(number) && write(value);
    stop();
    return good;
  }
  bool readRegisters(uint8_t address, uint8_t number, uint8_t* to, size_t size) {
    start();
    bool good = write(address << 1) && write(number);
    if (good) {
      start();
      good = write(address << 1 | 1);
    }
    if (good) read(to, size);
    stop();
    return good;
  }

 private:
  // A wire is pulled to 0 V, or let go. The output is always set to 0 V, so only the direction changes.
  void low(uint8_t pin) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    delayMicroseconds(1);
  }
  void release(uint8_t pin) {
    pinMode(pin, INPUT);
    delayMicroseconds(2);
  }
  bool readBit() {
    release(data_);
    release(clock_);
    const bool bit = digitalRead(data_) == HIGH;
    low(clock_);
    return bit;
  }
  uint8_t clock_, data_;
};
