#include "protocol_goldenmate.h"
#include "constants_ups.h"
#include "protocol_factory.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace ups_hid {

static const char *const GM_TAG = "ups_hid.goldenmate";

// Explicit global creator function to satisfy the factory's extern requirement
std::unique_ptr<UpsProtocolBase> create_goldenmate_protocol(UpsHidComponent *parent) {
  return std::make_unique<GoldenMateProtocol>(parent);
}

bool GoldenMateProtocol::detect() {
  const uint16_t vendor_id = parent_->get_vendor_id();
  const uint16_t product_id = parent_->get_product_id();

  // Like NUT, go by the USB ID and strings only. A failed report read here must
  // not push a real GoldenMate onto the generic protocol.
  std::string manufacturer, product;
  if (vendor_id != 0x075D) {
    for (int attempt = 0; attempt < STRING_ATTEMPTS; attempt++) {
      const bool got_manufacturer = parent_->get_string_descriptor(STRING_MANUFACTURER, manufacturer) == ESP_OK;
      const bool got_product = parent_->get_string_descriptor(STRING_PRODUCT, product) == ESP_OK;
      if (got_manufacturer && got_product) {
        break;
      }
    }
  }

  if (is_goldenmate(vendor_id, product_id, manufacturer, product)) {
    ESP_LOGI(GM_TAG, "GoldenMate UPS detected (%04x:%04x)", vendor_id, product_id);
    return true;
  }

  ESP_LOGW(GM_TAG, "%04x:%04x \"%s\" \"%s\" is not a known GoldenMate; set 'protocol: goldenmate' to force it",
           vendor_id, product_id, manufacturer.c_str(), product.c_str());
  return false;
}

bool GoldenMateProtocol::initialize() {
  parent_->get_string_descriptor(STRING_MANUFACTURER, manufacturer_);
  parent_->get_string_descriptor(STRING_PRODUCT, model_);
  parent_->get_string_descriptor(STRING_SERIAL, serial_number_);
  parent_->get_string_descriptor(STRING_CHEMISTRY, battery_type_);

  ESP_LOGI(GM_TAG, "GoldenMate UPS initialized (S/N: %s)", serial_number_.c_str());
  return true;
}

bool GoldenMateProtocol::read_data(UpsData &data) {
  uint8_t buffer[limits::MAX_HID_REPORT_SIZE];
  size_t buffer_len = sizeof(buffer);

  if (parent_->hid_get_report(HID_REPORT_TYPE_FEATURE, GoldenMateReport::REPORT_ID, buffer, &buffer_len,
                              parent_->get_protocol_timeout()) != ESP_OK) {
    return false;
  }

  GoldenMateReport report;
  if (!GoldenMateReport::parse(buffer, buffer_len, report)) {
    ESP_LOGW(GM_TAG, "Ignoring implausible status report (%zu bytes)", buffer_len);
    return false;
  }

  // As reported over USB, normally "-BMS-" and "Smart-Battery"
  data.device.manufacturer = manufacturer_;
  data.device.model = model_;
  data.device.serial_number = serial_number_;
  data.device.usb_vendor_id = parent_->get_vendor_id();
  data.device.usb_product_id = parent_->get_product_id();
  data.device.capabilities.supports_hid_get_report = true;
  data.device.capabilities.supports_runtime_estimation = true;

  data.battery.level = report.remaining_capacity;
  data.battery.charge_low = report.warning_capacity;
  data.battery.low_flag = report.is_low_battery();
  data.battery.voltage = report.voltage;
  if (report.config_voltage > 0.0f) {
    data.battery.voltage_nominal = report.config_voltage;
  }
  data.battery.type = battery_type_;
  if (report.has_runtime()) {
    data.battery.runtime_minutes = report.runtime_seconds / 60.0f;
  }

  // Same status words that NUT builds from these flags
  data.power.ac_present = report.ac_present;
  data.power.status = report.ac_present ? "OL" : "OB";
  if (report.discharging) {
    data.power.status += " DISCHRG";
  }
  if (report.charging) {
    data.power.status += " CHRG";
  }
  if (report.is_low_battery()) {
    data.power.status += " LB";
  }
  if (!report.good) {
    data.power.status += " OFF";
  }

  if (!report.battery_present) {
    data.battery.status = battery_status::NOT_PRESENT;
  } else if (report.charging) {
    data.battery.status = battery_status::CHARGING;
  } else if (report.discharging || !report.ac_present) {
    data.battery.status = battery_status::DISCHARGING;
  } else if (report.remaining_capacity >= 100) {
    data.battery.status = battery_status::FULL;
  } else {
    data.battery.status = battery_status::NOT_CHARGING;
  }

  ESP_LOGD(GM_TAG, "Battery=%u%% Runtime=%.0f min Voltage=%.2fV Status=%s", report.remaining_capacity,
           report.runtime_seconds / 60.0f, report.voltage, data.power.status.c_str());
  return true;
}

bool GoldenMateProtocol::power_action(PowerAction action, uint32_t shutdown_delay, uint32_t start_delay) {
  bool first = true;
  for (const auto &write : GoldenMateDelayWrite::sequence(action, shutdown_delay, start_delay)) {
    if (!first) {
      delay(COMMAND_GAP_MS);
    }
    first = false;

    const auto report = write.encode();
    ESP_LOGW(GM_TAG, "Writing %s = %d s", write.report_id == GoldenMateDelayWrite::SHUTDOWN_REPORT_ID ?
             "DelayBeforeShutdown" : "DelayBeforeStartup", static_cast<int>(write.seconds));
    if (parent_->hid_set_report(HID_REPORT_TYPE_FEATURE, write.report_id, report.data(), report.size(),
                                parent_->get_protocol_timeout()) != ESP_OK) {
      return false;
    }
  }
  return true;
}

bool GoldenMateProtocol::set_shutdown_delay(int seconds) {
  ESP_LOGW(GM_TAG, "Not writing the shutdown delay: it would switch the output off. Use a power_action button.");
  return false;
}

bool GoldenMateProtocol::set_start_delay(int seconds) {
  ESP_LOGW(GM_TAG, "Not writing the start delay: it is a command on this UPS. Use a power_action button.");
  return false;
}

}  // namespace ups_hid
}  // namespace esphome
