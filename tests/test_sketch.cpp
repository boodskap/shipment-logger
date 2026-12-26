// Runs the sketch itself against pretend chips on its wires. Runs on a computer: tests/run.sh
#include <cstdio>
#include <cstdlib>

#include "sensor_node.h"

#include "fake_chips.h"

uint64_t fakeUs = 0;
FakePower fakePower;
Settings settings;
uint16_t silentUplinks = 0, fakeBatteryMv = 4000;
FakeLorawan lorawan;
FakeSerial Serial;
std::map<std::string, std::vector<uint8_t>> fakeFiles;

FakeSht sht;
FakeShockChip shocky;
I2cWires wires;
FakeFlash flash;
bool output[32] = {}, high[32] = {}, charging = false, d0Cut = false;

void delayMicroseconds(uint32_t us) { fakeUs += us; }
void delay(uint32_t ms) { fakeUs += ms * 1000ull; }
void updateWires() { wires.set(!output[D6] || high[D6], !output[D7] || high[D7]); }
void pinMode(uint8_t pin, uint8_t mode) { output[pin] = mode == OUTPUT; if (pin == D6 || pin == D7) updateWires(); }
void digitalWrite(uint8_t pin, uint8_t level) { high[pin] = level; if (pin == D6 || pin == D7) updateWires(); }
int digitalRead(uint8_t pin) {
  if (pin == D7) return wires.level();
  if (pin == PIN_CHARGE_STATUS) return charging ? LOW : HIGH;
  if (pin == D0) { shocky.time(); return shocky.interrupt(); }
  return LOW;
}
void nrf_gpio_cfg_output(uint32_t) {}
void nrf_gpio_cfg_input(uint32_t, int) {}
void nrf_gpio_pin_write(uint32_t pin, uint32_t level) { flash.set(pin, level); }
uint32_t nrf_gpio_pin_read(uint32_t pin) { return pin == 24 && flash.dataOut(); }

#include "shipment_logger.cpp"

static int checks = 0;
#define CHECK(x) do { checks++; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

struct Sent { uint32_t ms; std::map<int, int> v; };
std::vector<Sent> heard;
bool inRange = true, networkHears = true;
int tries = 0;

// What sensor_node.h does in one round, as far as the sketch can tell
void round() {
  sensorlink::Report r;
  measure(r, 25);
  tries++;
  bool delivered;
  if (settings.link == kHomeReceiver) {
    fakeUs += inRange ? 600000 : 6000000;
    delivered = inRange;
  } else if (!lorawan.joined) {
    fakeUs += 8000000;
    delivered = lorawan.joined = inRange;
    if (delivered) { silentUplinks = networkHears ? 1 : 1; }
  } else {
    fakeUs += 2500000;
    const bool question = silentUplinks % LINK_CHECK_EVERY == 0;
    if (question && inRange && networkHears) silentUplinks = 1;
    else silentUplinks++;
    delivered = true;
  }
  if (inRange && r.values.count) {
    Sent s;
    s.ms = millis();
    for (size_t i = 0; i < r.values.count; i++) s.v[r.values.list[i].code] = r.values.list[i].value;
    heard.push_back(s);
  }
  reported(delivered);
}
uint32_t lastRound = 0;
void run(double minutes) {
  const uint64_t end = fakeUs + static_cast<uint64_t>(minutes * 6e7);
  while (fakeUs < end) {
    const bool now = reportNow();
    if (now && millis() - lastRound >= 5000) { round(); lastRound = millis(); }
    if (millis() - lastRound > setting(sensorlink::kPeriodS) * 1050u && fakeBatteryMv >= BATTERY_STOP_MV) { round(); lastRound = millis(); }
    delay(SLEEP_STEP_MS);
  }
}
void powerUp() {
  // The program's own memory is fresh; the chips keep what they keep
  bus = I2cBus(D6, D7);
  thermometer.~ShtSensor(); new (&thermometer) ShtSensor(bus);
  shockSensor.~ShockSensor(); new (&shockSensor) ShockSensor(bus, D0);
  watch = trip::Watch();
  sender = trip::Sender();
  tripLog = trip::Log();
  tripClock = trip::Clock();
  flashFault = temperatureFault = shockFault = ready = resting = asking = wasJoined = sending = endless = false;
  lookedAt = endlessAt = 0;
  setup();
}
// Half a sine wave of so many g for so many milliseconds, starting at a time in seconds
struct Hit { double at, g, ms; int axis; };
std::vector<Hit> hits;
void shake(double t, double g[3]) {
  for (const Hit& h : hits) {
    const double x = (t - h.at) * 1000 / h.ms;
    if (x >= 0 && x <= 1) g[h.axis] += h.g * sin(3.14159265 * x);
  }
}
double nowS() { return fakeUs / 1e6; }

