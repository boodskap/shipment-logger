// Pretend chips at the ends of the wires. They only see the wires going up and down, so the tests also
// cover the program's own I2C and SPI. They behave as their data sheets are understood, no more.
#pragma once
#include <functional>
#include <vector>

#include "Arduino.h"

// ---------- I2C ----------

struct I2cChip {
  bool there = true;
  std::vector<uint8_t> addresses;
  virtual ~I2cChip() {}
  virtual void begin(bool reading) = 0;       // addressed
  virtual bool take(uint8_t byte) = 0;        // returns whether it acknowledges
  virtual uint8_t give() = 0;
  virtual bool ready() { return true; }       // acknowledges a request to read
};

// Follows the two wires, as any chip on them does.
struct I2cWires {
  std::vector<I2cChip*> chips;
  bool clock = true, data = true;   // as the master leaves them
  bool holding = false;             // a chip pulls the data wire down
  I2cChip* on = nullptr;
  enum { kIdle, kAddress, kWrite, kRead } state = kIdle;
  int bit = 0;
  uint8_t byte = 0;
  bool more = false;

  bool level() const { return data && !holding; }
  void set(bool newClock, bool newData) {
    const bool before = level();
    const bool clockBefore = clock;
    clock = newClock;
    data = newData;
    if (clockBefore && clock && before != level()) {
      holding = false;
      state = level() ? kIdle : kAddress;  // stop or start
      bit = 0;
      byte = 0;
    } else if (!clockBefore && clock) {
      rise();
    } else if (clockBefore && !clock) {
      fall();
    }
  }
  void rise() {
    if (state == kIdle) return;
    if (state == kRead) {
      if (bit == 8) more = !level();
    } else if (bit < 8) {
      byte = byte << 1 | level();
    }
    bit++;
  }
  void fall() {
    if (state == kIdle || bit == 0) return;
    if (state == kRead) {
      if (bit < 8) holding = !(byte >> (7 - bit) & 1);
      else if (bit == 8) holding = false;  // the master answers now
      else if (more) next();
      else { holding = false; state = kIdle; }
      return;
    }
    if (bit == 8) {
      bool ack = false;
      if (state == kAddress) {
        on = nullptr;
        for (I2cChip* c : chips)
          for (const uint8_t a : c->addresses)
            if (c->there && a == byte >> 1) on = c;
        ack = on && (!(byte & 1) || on->ready());
        if (ack) on->begin(byte & 1);
      } else {
        ack = on && on->take(byte);
      }
      holding = ack;
      acked_ = ack;
    } else if (bit == 9) {
      holding = false;
      const bool reading = state == kAddress && (byte & 1);
      state = !acked_ ? kIdle : reading ? kRead : kWrite;
      bit = 0;
      byte = 0;
      if (state == kRead) next();
    }
  }
  void next() {
    byte = on->give();
    bit = 0;
    holding = !(byte >> 7);
  }

 private:
  bool acked_ = false;
};

struct FakeSht : I2cChip {
  bool four = false;
  double celsius = 21.5;
  bool damaged = false;
  std::vector<uint8_t> asked;
  uint64_t readyAt = 0;
  int at = 0;
  FakeSht() { addresses = {0x44}; }
  void begin(bool reading) override {
    if (!reading) asked.clear();
    at = 0;
  }
  bool take(uint8_t b) override {
    asked.push_back(b);
    if (four) {
      if (asked.size() == 1 && b == 0xFD) readyAt = fakeUs + 8300;
      return true;
    }
    if (asked.size() == 1) return b == 0x24;
    readyAt = fakeUs + 15000;
    return true;
  }
  bool ready() override { return readyAt && fakeUs >= readyAt; }
  uint8_t give() override {
    const uint16_t raw = static_cast<uint16_t>((celsius + 45) / 175 * 65535 + 0.5);
    const uint8_t d[2] = {uint8_t(raw >> 8), uint8_t(raw & 0xFF)};
    if (at < 2) return d[at++];
    uint8_t crc = 0xFF;
    for (const uint8_t b : d) {
      crc ^= b;
      for (int i = 0; i < 8; i++) crc = crc & 0x80 ? (crc << 1) ^ 0x31 : crc << 1;
    }
    at++;
    return crc ^ (damaged ? 1 : 0);
  }
};

