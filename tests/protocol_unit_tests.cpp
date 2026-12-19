// Host-side unit tests for the parts of ups_hid that do not need ESPHome.
// They include the real component headers, not copies of them.
//
// Run through pytest (tests/test_ups_hid.py), or by hand:
//   g++ -std=c++17 -Icomponents/ups_hid tests/protocol_unit_tests.cpp -o t && ./t

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "data_composite.h"
#include "goldenmate_report.h"

using namespace esphome::ups_hid;

static int failures = 0;
#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      printf("%s:%d: %s: CHECK(%s) failed\n", __FILE__, __LINE__, __func__, #cond); \
      failures++; \
    } \
  } while (0)

static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

// Report 0x01 captured from a 075d:0300 unit on mains at 100%, posted in
// https://github.com/networkupstools/nut/issues/3015
static std::vector<uint8_t> mains_report() {
  return {0x01, 0x21, 0x01, 0x02, 0x03, 0x04, 0x03, 0x02, 0x64, 0x64, 0x05,
          0x64, 0x70, 0xe8, 0x01, 0x00, 0x72, 0x01, 0x28, 0x05, 0x31};
}

static void goldenmate_decodes_captured_report() {
  auto d = mains_report();
  GoldenMateReport r;
  CHECK(GoldenMateReport::parse(d.data(), d.size(), r));
  // Expected values are the ones NUT printed for these same bytes
  CHECK(r.remaining_capacity == 100);
  CHECK(r.warning_capacity == 5);
  CHECK(r.runtime_seconds == 125040);  // needs all 32 bits: the low 16 alone give 59504
  CHECK(near(r.config_voltage, 3.7f));
  CHECK(near(r.voltage, 13.2f));
  CHECK(r.ac_present);
  CHECK(!r.charging);
  CHECK(!r.discharging);
  CHECK(!r.below_capacity_limit);
  CHECK(r.good);
  CHECK(r.battery_present);
  CHECK(!r.shutdown_imminent);
  CHECK(!r.is_low_battery());
}

static void goldenmate_decodes_on_battery() {
  auto d = mains_report();
  d[11] = 99;
  d[12] = 0xc0, d[13] = 0x03, d[14] = 0, d[15] = 0;  // 960 s
  d[20] = 0x34;                                      // Discharging, Good, BatteryPresent
  GoldenMateReport r;
  CHECK(GoldenMateReport::parse(d.data(), d.size(), r));
  CHECK(!r.ac_present);
  CHECK(r.discharging);
  CHECK(r.runtime_seconds == 960);
}

static void goldenmate_low_battery_flags() {
  for (uint8_t flag : {0x08, 0x40}) {
    auto d = mains_report();
    d[20] = 0x34 | flag;
    GoldenMateReport r;
    CHECK(GoldenMateReport::parse(d.data(), d.size(), r));
    CHECK(r.is_low_battery());
  }
}

static void goldenmate_accepts_empty_battery() {
  auto d = mains_report();
  d[11] = 0;
  d[12] = d[13] = d[14] = d[15] = 0;
  d[20] = 0x3c;
  GoldenMateReport r;
  CHECK(GoldenMateReport::parse(d.data(), d.size(), r));
  CHECK(r.remaining_capacity == 0);
  CHECK(r.runtime_seconds == 0);
}

static void goldenmate_rejects_bad_reports() {
  GoldenMateReport r;
  auto d = mains_report();
  CHECK(!GoldenMateReport::parse(d.data(), 20, r));  // truncated
  CHECK(!GoldenMateReport::parse(nullptr, 21, r));
  d[0] = 0x02;  // wrong report
  CHECK(!GoldenMateReport::parse(d.data(), d.size(), r));

  std::vector<uint8_t> blank(21, 0x00), garbage(21, 0xff);
  blank[0] = garbage[0] = 0x01;
  CHECK(!GoldenMateReport::parse(blank.data(), blank.size(), r));
  CHECK(!GoldenMateReport::parse(garbage.data(), garbage.size(), r));
}

static void goldenmate_runtime_placeholders() {
  GoldenMateReport r;
  r.ac_present = true;
  r.runtime_seconds = 0;
  CHECK(!r.has_runtime());
  r.runtime_seconds = 599940;  // seen on 06da:ffff units on mains (NUT PR #3502)
  CHECK(!r.has_runtime());
  r.runtime_seconds = 960;
  CHECK(r.has_runtime());
  r.ac_present = false;
  r.runtime_seconds = 0;  // really empty
  CHECK(r.has_runtime());
}

static void goldenmate_detection_matches_nut() {
  CHECK(is_goldenmate(0x075D, 0x0300, "", ""));
  CHECK(!is_goldenmate(0x075D, 0x0201, "", ""));  // MicroDowell
  CHECK(is_goldenmate(0x06DA, 0xFFFF, "-BMS-", ""));
  CHECK(is_goldenmate(0x06DA, 0xFFFF, "", "Smart-Battery"));
  CHECK(!is_goldenmate(0x06DA, 0xFFFF, "PPC", "Offline UPS"));  // another Phoenixtec device
  CHECK(!is_goldenmate(0x06DA, 0xFFFF, "", ""));
  CHECK(!is_goldenmate(0x06DA, 0x0300, "-BMS-", "Smart-Battery"));
  CHECK(!is_goldenmate(0x051D, 0x0300, "-BMS-", "Smart-Battery"));
}

