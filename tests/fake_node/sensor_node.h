// Stands in for the shared sensor_node.h: settings, files, a battery, a serial port and LoRaWAN's state.
#pragma once
#include <stdarg.h>
#include <stdio.h>

#include <map>
#include <string>
#include <vector>

#include "Arduino.h"
#include "config.h"
#include "sensor_link.h"

void prepareSensor();
void measure(sensorlink::Report& report, float chipC);
bool reportNow();
void reported(bool delivered);
void beforeRestart();

constexpr uint8_t PIN_CHARGE_STATUS = 23;
constexpr uint16_t LINK_CHECK_EVERY = 24;
enum Link : uint8_t { kHomeReceiver = 0, kLorawan = 1 };
struct Settings {
  uint8_t link = kHomeReceiver;
  sensorlink::Items<sensorlink::kMaxSettings> product;
};
extern Settings settings;
extern uint16_t silentUplinks, fakeBatteryMv;
struct FakeLorawan {
  bool joined = false;
  uint32_t waitMs = 0;
  int cleared = 0;
  bool isActivated() const { return joined; }
  uint32_t timeUntilUplink() const { return waitMs; }
  void clearSession() { joined = false; cleared++; }
};
extern FakeLorawan lorawan;
struct FakeSerial {
  bool open = false;
  std::string text;
  explicit operator bool() const { return open; }
  int available() const { return 0; }
  int read() { return -1; }
  void print(const char* t) { text += t; }
  void println(const char* t) { text += t; text += "\n"; }
  void printf(const char* format, ...) {
    char line[256];
    va_list a;
    va_start(a, format);
    vsnprintf(line, sizeof(line), format, a);
    va_end(a);
    text += line;
  }
};
extern FakeSerial Serial;
#define LOG(...) do { if (Serial) Serial.printf(__VA_ARGS__); } while (0)

extern std::map<std::string, std::vector<uint8_t>> fakeFiles;
inline bool readFile(const char* name, void* data, size_t size) {
  if (!fakeFiles.count(name) || fakeFiles[name].size() != size) return false;
  memcpy(data, fakeFiles[name].data(), size);
  return true;
}
inline bool writeFile(const char* name, const void* data, size_t size) {
  const uint8_t* d = static_cast<const uint8_t*>(data);
  fakeFiles[name] = std::vector<uint8_t>(d, d + size);
  return true;
}
inline uint16_t readBatteryMv() { return fakeBatteryMv; }
inline int32_t setting(uint8_t code) { return settings.product.get(code, 0); }
inline void stillRunning() {}
inline void beginNode() {
  settings.product = {};
  for (const sensorlink::Item& i : PRODUCT_SETTINGS) settings.product.add(i.code, i.value);
  prepareSensor();
}
inline void runNode() {}
