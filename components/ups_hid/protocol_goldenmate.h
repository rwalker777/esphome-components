#pragma once

#include "ups_hid.h"
#include "goldenmate_report.h"

namespace esphome {
namespace ups_hid {

/**
 * GoldenMate UPS Protocol (USB IDs 075d:0300 and 06da:ffff)
 *
 * Follows the iDowell/GoldenMate support in Network UPS Tools
 * (drivers/idowell-hid.c): the device is recognised by its USB ID or strings,
 * and all live data comes from Feature report 0x01. See goldenmate_report.h for
 * the report layout.
 *
 * The HID descriptor has no load, input voltage or output voltage, so those
 * sensors stay empty on these units.
 */
class GoldenMateProtocol : public UpsProtocolBase {
 public:
  explicit GoldenMateProtocol(UpsHidComponent *parent) : UpsProtocolBase(parent) {}

  bool detect() override;
  bool initialize() override;
  bool read_data(UpsData &data) override;
  DeviceInfo::DetectedProtocol get_protocol_type() const override { return DeviceInfo::PROTOCOL_GENERIC_HID; }
  std::string get_protocol_name() const override { return "GoldenMate"; }
  bool power_action(PowerAction action, uint32_t shutdown_delay, uint32_t start_delay) override;
  // On these units the delays are commands, not settings: writing one starts the countdown
  bool set_shutdown_delay(int seconds) override;
  bool set_start_delay(int seconds) override;

 private:
  // USB string descriptor indexes, as declared in report 0x01
  static constexpr uint8_t STRING_MANUFACTURER = 1;
  static constexpr uint8_t STRING_PRODUCT = 2;
  static constexpr uint8_t STRING_SERIAL = 3;
  static constexpr uint8_t STRING_CHEMISTRY = 4;
  static constexpr int STRING_ATTEMPTS = 3;

  // NUT waits this long between two writes; some units drop commands that arrive too fast
  static constexpr uint32_t COMMAND_GAP_MS = 125;

  // Read once at initialization; they do not change while connected
  std::string manufacturer_;
  std::string model_;
  std::string serial_number_;
  std::string battery_type_;
};

}  // namespace ups_hid
}  // namespace esphome