static bool writes(PowerAction action, std::vector<std::vector<int>> expected) {
  const auto sequence = GoldenMateDelayWrite::sequence(action, 300, 30);
  if (sequence.size() != expected.size()) {
    return false;
  }
  for (size_t i = 0; i < expected.size(); i++) {
    const auto bytes = sequence[i].encode();
    if (std::vector<int>(bytes.begin(), bytes.end()) != expected[i]) {
      return false;
    }
  }
  return true;
}

static void goldenmate_power_actions() {
  const std::vector<int> off{0x09, 0x2c, 0x01, 0, 0}, on{0x0a, 30, 0, 0, 0};
  const std::vector<int> cancel_off{0x09, 0xff, 0xff, 0xff, 0xff}, cancel_on{0x0a, 0xff, 0xff, 0xff, 0xff};
  CHECK(writes(PowerAction::LOAD_OFF, {off}));
  CHECK(writes(PowerAction::LOAD_ON, {on}));
  CHECK(writes(PowerAction::SHUTDOWN_RETURN, {on, off}));
  CHECK(writes(PowerAction::SHUTDOWN_STAYOFF, {cancel_on, off}));
  CHECK(writes(PowerAction::SHUTDOWN_STOP, {cancel_off}));
}

static void power_state_reported_by_ups() {
  UpsData data;
  data.power.ac_present = false;
  CHECK(data.power.is_on_battery());
  CHECK(!data.power.is_online());

  // GoldenMate case: on mains, but no input voltage available
  data.power.ac_present = true;
  CHECK(data.power.is_online());
  CHECK(!data.power.is_on_battery());

  // The UPS's own flag wins over a leftover voltage reading
  data.power.input_voltage = 120.0f;
  data.power.ac_present = false;
  CHECK(data.power.is_on_battery());
}

static void power_state_without_flag() {
  UpsData data;
  // Unknown must not look like a power failure
  CHECK(!data.power.has_power_state());
  CHECK(!data.power.is_on_battery());
  CHECK(!data.power.is_online());

  data.power.input_voltage = 120.0f;
  CHECK(data.power.has_power_state());
  CHECK(data.power.is_online());
}

static void charging_state() {
  UpsData data;
  data.power.ac_present = true;
  data.battery.level = 80.0f;
  CHECK(!data.has_charging_state());  // not guessed from the level
  CHECK(!data.is_charging());
  for (const char *status : {"Charging", "Charging - Replace Battery"}) {
    data.battery.status = status;
    CHECK(data.has_charging_state());
    CHECK(data.is_charging());
  }
  for (const char *status : {"Not Charging", "Discharging", "Full"}) {
    data.battery.status = status;
    CHECK(!data.is_charging());
  }
  data.battery.status = "Charging";
  data.power.ac_present = false;
  CHECK(!data.is_charging());
}

static void overload_fault_and_low_battery() {
  UpsData data;
  data.battery.level = 80.0f;
  CHECK(!data.power.is_overloaded());
  CHECK(!data.has_fault());
  CHECK(!data.battery.is_low());

  // Nothing reported, so nothing may be published
  CHECK(!data.power.has_overload_state());
  CHECK(!data.has_fault_state());
  CHECK(!data.battery.has_low_state());

  data.power.overload = true;
  CHECK(data.power.has_overload_state());
  CHECK(data.power.is_overloaded());
  data.power.overload = false;
  CHECK(data.power.has_overload_state());
  CHECK(!data.power.is_overloaded());
  data.power.load_percent = 99.0f;
  CHECK(data.power.is_overloaded());

  data.battery.fault = false;
  CHECK(data.has_fault_state());
  CHECK(!data.has_fault());
  data.battery.fault = true;
  CHECK(data.has_fault());

  data.battery.low_flag = true;
  CHECK(data.battery.is_low());
  data.battery.low_flag = false;
  data.battery.charge_low = 5.0f;
  data.battery.level = 5.0f;
  CHECK(data.battery.is_low());
}

int main() {
  goldenmate_decodes_captured_report();
  goldenmate_decodes_on_battery();
  goldenmate_low_battery_flags();
  goldenmate_accepts_empty_battery();
  goldenmate_rejects_bad_reports();
  goldenmate_runtime_placeholders();
  goldenmate_detection_matches_nut();
  goldenmate_power_actions();
  power_state_reported_by_ups();
  power_state_without_flag();
  charging_state();
  overload_fault_and_low_battery();
  if (failures == 0) {
    printf("All tests passed\n");
  }
  return failures == 0 ? 0 : 1;
}
