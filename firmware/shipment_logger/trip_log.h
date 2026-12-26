// The stored readings: a ring of 32-byte records in a flash chip, oldest first. It uses no Arduino
// code, so it can also be tested on a computer.
//
// Losing power at any moment costs one record at the most. Each record has a checksum and its own
// number, which also says where it stands, so begin() finds the end again by itself. When a record
// has been sent, one byte beside it is set to 0, which flash memory allows without erasing.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <initializer_list>

namespace trip {

constexpr int16_t kUnknown = INT16_MIN;

// Anything that keeps bytes the way flash memory does
struct Memory {
  static constexpr uint32_t kSector = 4096;
  virtual uint32_t sectors() = 0;
  virtual void read(uint32_t address, void* to, size_t size) = 0;
  virtual void write(uint32_t address, const void* from, size_t size) = 0;  // only turns ones into zeros
  virtual void erase(uint32_t sector) = 0;
  virtual ~Memory() {}
};

enum RecordFlags : uint8_t {
  kAlarmed = 1 << 0,       // too warm, too cold or too strong a shock
  kFirst = 1 << 1,         // the first one after the logger started: its time may be too early
  kWasCharging = 1 << 2,
  kFaulty = 1 << 3,        // a sensor or the flash chip did not answer
};

struct Record {
  uint32_t number = 0;
  uint32_t minute = 0;               // of the logger's own clock
  int16_t temperature = kUnknown;    // tenths of a degree
  int16_t warmest = kUnknown, coldest = kUnknown;  // since the record before
  int16_t shock = kUnknown;          // the strongest since the record before, tenths of g
  uint16_t batteryMv = 0;
  uint8_t flags = 0;
};

class Log {
 public:
  static constexpr uint32_t kSize = 32, kPerSector = Memory::kSector / kSize;

  // Finds the records that are there.
  void begin(Memory& memory) {
    memory_ = &memory;
    capacity_ = memory.sectors() * kPerSector;
    next_ = first_ = unsent_ = 0;
    bool any = false;
    uint32_t newest = 0;
    for (uint32_t sector = 0; sector < memory.sectors(); sector++) {
      Record r;
      // The first one may be damaged, so four of them are tried
      for (uint32_t i = 0; i < 4; i++) {
        if (!readSlot(sector * kPerSector + i, r)) continue;
        if (!any || r.number > newest) newest = r.number;
        any = true;
        break;
      }
    }
    if (!any) return;
    // The newest block is filled up to the last place that is not blank
    const uint32_t start = newest - newest % kPerSector;
    uint32_t used = kPerSector;
    while (used > 0 && blank(start % capacity_ + used - 1)) used--;
    next_ = start + used;
    first_ = oldest();
    // Sent ones come first and unsent ones after them: look in the middle, again and again
    uint32_t low = first_, high = next_;
    while (low < high) {
      const uint32_t middle = low + (high - low) / 2;
      uint32_t at = middle;
      Record r;
      while (at < high && !read(at, r)) at++;
      if (at < high && sent(at)) low = at + 1;
      else high = middle;
    }
    unsent_ = low;
  }

  uint32_t next() const { return next_; }      // the number of the next record
  uint32_t first() const { return first_; }    // the oldest one that is still there
  uint32_t unsent() const { return unsent_; }  // the oldest one that is not marked as sent

  // Stores a record under the next number. Returns false if the memory does not keep it.
  bool add(Record& r) {
    for (int attempt = 0; attempt < 4; attempt++) {
      if (next_ % kPerSector == 0) {
        memory_->erase(next_ % capacity_ / kPerSector);
      }
      r.number = next_++;
      first_ = oldest();
      if (unsent_ < first_) unsent_ = first_;
      uint8_t bytes[kSize];
      pack(r, bytes);
      const uint32_t address = r.number % capacity_ * kSize;
      memory_->write(address, bytes, kSentByte);  // all but the "sent" byte
      Record check;
      if (read(r.number, check)) return true;
    }
    return false;
  }

  // False if it was never written, is damaged or has been overwritten.
  bool read(uint32_t number, Record& r) { return number < next_ && number >= first_ && readSlot(number % capacity_, r) && r.number == number; }

  bool sent(uint32_t number) {
    uint8_t mark = 0xFF;
    memory_->read(number % capacity_ * kSize + kSentByte, &mark, 1);
    return mark == 0;
  }
  // Marks everything before this number as sent.
  void markSentBefore(uint32_t number) {
    const uint8_t mark = 0;
    for (; unsent_ < number && unsent_ < next_; unsent_++) memory_->write(unsent_ % capacity_ * kSize + kSentByte, &mark, 1);
  }

 private:
  static constexpr uint32_t kSentByte = 31;
  uint32_t oldest() const {
    if (next_ == 0) return 0;
    const uint32_t start = (next_ - 1) / kPerSector * kPerSector + kPerSector;
    return start > capacity_ ? start - capacity_ : 0;
  }

  static uint16_t crc16(const uint8_t* data, size_t size) {
    uint16_t crc = 0xFFFF;
    while (size--) {
      crc ^= static_cast<uint16_t>(*data++) << 8;
      for (int i = 0; i < 8; i++) crc = crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1;
    }
    return crc;
  }
  static void put(uint8_t*& to, uint32_t value, int bytes) {
    while (bytes-- > 0) {
      *to++ = value & 0xFF;
      value >>= 8;
    }
  }
  static uint32_t get(const uint8_t*& from, int bytes) {
    uint32_t value = 0;
    for (int i = 0; i < bytes; i++) value |= static_cast<uint32_t>(*from++) << 8 * i;
    return value;
  }
  static void pack(const Record& r, uint8_t bytes[kSize]) {
    memset(bytes, 0xFF, kSize);
    uint8_t* to = bytes;
    put(to, r.number, 4);
    put(to, r.minute, 4);
    for (const int16_t value : {r.temperature, r.warmest, r.coldest, r.shock}) put(to, static_cast<uint16_t>(value), 2);
    put(to, r.batteryMv, 2);
    put(to, r.flags, 1);
    put(to, crc16(bytes, to - bytes), 2);
  }
  bool readSlot(uint32_t slot, Record& r) {
    uint8_t bytes[kSize];
    memory_->read(slot * kSize, bytes, kSize);
    const uint8_t* from = bytes;
    r.number = get(from, 4);
    r.minute = get(from, 4);
    for (int16_t* value : {&r.temperature, &r.warmest, &r.coldest, &r.shock}) *value = static_cast<int16_t>(get(from, 2));
    r.batteryMv = get(from, 2);
    r.flags = get(from, 1);
    const size_t length = from - bytes;
    return get(from, 2) == crc16(bytes, length) && r.number % capacity_ == slot;
  }
  bool blank(uint32_t slot) {
    uint8_t bytes[kSize];
    memory_->read(slot * kSize, bytes, kSize);
    for (const uint8_t b : bytes) if (b != 0xFF) return false;
    return true;
  }

  Memory* memory_ = nullptr;
  uint32_t capacity_ = 0, next_ = 0, first_ = 0, unsent_ = 0;
};

}  // namespace trip
