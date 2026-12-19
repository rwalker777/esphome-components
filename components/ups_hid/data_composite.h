#pragma once

#include "data_battery.h"
#include "data_power.h"
#include "data_device.h"
#include "data_test.h"
#include "data_config.h"
#include <cstdint>
#include <cstring>  // For memcmp

namespace esphome {
namespace ups_hid {

/**
 * Clean UPS Composite Data Structure
 * 
 * Contains all UPS data organized into logical components following
 * Single Responsibility Principle. No legacy compatibility code.
 */
struct UpsCompositeData {
  // Specialized data components
  BatteryData battery;
  PowerData power;
  DeviceInfo device;
  TestStatus test;
  ConfigData config;
  
  // Validation and utility methods
  bool is_valid() const {
    return battery.is_valid() || power.is_valid() || device.is_valid() || 
           test.is_valid() || config.is_valid();
  }
  
  bool has_core_data() const {
    return battery.is_valid() && power.is_valid();
  }
  
  bool has_charging_state() const {
    return power.has_power_state() && !battery.status.empty();
  }
  
  bool is_charging() const {
    // "Charging", possibly followed by a suffix such as " - Replace Battery"
    return power.is_online() && battery.status.rfind("Charging", 0) == 0;
  }
  
  bool has_fault_state() const {
    return battery.fault.has_value() || power.has_input_range();
  }
  
  bool has_fault() const {
    return power.is_input_out_of_range() || battery.fault.value_or(false) ||
           (!power.is_valid() && !battery.is_valid());
  }
  
  // Clean reset without legacy flags
  void reset() {
    battery.reset();
    power.reset();
    device.reset();
    test.reset();
    config.reset();
  }
  
  // Copy constructor and assignment for safe copying
  UpsCompositeData() = default;
  UpsCompositeData(const UpsCompositeData&) = default;
  UpsCompositeData& operator=(const UpsCompositeData&) = default;
  UpsCompositeData(UpsCompositeData&&) = default;
  UpsCompositeData& operator=(UpsCompositeData&&) = default;
};

// Type alias for cleaner naming
using UpsData = UpsCompositeData;

}  // namespace ups_hid
}  // namespace esphome