// The ring of stored readings and the rules for sending, without any chip. Runs on a computer: tests/run.sh
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../firmware/shipment_logger/trip_log.h"
#include "../firmware/shipment_logger/trip_watch.h"

static int checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

struct Ram : trip::Memory {
  std::vector<uint8_t> b;
  int cut = -1;  // power is lost after so many more bytes
  int erased = 0;
  explicit Ram(int n) : b(n * kSector, 0xFF) {}
  uint32_t sectors() override { return b.size() / kSector; }
  void read(uint32_t a, void* to, size_t n) override { memcpy(to, &b[a], n); }
  void write(uint32_t a, const void* from, size_t n) override {
    for (size_t i = 0; i < n; i++) {
      if (cut == 0) return;
      if (cut > 0) cut--;
      b[a + i] &= static_cast<const uint8_t*>(from)[i];
    }
  }
  void erase(uint32_t s) override { if (cut != 0) memset(&b[s * kSector], 0xFF, kSector); erased++; }
};

trip::Record make(uint32_t minute) { trip::Record r; r.minute = minute; r.temperature = minute % 700 - 200; r.shock = 0; return r; }

int main() {
  {  // empty, then restarts at every length, over three rounds of the ring
    Ram ram(4);
    trip::Log log;
    log.begin(ram);
    CHECK(log.next() == 0 && log.unsent() == 0);
    for (uint32_t i = 0; i < 1600; i++) {
      trip::Record r = make(i);
      CHECK(log.add(r) && r.number == i);
      if (i % 3 == 0) log.markSentBefore(i / 2);
      trip::Log again;
      again.begin(ram);
      CHECK(again.next() == log.next() && again.first() == log.first() && again.unsent() == log.unsent());
      CHECK(log.next() - log.first() >= (i < 384 ? i + 1 : 385) && log.next() - log.first() <= 512);
      for (const uint32_t n : {again.first(), (again.first() + i) / 2, i}) CHECK(again.read(n, r) && r.minute == n && r.temperature == make(n).temperature);
      CHECK(!again.read(i + 1, r) && (again.first() == 0 || !again.read(again.first() - 1, r)));
    }
    CHECK(ram.erased == 13);
  }
  for (int cut = 0; cut < 32 * 140; cut++) {  // power lost at any byte costs one record at the most
    Ram ram(3);
    trip::Log log;
    log.begin(ram);
    for (uint32_t i = 0; i < 380; i++) { trip::Record r = make(i); log.add(r); }
    log.markSentBefore(300);
    ram.cut = cut;
    uint32_t last = 379;
    for (uint32_t i = 380; i < 530 && ram.cut != 0; i++) {
      trip::Record r = make(i);
      if (log.add(r) && ram.cut != 0) last = r.number;
    }
    ram.cut = -1;
    trip::Log again;
    again.begin(ram);
    trip::Record r;
    CHECK(again.next() > last && again.next() <= last + 2);
    CHECK(again.read(last, r));
    CHECK(again.unsent() == (300 > again.first() ? 300 : again.first()));
    r = make(9);
    const uint32_t before = again.next();
    CHECK(again.add(r) && r.number >= before);
    CHECK(again.read(r.number, r) && r.minute == 9);
  }
  {  // the first records of a block are damaged; memory full of rubbish
    Ram ram(4);
    trip::Log log;
    log.begin(ram);
    for (uint32_t i = 0; i < 200; i++) { trip::Record r = make(i); log.add(r); }
    ram.b[128 * 32] ^= 1;
    ram.b[129 * 32 + 5] ^= 1;
    trip::Log again;
    again.begin(ram);
    CHECK(again.next() == 200);
    trip::Record r;
    CHECK(!again.read(128, r) && again.read(130, r));
    for (uint8_t& x : ram.b) x = rand();
    again.begin(ram);
    CHECK(again.next() == 0);
    for (uint32_t i = 0; i < 300; i++) { r = make(i); CHECK(again.add(r)); }
    trip::Log third;
    third.begin(ram);
    CHECK(third.next() == 300 && third.unsent() == 0);
  }
  {  // readings: normal, limits, shocks
    const trip::Limits l = {1800000, 400, 0, 500};
    trip::Watch w;
    uint32_t t = 4294000000u;  // millis() starts again on the way
    CHECK(w.complete(t, l));
    w.temperature(215, l);
    w.feeling();
    trip::Record r = w.close(t);
    CHECK(r.flags == trip::kFirst && r.temperature == 215 && r.warmest == 215 && r.shock == 0);
    for (int i = 1; i < 6; i++) { t += 300000; w.temperature(215 + i * (i % 2 ? 10 : -10), l); w.feeling(); CHECK(!w.complete(t, l)); }
    t += 300000;
    CHECK(w.complete(t, l));
    r = w.close(t);
    CHECK(r.flags == 0 && r.warmest == 265 && r.coldest == 175 && r.temperature == 265);
    w.temperature(401, l);
    CHECK(w.complete(t + 1, l));
    r = w.close(t + 1);
    CHECK(r.flags == trip::kAlarmed && r.warmest == 401);
    w.temperature(398, l);  // not half a degree back yet
    CHECK(!w.complete(t + 2, l));
    w.temperature(395, l);
    CHECK(w.complete(t + 3, l));
    r = w.close(t + 3);
    CHECK(r.flags == trip::kAlarmed);  // it was too warm since the reading before
    w.temperature(390, l);
    CHECK(!w.complete(t + 4, l));
    r = w.close(t + 4);
    CHECK(r.flags == 0);
    w.temperature(-1, l);
    CHECK(w.complete(t + 5, l) && w.close(t + 5).flags == trip::kAlarmed);
    w.temperature(100, l);
    w.close(t + 6);
    w.shock(499, l);
    CHECK(!w.complete(t + 7, l));
    w.shock(812, l);
    w.shock(300, l);
    CHECK(w.complete(t + 8, l));
    r = w.close(t + 8);
    CHECK(r.shock == 812 && r.flags == trip::kAlarmed);
    w.shock(900, l);  // the next strong one waits until five minutes have passed
    CHECK(!w.complete(t + 200000, l) && w.complete(t + 300008, l));
    r = w.close(t + 300008);
    CHECK(r.shock == 900 && r.flags == trip::kAlarmed);
    w.shock(trip::kUnknown, l);
    w.temperature(trip::kUnknown, l);
    r = w.close(t + 300009);
    CHECK(r.shock == trip::kUnknown && r.temperature == trip::kUnknown && r.warmest == 100);
    CHECK(w.close(t).warmest == trip::kUnknown);
    const trip::Limits crossed = {1800000, 0, 10, 500};  // nonsense limits must not end the readings
    w.temperature(5, crossed);
    w.close(t);
    w.temperature(5, crossed);
    CHECK(!w.complete(t + 1, crossed));
  }
  {  // the clock
    trip::Clock c;
    c.begin(100, 4294960000u);
    CHECK(c.minute(4294960000u + 59999) == 100 && c.minute(4294960000u + 60000) == 101);
    uint32_t t = 4294960000u + 60000;
    for (int i = 0; i < 100000; i++) { t += 59999; c.minute(t); }
    CHECK(c.minute(t) == 101 + 5999900000ull / 60000);
  }
  {  // home receiver: oldest first, tries again only with something new, and nothing twice
    Ram ram(4);
    trip::Log log;
    log.begin(ram);
    trip::Sender s;
    s.begin(log);
    CHECK(!s.due(log, 0, 1000));
    for (uint32_t i = 0; i < 5; i++) { trip::Record r = make(i); log.add(r); }
    CHECK(s.due(log, 0, 1000) && s.next(log) == 0 && s.left(log) == 5);
    s.trying(log, 0);
    s.answered(log, false);
    CHECK(!s.due(log, 999999, 1000));
    trip::Record r = make(5);
    log.add(r);
    CHECK(s.due(log, 999999, 1000));
    for (uint32_t i = 0; i < 6; i++) {
      CHECK(s.next(log) == i && s.due(log, i * 1000 + 1000000, 1000));
      s.trying(log, i * 1000 + 1000000);
      s.answered(log, true);
      CHECK(!s.due(log, i * 1000 + 1000999, 1000));
      CHECK(log.unsent() == i + 1);
    }
    CHECK(!s.waiting(log));
  }
  {  // LoRaWAN: sent only counts after an answer
    Ram ram(4);
    trip::Log log;
    log.begin(ram);
    trip::Sender s;
    s.begin(log);
    for (uint32_t i = 0; i < 30; i++) { trip::Record r = make(i); log.add(r); }
    s.joined();
    CHECK(s.next(log) == 0 && s.shouldAsk(0, 1000));
    s.sent(log, 0, true, true);
    CHECK(log.unsent() == 1 && !s.shouldAsk(999, 1000) && s.shouldAsk(1000, 1000));
    for (int i = 0; i < 5; i++) s.sent(log, 10 + i, false, false);
    CHECK(s.next(log) == 6 && log.unsent() == 1);
    s.sent(log, 1000, true, true);
    CHECK(log.unsent() == 7);
    for (int i = 0; i < 5; i++) s.sent(log, 1010 + i, false, false);
    s.sent(log, 2000, true, false);
    CHECK(s.next(log) == 12 && s.shouldAsk(2001, 1000));
    s.trying(log, 2000);
    CHECK(!s.due(log, 9999999, 1000));  // nobody there: waits for a new reading
    s.sent(log, 3000, true, false);
    CHECK(s.next(log) == 7 && log.unsent() == 7);  // all that nobody confirmed goes out again
    s.sent(log, 4000, true, true);
    CHECK(log.unsent() == 8 && s.next(log) == 8 && s.silent() == 0);
  }
  printf("Stored readings: %d checks passed\n", checks);
}
