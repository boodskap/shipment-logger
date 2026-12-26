// Shipment logger. Travels with goods, feels every hard shock, takes the temperature, and stores a
// reading with its age every half hour. Whenever a receiver or a gateway hears it, it sends the stored
// readings, the oldest first, so that the newest one stays on the screen.
//
// Wiring: D6 clock and D7 data of both sensors, D0 the shock sensor's INT1. The radio board ties D0 to
// its button, so the D0 pin between the two boards has to be cut (see the README).
#include "sensor_node.h"

#include "flash_chip.h"
#include "i2c_bus.h"
#include "sht_sensor.h"
#include "shock_sensor.h"
#include "trip_log.h"
#include "trip_watch.h"

constexpr uint8_t PIN_CLOCK = D6, PIN_DATA = D7, PIN_SHOCK = D0;
constexpr uint32_t LOOK_MS = 5 * 60000UL;        // between two looks at the temperature
constexpr uint32_t ENDLESS_REST_MS = 10000;      // after a shaking that did not end
constexpr uint32_t OPEN_PORT_WAIT_MS = 10000;    // to open the serial port for the stored readings
constexpr uint16_t REJOIN_AFTER_QUESTIONS = 96;  // unanswered ones, before joining LoRaWAN again
constexpr const char* CLOCK_FILE = "/clock";

I2cBus bus(PIN_CLOCK, PIN_DATA);
ShtSensor thermometer(bus);
ShockSensor shockSensor(bus, PIN_SHOCK);
FlashChip flashChip;
SpareMemory spareMemory;
trip::Log tripLog;
trip::Watch watch;
trip::Clock tripClock;
trip::Sender sender;

bool flashFault = false, temperatureFault = false, shockFault = false;
bool ready = false;         // the sensors were started
bool resting = false;       // the battery is nearly empty
bool asking = false;        // the message on its way asks the LoRaWAN network for an answer
bool wasJoined = false;     // the logger had joined LoRaWAN before that message
bool sending = false;       // a stored reading is on its way
uint32_t lookedAt = 0, endlessAt = 0;
bool endless = false;
uint16_t batteryNow = 0;

// ---------- Measuring ----------

int16_t tenths(int32_t whole) {
  const int32_t value = whole * 10;
  return static_cast<int16_t>(value > 30000 ? 30000 : value < -30000 ? -30000 : value);
}

trip::Limits limits() {
  trip::Limits l;
  uint32_t periodS = setting(sensorlink::kPeriodS);
  if (batteryNow < BATTERY_SAVE_MV && periodS < BATTERY_SAVE_PERIOD_S) periodS = BATTERY_SAVE_PERIOD_S;
  l.periodMs = periodS * 1000;
  l.high = tenths(setting(sensorlink::kHighC));
  l.low = tenths(setting(sensorlink::kLowC));
  // The sensor ends at 200 g, so a higher limit would never warn
  const int32_t shock = setting(sensorlink::kHighShockG);
  l.shock = tenths(shock > 199 ? 199 : shock);
  return l;
}

void feelShock() {
  if (endless && millis() - endlessAt < ENDLESS_REST_MS) return;
  if (!shockSensor.waiting()) return;
  watch.shock(shockSensor.shaken(), limits());
  endless = shockSensor.endless();
  endlessAt = millis();
  LOG("Shock\n");
}

void look() {
  lookedAt = millis();
  batteryNow = readBatteryMv();
  if (batteryNow < BATTERY_STOP_MV) resting = true;
  else if (batteryNow >= BATTERY_RESUME_MV) resting = false;

  const int16_t temperature = thermometer.read();
  temperatureFault = temperature == trip::kUnknown;
  watch.temperature(temperature, limits());

  if (resting) {
    // The shock sensor takes most of the current, and a flat battery would end the temperatures too
    if (shockSensor.good()) shockSensor.stop();
    shockFault = false;
    return;
  }
  // A shock that waits is read first. Then the sensor learns how it lies now.
  feelShock();
  if (!(shockSensor.good() && shockSensor.rest())) shockSensor.begin();
  shockFault = !shockSensor.good();
  if (!shockFault) watch.feeling();
}

void store() {
  trip::Record r = watch.close(millis());
  r.minute = tripClock.minute(millis());
  r.batteryMv = batteryNow;
  if (digitalRead(PIN_CHARGE_STATUS) == LOW) r.flags |= trip::kWasCharging;
  if (temperatureFault || shockFault || flashFault) r.flags |= trip::kFaulty;
  if (!resting && !shockFault) watch.feeling();
  if (tripLog.add(r) || flashFault) return;
  // The flash chip has stopped keeping what it is told: go on in the spare memory
  flashFault = true;
  r.flags |= trip::kFaulty;
  spareMemory.begin();
  tripLog.begin(spareMemory);
  sender.begin(tripLog);
  tripLog.add(r);
}

// Does what is due. Called 20 times a second while the logger sleeps, so it has to be quick when
// there is nothing to do.
void keepWatch() {
  if (!ready) return;
  feelShock();
  if (millis() - lookedAt >= LOOK_MS) look();
  if (watch.complete(millis(), limits())) {
    if (millis() - lookedAt >= 2000) look();  // a reading ends with a fresh temperature
    store();
  }
}

// ---------- For sensor_node.h ----------

void prepareSensor() {
  // Charge at 100 mA: about 13 hours for the 1200 mAh battery
  pinMode(PIN_CHARGING_CURRENT, OUTPUT);
  digitalWrite(PIN_CHARGING_CURRENT, LOW);
  pinMode(PIN_SHOCK, INPUT_PULLDOWN);
}

