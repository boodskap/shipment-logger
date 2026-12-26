// Decides when a reading is complete, and what it says. It uses no Arduino code, so it can also be
// tested on a computer. Times are in milliseconds, temperatures and shocks in tenths.
#pragma once
#include "trip_log.h"

namespace trip {

struct Limits {
  uint32_t periodMs;
  int16_t high, low, shock;
};

class Watch {
 public:
  static constexpr uint32_t kShockGapMs = 5 * 60000;  // strong shocks make at most one early reading in this time
  static constexpr int16_t kStep = 5;  // half a degree back inside the limits before the alarm ends

  // A new temperature, or kUnknown when the sensor does not answer.
  void temperature(int16_t tenths, const Limits& limits) {
    temperature_ = tenths;
    if (tenths == kUnknown) return;
    if (warmest_ == kUnknown || tenths > warmest_) warmest_ = tenths;
    if (coldest_ == kUnknown || tenths < coldest_) coldest_ = tenths;
    const bool out = tenths > limits.high || tenths < limits.low;
    const bool wellIn = tenths <= limits.high - kStep && tenths >= limits.low + kStep;
    const bool narrow = limits.high - limits.low < 2 * kStep;  // no room for the half degree
    if (out != outside_ && (out || wellIn || narrow)) {
      outside_ = out;
      news_ = true;
    }
    if (out) alarmed_ = true;
  }
  // The strongest shock of an event, or kUnknown when the sensor does not answer.
  void shock(int16_t tenths, const Limits& limits) {
    if (tenths == kUnknown) return;
    if (shock_ == kUnknown || tenths > shock_) shock_ = tenths;
    if (tenths > limits.shock) alarmed_ = strong_ = true;
  }
  // The sensor answers, so "no shock" is a fact.
  void feeling() { if (shock_ == kUnknown) shock_ = 0; }

  // Whether the reading should be stored now.
  bool complete(uint32_t now, const Limits& limits) const {
    if (!started_ || news_ || now - closedAt_ >= limits.periodMs) return true;
    return strong_ && (!hadStrong_ || now - strongAt_ >= kShockGapMs);
  }
  // Ends the reading and starts the next one.
  Record close(uint32_t now) {
    Record r;
    r.temperature = temperature_;
    r.warmest = warmest_;
    r.coldest = coldest_;
    r.shock = shock_;
    if (alarmed_) r.flags |= kAlarmed;
    if (!started_) r.flags |= kFirst;
    if (strong_) {
      hadStrong_ = true;
      strongAt_ = now;
    }
    started_ = true;
    closedAt_ = now;
    warmest_ = coldest_ = temperature_;
    shock_ = kUnknown;
    alarmed_ = outside_;
    news_ = strong_ = false;
    return r;
  }

 private:
  bool started_ = false, news_ = false, outside_ = false, alarmed_ = false, strong_ = false, hadStrong_ = false;
  uint32_t closedAt_ = 0, strongAt_ = 0;
  int16_t temperature_ = kUnknown, warmest_ = kUnknown, coldest_ = kUnknown, shock_ = kUnknown;
};

// Minutes since the logger was first switched on. millis() starts again after seven weeks, this does not.
class Clock {
 public:
  void begin(uint32_t minute, uint32_t now) {
    minute_ = minute;
    at_ = now;
  }
  uint32_t minute(uint32_t now) {
    const uint32_t passed = (now - at_) / 60000;
    minute_ += passed;
    at_ += passed * 60000;
    return minute_;
  }

 private:
  uint32_t minute_ = 0, at_ = 0;
};

// Which stored reading goes out next, and when. At the home receiver every reading is answered. Over
// LoRaWAN only a question to the network is, so readings stay "not sent" until an answer has come, and
// after two questions in a row without one, everything since the last answer is sent again.
class Sender {
 public:
  void begin(Log& log) { next_ = log.unsent(); }
  uint32_t next(Log& log) {
    if (next_ < log.first()) next_ = log.first();
    Record r;
    while (next_ < log.next() && !log.read(next_, r)) next_++;  // a damaged one
    return next_;
  }
  bool waiting(Log& log) { return next(log) < log.next(); }
  uint32_t left(Log& log) { return log.next() - next(log); }

  // When nobody answered, it only tries again with a new reading.
  bool due(Log& log, uint32_t now, uint32_t gapMs) {
    if (next_ >= log.next()) return false;  // asked 20 times a second, so the memory is read last
    return (log.next() != triedAtNext_ || (heard_ && now - triedAt_ >= gapMs)) && waiting(log);
  }
  void trying(Log& log, uint32_t now) {
    triedAt_ = now;
    triedAtNext_ = log.next();
  }

  // Home receiver: it answered, or it did not.
  void answered(Log& log, bool yes) {
    heard_ = yes;
    if (yes) log.markSentBefore(++next_);
  }

  // LoRaWAN: whether to ask the network with this message
  bool shouldAsk(uint32_t now, uint32_t everyMs) const { return !heard_ || !everHeard_ || now - heardAt_ >= everyMs; }
  // The message went out. asked: with a question. Without an answer it isn't known who heard it.
  void sent(Log& log, uint32_t now, bool asked, bool answer) {
    if (answer) {
      heard_ = everHeard_ = true;
      heardAt_ = now;
      silent_ = 0;
      log.markSentBefore(++next_);
      return;
    }
    if (!asked) {
      next_++;
      return;
    }
    heard_ = false;
    if (silent_ < UINT16_MAX) silent_++;
    if (silent_ >= 2) next_ = log.unsent();
  }
  // The logger has just joined: the network hears it, but nobody knows whether this message arrived.
  void joined() {
    heard_ = true;
    everHeard_ = false;
  }
  // The message could not be sent at all.
  void failed() { heard_ = false; }
  uint16_t silent() const { return silent_; }  // questions in a row without an answer
  void forgetSilence() { silent_ = 0; }

 private:
  uint32_t next_ = 0, triedAt_ = 0, triedAtNext_ = UINT32_MAX, heardAt_ = 0;
  bool heard_ = false, everHeard_ = false;
  uint16_t silent_ = 0;
};

}  // namespace trip