// ADXL375: 800 readings a second, activity against how it lay when the comparison was switched on,
// 32 readings of memory in bypass, stream and trigger mode, and the wire INT1.
struct FakeShockChip : I2cChip {
  uint8_t reg[64] = {};
  std::function<void(double t, double g[3])> motion;  // t in seconds
  uint64_t nextUs = 0;
  std::vector<std::vector<int16_t>> fifo;
  int16_t newest[3] = {}, reference[3] = {};
  bool haveReference = false, triggered = false;
  int after = 0;
  uint8_t pointer = 0;
  bool first = false;
  uint8_t buffer[6] = {};
  FakeShockChip() { addresses = {0x53}; powerUp(); }
  void powerUp() {
    memset(reg, 0, sizeof(reg));
    reg[0x00] = 0xE5;
    reg[0x2C] = 0x0A;
    fifo.clear();
    triggered = haveReference = false;
  }
  bool interrupt() const { return there && (reg[0x30] & reg[0x2E] & ~reg[0x2F] & 0x10); }
  void time() {
    const bool on = reg[0x2D] & 8 && reg[0x2C] == 0x0D;
    if (!on) { nextUs = fakeUs; return; }
    while (nextUs <= fakeUs) {
      double g[3] = {0, 0, 1};
      if (motion) motion(nextUs / 1e6, g);
      const double fault[3] = {2.5, -1.5, 4};  // the chip's own error at rest
      for (int i = 0; i < 3; i++) {
        double steps = (g[i] + fault[i]) / 0.049;
        if (steps > 4095) steps = 4095;
        if (steps < -4096) steps = -4096;
        newest[i] = static_cast<int16_t>(lround(steps));
      }
      nextUs += 1250;
      sample();
    }
  }
  void sample() {
    if (reg[0x27] & 0x70) {
      if (!haveReference) memcpy(reference, newest, sizeof(newest));
      haveReference = true;
      for (int i = 0; i < 3; i++) if (abs(newest[i] - reference[i]) * 0.049 > reg[0x24] * 0.78) reg[0x30] |= 0x10;
    }
    const int mode = reg[0x38] >> 6;
    if (mode == 0) return;
    if (mode == 3) {
      if (!triggered && interrupt()) triggered = true;
      if (triggered && fifo.size() >= 32) return;
      if (!triggered && fifo.size() >= static_cast<size_t>(reg[0x38] & 31)) fifo.erase(fifo.begin());
    } else if (fifo.size() >= 32) {
      if (mode == 1) return;
      fifo.erase(fifo.begin());
    }
    fifo.push_back({newest[0], newest[1], newest[2]});
  }
  void begin(bool reading) override {
    time();
    first = !reading;
    if (reading && pointer == 0x32) {
      std::vector<int16_t> v = {newest[0], newest[1], newest[2]};
      if (!fifo.empty()) { v = fifo.front(); fifo.erase(fifo.begin()); }
      for (int i = 0; i < 3; i++) { buffer[2 * i] = v[i] & 0xFF; buffer[2 * i + 1] = static_cast<uint16_t>(v[i]) >> 8; }
    }
  }
  bool take(uint8_t b) override {
    if (first) { pointer = b & 0x3F; first = false; return true; }
    if (pointer == 0x27 && !(reg[0x27] & 0x70)) haveReference = false;
    reg[pointer] = b;
    if (pointer == 0x38 && b >> 6 == 0) { fifo.clear(); triggered = false; }
    pointer++;
    return true;
  }
  uint8_t give() override {
    const uint8_t p = pointer++;
    if (p >= 0x32 && p < 0x38) return buffer[p - 0x32];
    if (p == 0x39) return static_cast<uint8_t>(fifo.size()) | (triggered ? 0x80 : 0);
    if (p == 0x30) { const uint8_t v = reg[0x30]; reg[0x30] = 0; return v; }
    return reg[p];
  }
};

// ---------- SPI flash ----------

struct FakeFlash {
  bool there = true, stuck = false;  // stuck: it answers but keeps nothing new
  std::vector<uint8_t> bytes = std::vector<uint8_t>(2 << 20, 0xFF);
  bool asleep = false, writable = false;
  bool level[32] = {};
  int bit = 0;
  uint8_t in = 0, out = 0;
  std::vector<uint8_t> got;
  uint64_t busyUntil = 0;
  int erased = 0, writes = 0, mistakes = 0;
  int cutAfter = -1;  // loses power after this many more bytes written

  void set(uint32_t pin, bool high) {
    const bool before = level[pin];
    level[pin] = high;
    if (pin == 25 && before && !high) { bit = 0; got.clear(); }
    if (pin == 25 && !before && high) finish();
    if (level[25] || !level[22] || !level[23]) return;
    if (pin == 21 && !before && high) {
      in = in << 1 | level[20];
      if (++bit == 8) { bit = 0; got.push_back(in); }
    }
    if (pin == 21 && before && !high && bit == 0) out = answer();
  }
  bool dataOut() const { return !level[25] && there && (out >> (7 - (bit == 0 ? 7 : bit - 1)) & 1); }
  uint32_t address() const { return got[1] << 16 | got[2] << 8 | got[3]; }
  uint8_t answer() {
    if (got.empty() || (asleep && got[0] != 0xAB)) return 0xFF;
    static const uint8_t id[3] = {0x85, 0x60, 0x15};
    if (got[0] == 0x9F && got.size() <= 3) return id[got.size() - 1];
    if (got[0] == 0x05) return fakeUs < busyUntil;
    if (got[0] == 0x03 && got.size() >= 4) return bytes[(address() + got.size() - 4) % bytes.size()];
    return 0xFF;
  }
  void finish() {
    if (got.empty() || !there) return;
    if (asleep) { if (got[0] == 0xAB) asleep = false; return; }
    if (fakeUs < busyUntil && got[0] != 0x05) { mistakes++; return; }
    if (got[0] == 0xB9) asleep = true;
    if (got[0] == 0x06) writable = true;
    if (got[0] == 0x20) {
      if (!writable || got.size() != 4) { mistakes++; return; }
      if (!stuck && cutAfter != 0) memset(&bytes[address() & ~4095u], 0xFF, 4096);
      writable = false;
      busyUntil = fakeUs + 20000;
      erased++;
    }
    if (got[0] == 0x02) {
      if (!writable || got.size() < 5) { mistakes++; return; }
      const uint32_t a = address();
      if ((a & 255) + got.size() - 4 > 256) mistakes++;
      for (size_t i = 4; i < got.size(); i++) {
        if (cutAfter == 0) break;
        if (cutAfter > 0) cutAfter--;
        if (!stuck) bytes[a + i - 4] &= got[i];
      }
      writable = false;
      busyUntil = fakeUs + 2000;
      writes++;
    }
  }
};
