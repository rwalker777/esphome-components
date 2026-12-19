#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "data_config.h"

namespace esphome {
namespace ups_hid {

/// Same rule as NUT: 075d:0300 is always a GoldenMate. 06da:ffff belongs to
/// Phoenixtec and is used by many brands, so it also needs the BMS strings.
inline bool is_goldenmate(uint16_t vendor_id, uint16_t product_id, const std::string &manufacturer,
                          const std::string &product) {
  if (vendor_id == 0x075D) {
    return product_id == 0x0300;
  }
  return vendor_id == 0x06DA && product_id == 0xFFFF &&
         (manufacturer.find("BMS") != std::string::npos || product.find("Smart-Battery") != std::string::npos);
}

/**
 * Decoder for GoldenMate "-BMS-" Feature report 0x01 (UPS.PowerSummary).
 *
 * This is the same report, with the same field layout and scaling, that Network
 * UPS Tools uses for these units (drivers/idowell-hid.c).
 * Byte 0 is the report ID; multi-byte fields are little-endian:
 *
 *   8      DesignCapacity (%)
 *   9      FullChargeCapacity (%)
 *   10     WarningCapacityLimit (%)
 *   11     RemainingCapacity (%)
 *   12-15  RunTimeToEmpty (seconds, 32-bit)
 *   16-17  ConfigVoltage (V x 100)
 *   18-19  Voltage (V x 100)
 *   20     PresentStatus flags, see below
 *
 * Kept free of ESPHome and ESP-IDF includes so it can be unit tested on a PC.
 */
struct GoldenMateReport {
  static constexpr uint8_t REPORT_ID = 0x01;
  static constexpr size_t REPORT_SIZE = 21;
  /// Firmware placeholder (9999 minutes) for "no runtime estimate"
  static constexpr uint32_t RUNTIME_PLACEHOLDER = 599940;

  uint8_t warning_capacity{0};
  uint8_t remaining_capacity{0};
  uint32_t runtime_seconds{0};
  float config_voltage{0.0f};
  float voltage{0.0f};

  bool ac_present{false};
  bool charging{false};
  bool discharging{false};
  bool below_capacity_limit{false};
  bool good{false};
  bool battery_present{false};
  bool shutdown_imminent{false};

  /// On mains some firmware reports 0 or a placeholder instead of an estimate.
  bool has_runtime() const {
    return runtime_seconds != RUNTIME_PLACEHOLDER && (runtime_seconds > 0 || !ac_present);
  }

  bool is_low_battery() const { return below_capacity_limit || shutdown_imminent; }

  /// Returns false, leaving `out` untouched, if this is not a plausible report.
  static bool parse(const uint8_t *d, size_t len, GoldenMateReport &out) {
    if (d == nullptr || len < REPORT_SIZE || d[0] != REPORT_ID) {
      return false;
    }
    // The design and full-charge capacities are never zero in a real report, so
    // this rejects a blank buffer while still accepting a battery that is at 0%.
    if (d[8] == 0 || d[8] > 100 || d[9] == 0 || d[9] > 100 || d[11] > 100) {
      return false;
    }

    out.warning_capacity = d[10];
    out.remaining_capacity = d[11];
    out.runtime_seconds = static_cast<uint32_t>(d[12]) | (static_cast<uint32_t>(d[13]) << 8) |
                          (static_cast<uint32_t>(d[14]) << 16) | (static_cast<uint32_t>(d[15]) << 24);
    out.config_voltage = static_cast<float>(d[16] | (d[17] << 8)) / 100.0f;
    out.voltage = static_cast<float>(d[18] | (d[19] << 8)) / 100.0f;

    const uint8_t flags = d[20];
    out.ac_present = flags & 0x01;
    out.charging = flags & 0x02;
    out.discharging = flags & 0x04;
    out.below_capacity_limit = flags & 0x08;
    // The firmware declares the next flag and the last one on the wrong usage
    // page; NUT corrects them to Good and ShutdownImminent.
    out.good = flags & 0x10;
    out.battery_present = flags & 0x20;
    out.shutdown_imminent = flags & 0x40;
    return true;
  }
};

/**
 * One write to DelayBeforeShutdown (Feature report 0x09) or DelayBeforeStartup
 * (0x0A). Writing a value starts that countdown at once; -1 cancels it.
 *
 * Reading these reports back is not useful: idle units always answer 1 and 257.
 */
struct GoldenMateDelayWrite {
  static constexpr uint8_t SHUTDOWN_REPORT_ID = 0x09;
  static constexpr uint8_t STARTUP_REPORT_ID = 0x0A;

  uint8_t report_id;
  int32_t seconds;

  /// Report ID, then a 32-bit little-endian value
  std::array<uint8_t, 5> encode() const {
    const uint32_t v = static_cast<uint32_t>(seconds);
    return {report_id, static_cast<uint8_t>(v), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v >> 16),
            static_cast<uint8_t>(v >> 24)};
  }

  /// The writes that NUT's usbhid-ups driver sends for each command, in order
  static std::vector<GoldenMateDelayWrite> sequence(PowerAction action, int32_t shutdown_delay, int32_t start_delay) {
    switch (action) {
      case PowerAction::LOAD_OFF:
        return {{SHUTDOWN_REPORT_ID, shutdown_delay}};
      case PowerAction::LOAD_ON:
        return {{STARTUP_REPORT_ID, start_delay}};
      case PowerAction::SHUTDOWN_RETURN:
        return {{STARTUP_REPORT_ID, start_delay}, {SHUTDOWN_REPORT_ID, shutdown_delay}};
      case PowerAction::SHUTDOWN_STAYOFF:
        return {{STARTUP_REPORT_ID, -1}, {SHUTDOWN_REPORT_ID, shutdown_delay}};
      case PowerAction::SHUTDOWN_STOP:
        return {{SHUTDOWN_REPORT_ID, -1}};
    }
    return {};
  }
};

}  // namespace ups_hid
}  // namespace esphome