bool reportNow() {
  keepWatch();
  if (resting) return false;
  if (settings.link != kLorawan) return sender.due(tripLog, millis(), BACKLOG_GAP_MS);
  if (!sender.due(tripLog, millis(), BACKLOG_GAP_LORAWAN_MS)) return false;
  // Old readings keep to the hourly airtime. Only a fresh alarm may use the few messages that pass it.
  if (!lorawan.isActivated() || lorawan.timeUntilUplink() == 0) return true;
  trip::Record r;
  return sender.left(tripLog) <= 2 && tripLog.read(tripLog.next() - 1, r) && (r.flags & trip::kAlarmed);
}

void measure(sensorlink::Report& report, float) {
  keepWatch();
  if (!sender.waiting(tripLog)) {
    look();
    store();
  }
  trip::Record r;
  sending = tripLog.read(sender.next(tripLog), r);
  if (!sending) return;
  sender.trying(tripLog, millis());

  sensorlink::Items<sensorlink::kMaxValues>& values = report.values;
  if (r.temperature != trip::kUnknown) values.add(sensorlink::kTemperature, r.temperature);
  values.add(sensorlink::kReadingAge, tripClock.minute(millis()) - r.minute);
  values.add(sensorlink::kAlarm, r.flags & trip::kAlarmed ? 1 : 0);
  if (r.shock != trip::kUnknown) values.add(sensorlink::kShock, r.shock);
  if (r.flags & trip::kFaulty) values.add(sensorlink::kSensorFault, 1);
  if (r.warmest != trip::kUnknown) values.add(sensorlink::kWarmest, r.warmest);
  if (r.coldest != trip::kUnknown) values.add(sensorlink::kColdest, r.coldest);
  values.add(sensorlink::kStored, sender.left(tripLog) - 1);

  if (settings.link != kLorawan) return;
  // sensor_node.h asks the network when its own count is a multiple of LINK_CHECK_EVERY, and sets the
  // count to 1 when it hears anything. Right after joining it counts afresh, so that says nothing.
  wasJoined = lorawan.isActivated();
  asking = wasJoined && sender.shouldAsk(millis(), ASK_NETWORK_MS);
  silentUplinks = asking ? LINK_CHECK_EVERY : 2;
}

void reported(bool delivered) {
  if (!sending) return;
  sending = false;
  if (settings.link != kLorawan) return sender.answered(tripLog, delivered);
  if (!delivered) return sender.failed();
  if (!wasJoined) return sender.joined();
  sender.sent(tripLog, millis(), asking, silentUplinks == 1);
  if (sender.silent() >= REJOIN_AFTER_QUESTIONS) {
    sender.forgetSilence();
    lorawan.clearSession();
  }
}

void beforeRestart() {
  const uint32_t minute = tripClock.minute(millis());
  writeFile(CLOCK_FILE, &minute, sizeof(minute));
}

// ---------- Stored readings over USB ----------

void printTenths(int16_t value) {
  if (value == trip::kUnknown) return (void)Serial.print(",");
  Serial.printf(",%s%d.%d", value < 0 ? "-" : "", abs(value) / 10, abs(value) % 10);
}

// Prints every stored reading as a table for a spreadsheet. Any key ends it.
void printStored() {
  Serial.println("\nStored readings, the oldest first. Press Enter to stop.");
  Serial.println("number,minutes_ago,temperature_c,warmest_c,coldest_c,shock_g,battery_mv,alarm,charging,first_after_start,fault,sent");
  const uint32_t now = tripClock.minute(millis());
  trip::Record r;
  for (uint32_t n = tripLog.first(); n < tripLog.next() && Serial && !Serial.available(); n++) {
    stillRunning();
    if (!tripLog.read(n, r)) continue;
    Serial.printf("%lu,%lu", static_cast<unsigned long>(n), static_cast<unsigned long>(now - r.minute));
    for (const int16_t value : {r.temperature, r.warmest, r.coldest, r.shock}) printTenths(value);
    Serial.printf(",%u,%d,%d,%d,%d,%d\n", r.batteryMv, !!(r.flags & trip::kAlarmed), !!(r.flags & trip::kWasCharging), !!(r.flags & trip::kFirst),
                  !!(r.flags & trip::kFaulty), tripLog.sent(n));
  }
  while (Serial.available()) Serial.read();
}

// On a computer, whoever opens the serial port soon after a start gets the stored readings first.
void offerStored() {
  const uint32_t start = millis();
  while ((NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk) && millis() - start < OPEN_PORT_WAIT_MS) {
    if (Serial) return printStored();
    delay(50);
  }
}

// ---------- Start ----------

void setup() {
  beginNode();
  flashFault = !flashChip.begin();
  if (flashFault) spareMemory.begin();
  tripLog.begin(flashFault ? static_cast<trip::Memory&>(spareMemory) : flashChip);
  sender.begin(tripLog);

  // There is no clock that runs without the battery, so the time goes on from where it was last known.
  uint32_t minute = 0;
  readFile(CLOCK_FILE, &minute, sizeof(minute));
  trip::Record last;
  if (tripLog.next() > 0 && tripLog.read(tripLog.next() - 1, last) && last.minute > minute) minute = last.minute;
  tripClock.begin(minute, millis());

  offerStored();
  bus.begin();
  shockSensor.begin();
  lookedAt = millis() - LOOK_MS;  // look at once
  ready = true;
}

void loop() { runNode(); }