int main() {
  using namespace sensorlink;
  wires.chips = {&sht, &shocky};
  shocky.motion = shake;
  powerUp();
  run(0.2);
  CHECK(heard.size() == 1);
  CHECK(heard[0].v[kTemperature] == 215 && heard[0].v[kWarmest] == 215 && heard[0].v[kColdest] == 215);
  CHECK(heard[0].v[kReadingAge] == 0 && heard[0].v[kShock] == 0 && heard[0].v[kStored] == 0 && heard[0].v[kAlarm] == 0);
  CHECK(!heard[0].v.count(kSensorFault));
  CHECK(flash.mistakes == 0);

  // A normal day: a reading every half hour, no more
  heard.clear();
  run(24 * 60);
  printf("In 24 hours: %zu readings heard, flash written %d times\n", heard.size(), flash.writes);
  CHECK(heard.size() >= 47 && heard.size() <= 50);
  for (Sent& s : heard) CHECK(s.v[kReadingAge] == 0 && s.v[kStored] == 0);

  // Shocks of a known size, at any moment between two looks, are told within seconds
  double worst = 1;
  for (int i = 0; i < 40; i++) {
    run(6);
    heard.clear();
    const double g = 60 + 3 * i, ms = 4 + i % 9;
    hits = {{nowS() + 3 + i * 0.0137, g, ms, i % 3}};
    run(0.3);
    CHECK(heard.size() == 1 && heard[0].v[kAlarm] == 1);
    const double ratio = heard[0].v[kShock] / 10.0 / g;
    if (ratio < worst) worst = ratio;
    CHECK(ratio > 0.9 && ratio < 1.02);
  }
  printf("Shocks of 4 to 12 ms: the lowest reading was %.0f%% of the real one\n", worst * 100);

  // Below the limit: stored with the next reading, no alarm. Below 6 g: nothing.
  run(6);
  heard.clear();
  hits = {{nowS() + 60, 30, 8, 0}};
  run(5);
  CHECK(heard.empty());
  run(27);
  CHECK(heard.size() == 1 && heard[0].v[kShock] > 270 && heard[0].v[kShock] < 306 && heard[0].v[kAlarm] == 0);
  heard.clear();
  hits = {{nowS() + 60, 5, 8, 0}};
  run(31);
  CHECK(heard.size() == 1 && heard[0].v[kShock] == 0);

  // A fall down the stairs: the strongest of several blows, the last one 0.35 s after the first
  run(6);
  heard.clear();
  const double t0 = nowS() + 2;
  hits = {{t0, 40, 6, 0}, {t0 + 0.09, 70, 6, 1}, {t0 + 0.18, 55, 6, 2}, {t0 + 0.27, 130, 6, 0}, {t0 + 0.35, 20, 6, 1}};
  run(0.2);
  CHECK(heard.size() == 1 && heard[0].v[kShock] > 1200 && heard[0].v[kShock] < 1330);

  // Out of range for three days, with a hot afternoon and a drop: everything comes in later
  run(31);
  heard.clear();
  tries = 0;
  inRange = false;
  run(24 * 60);
  sht.celsius = 46.2;
  run(3 * 60);
  sht.celsius = 24.0;
  hits = {{nowS() + 600, 90, 6, 2}};
  run(45 * 60);
  const int triesAway = tries;
  printf("Away for 3 days: %d tries to send\n", triesAway);
  CHECK(heard.empty() && triesAway < 320);
  const uint32_t back = millis();
  inRange = true;
  run(7 * 60);
  size_t warm = 0, drops = 0;
  for (size_t i = 1; i < heard.size(); i++) CHECK(heard[i].v[kReadingAge] <= heard[i - 1].v[kReadingAge] + 1);
  for (Sent& s : heard) { warm += s.v[kWarmest] == 462; drops += s.v[kShock] > 850; if (s.v[kWarmest] == 462 || s.v[kShock] > 850) CHECK(s.v[kAlarm] == 1); }
  uint32_t empty = 0;
  for (Sent& s : heard) if (!empty && s.v[kStored] == 0) empty = s.ms;
  printf("Back: first heard after %u minutes, all %zu after %u\n", (heard[0].ms - back) / 60000, heard.size(), (empty - back) / 60000);
  CHECK(heard[0].v[kReadingAge] > 71 * 60 && heard[0].v[kReadingAge] < 73 * 60 && heard.size() > 144 && warm >= 6 && drops == 1);
  CHECK(empty && heard.back().v[kReadingAge] == 0 && heard.back().v[kStored] == 0);

  // Power lost while away: what is stored stays, and it goes on from there
  inRange = false;
  run(10 * 60);
  const uint32_t left = tripLog.next() - tripLog.unsent();
  CHECK(left >= 19);
  beforeRestart();
  shocky.powerUp();
  powerUp();
  CHECK(tripLog.next() - tripLog.unsent() == left);
  run(60);
  heard.clear();
  inRange = true;
  run(60);
  CHECK(heard[0].v[kReadingAge] >= 600 && heard[0].v[kReadingAge] <= 720 && heard.size() >= left + 2);

  // The table over USB
  fakePower.USBREGSTATUS = 1;
  Serial.open = true;
  powerUp();
  Serial.open = false;
  fakePower.USBREGSTATUS = 0;
  size_t lines = 0;
  for (const char c : Serial.text) lines += c == '\n';
  CHECK(lines == tripLog.next() - tripLog.first() + 3);
  CHECK(Serial.text.find(",46.2,46.2,") != std::string::npos);
  sht.celsius = -0.4;
  run(1);
  Serial.text.clear(); Serial.open = true; printStored(); Serial.open = false;
  CHECK(Serial.text.find(",-0.4,-0.4,-0.4,") != std::string::npos);
  printf("%s", Serial.text.substr(Serial.text.size() - 180).c_str());
  sht.celsius = 24;
  run(31);

  // Every fault is told, and heals by itself
  heard.clear();
  shocky.there = false;
  run(40);
  CHECK(heard.back().v[kSensorFault] == 1 && !heard.back().v.count(kShock) && heard.back().v[kTemperature] == 240);
  shocky.there = true;
  shocky.powerUp();
  run(40);
  CHECK(!heard.back().v.count(kSensorFault) && heard.back().v[kShock] == 0);
  shocky.powerUp();  // a chip that lost its settings for a moment is started again
  run(6);
  hits = {{nowS() + 3, 80, 6, 0}};
  run(0.3);
  CHECK(heard.back().v[kShock] > 700);
  sht.damaged = true;
  run(40);
  CHECK(heard.back().v[kSensorFault] == 1 && !heard.back().v.count(kTemperature) && heard.back().v.count(kShock));
  sht.damaged = false;
  run(40);
  CHECK(!heard.back().v.count(kSensorFault));

  // Shaking that never ends must not take all the time
  shocky.motion = [](double t, double g[3]) { g[0] += 20 * sin(6.2832 * 60 * t); };
  uint64_t steps = 0;
  const uint64_t until = fakeUs + 600000000ull;
  uint64_t busy = 0;
  while (fakeUs < until) { const uint64_t a = fakeUs; reportNow(); busy += fakeUs - a; delay(50); steps++; }
  printf("Endless shaking: awake %.0f%% of the time\n", busy / 6e6);
  CHECK(busy < 150000000ull);
  shocky.motion = shake;
  run(40);

  // A nearly empty battery: shocks stop, temperatures go on, nothing is sent, and all comes back
  heard.clear();
  fakeBatteryMv = 3250;
  run(6);
  heard.clear();
  const uint32_t n = tripLog.next();
  run(5 * 60);
  CHECK(heard.empty() && tripLog.next() >= n + 4 && tripLog.next() <= n + 6 && !(shocky.reg[0x2D] & 8));
  fakeBatteryMv = 3350;
  run(10);
  CHECK(!(shocky.reg[0x2D] & 8));
  fakeBatteryMv = 4000;
  run(60);
  CHECK(heard.size() >= 6 && heard.back().v[kShock] == 0 && !heard.back().v.count(kSensorFault));

  // LoRaWAN: joins, asks now and then, and sends again what may have been lost
  settings.link = kLorawan;
  heard.clear();
  run(24 * 60);
  CHECK(lorawan.joined && heard.size() >= 47 && heard.size() <= 52);
  CHECK(tripLog.next() - tripLog.unsent() <= 6);
  networkHears = false;  // out of range, but the logger can't know
  inRange = false;
  run(24 * 60);
  CHECK(tripLog.next() - tripLog.unsent() >= 47);
  networkHears = inRange = true;
  heard.clear();
  run(5 * 60);
  int oldest = 0;
  for (Sent& s : heard) if (s.v[kReadingAge] > oldest) oldest = s.v[kReadingAge];
  printf("LoRaWAN, back after a day: the oldest reading was %d minutes old\n", oldest);
  CHECK(oldest >= 24 * 60 && tripLog.next() - tripLog.unsent() <= 10);
  // The hourly airtime is used up: old readings wait, a fresh alarm does not
  lorawan.waitMs = 1000000;
  run(31);
  sht.celsius = 24;
  hits = {{nowS() + 3, 80, 6, 0}};
  tries = 0;
  run(6);
  CHECK(tries >= 1);
  lorawan.waitMs = 0;
  inRange = networkHears = false;
  run(3 * 24 * 60);
  CHECK(lorawan.cleared >= 1);
  inRange = networkHears = true;
  settings.link = kHomeReceiver;
  run(5 * 60);

  // The flash chip fails: it goes on in the spare memory and says so
  heard.clear();
  flash.stuck = true;
  run(65);
  CHECK(heard.size() >= 2 && heard.back().v[kSensorFault] == 1 && heard.back().v[kTemperature] == 240);
  inRange = false;
  run(5 * 60);
  heard.clear();
  inRange = true;
  run(60);
  CHECK(heard.size() >= 10);
  flash.there = false;
  powerUp();
  heard.clear();
  run(1);
  CHECK(heard.size() == 1 && heard[0].v[kSensorFault] == 1);

  // The other kind of temperature sensor
  sht.four = true;
  powerUp();
  heard.clear();
  sht.celsius = -12.3;
  run(1);
  CHECK(heard.back().v[kTemperature] == -123 && heard.back().v[kAlarm] == 1);
  CHECK(flash.mistakes == 0);
  printf("The sketch: %d checks passed\n", checks);
}
