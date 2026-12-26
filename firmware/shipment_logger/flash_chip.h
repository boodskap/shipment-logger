// The spare 2 MB flash chip on the XIAO nRF52840 (Puya P25Q16H), spoken to in plain code on its own
// six wires. It sleeps between uses. sensor_node.h puts it to sleep too, so start this after beginNode().
#pragma once
#include <Arduino.h>

#include "trip_log.h"

class FlashChip : public trip::Memory {
 public:
  bool begin() {
    for (const uint32_t pin : {kSelect, kClock, kIn, kProtect, kHold}) {
      nrf_gpio_pin_set(pin);  // not selected, not write protected, not on hold
      nrf_gpio_cfg_output(pin);
    }
    nrf_gpio_pin_clear(kClock);
    nrf_gpio_cfg_input(kOut, NRF_GPIO_PIN_PULLDOWN);
    uint8_t id[3] = {};
    wake();
    command(0x9F);
    get(id, sizeof(id));
    done();
    sleep();
    // The third number is the size, as a power of two. The maker may use another make of chip.
    return id[0] != 0x00 && id[0] != 0xFF && id[2] >= 0x15 && id[2] <= 0x18;
  }

  uint32_t sectors() override { return 512; }
  void read(uint32_t address, void* to, size_t size) override {
    wake();
    command(0x03, address);
    get(static_cast<uint8_t*>(to), size);
    done();
    sleep();
  }
  // At most 32 bytes that belong to one record, so they never cross a page of 256.
  void write(uint32_t address, const void* from, size_t size) override {
    wake();
    allowWriting();
    command(0x02, address);
    for (size_t i = 0; i < size; i++) put(static_cast<const uint8_t*>(from)[i]);
    done();
    waitUntilDone();
    sleep();
  }
  void erase(uint32_t sector) override {
    wake();
    allowWriting();
    command(0x20, sector * kSector);
    done();
    waitUntilDone();
    sleep();
  }

 private:
  static constexpr uint32_t kSelect = 25, kClock = 21, kIn = 20, kOut = 24, kProtect = 22, kHold = 23;  // on port 0

  void put(uint8_t byte) {
    for (int i = 7; i >= 0; i--) {
      nrf_gpio_pin_write(kIn, byte >> i & 1);
      nrf_gpio_pin_set(kClock);
      nrf_gpio_pin_clear(kClock);
    }
  }
  void get(uint8_t* to, size_t size) {
    while (size--) {
      uint8_t byte = 0;
      for (int i = 0; i < 8; i++) {
        nrf_gpio_pin_set(kClock);
        byte = byte << 1 | (nrf_gpio_pin_read(kOut) ? 1 : 0);
        nrf_gpio_pin_clear(kClock);
      }
      *to++ = byte;
    }
  }
  void command(uint8_t code) {
    nrf_gpio_pin_clear(kSelect);
    put(code);
  }
  void command(uint8_t code, uint32_t address) {
    command(code);
    for (int shift = 16; shift >= 0; shift -= 8) put(address >> shift & 0xFF);
  }
  void done() {
    nrf_gpio_pin_set(kSelect);
    delayMicroseconds(1);
  }
  void wake() {
    command(0xAB);
    done();
    delayMicroseconds(50);
  }
  void sleep() {
    command(0xB9);
    done();
    delayMicroseconds(5);
  }
  void allowWriting() {
    command(0x06);
    done();
  }
  // A record takes about 2 ms and erasing a block about 20 ms. Gives up after half a second.
  void waitUntilDone() {
    for (int i = 0; i < 500; i++) {
      uint8_t status = 0;
      command(0x05);
      get(&status, 1);
      done();
      if (!(status & 1)) return;
      delay(1);
    }
  }
};

// Takes over when the flash chip does not answer: 1024 readings in the processor's own memory, lost
// when the battery is empty or the logger starts again.
class SpareMemory : public trip::Memory {
 public:
  void begin() { memset(bytes_, 0xFF, sizeof(bytes_)); }
  uint32_t sectors() override { return kSectors; }
  void read(uint32_t address, void* to, size_t size) override { memcpy(to, bytes_ + address, size); }
  void write(uint32_t address, const void* from, size_t size) override {
    for (size_t i = 0; i < size; i++) bytes_[address + i] &= static_cast<const uint8_t*>(from)[i];
  }
  void erase(uint32_t sector) override { memset(bytes_ + sector * kSector, 0xFF, kSector); }

 private:
  static constexpr uint32_t kSectors = 8;
  uint8_t bytes_[kSectors * kSector];
};
