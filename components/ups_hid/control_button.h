#pragma once

#include "esphome/core/defines.h"
#ifdef USE_BUTTON

#include "esphome/core/component.h"
#include "esphome/components/button/button.h"
#include "ups_hid.h"

namespace esphome {
namespace ups_hid {

enum UpsHidBeeperAction {
  UPS_HID_BEEPER_ENABLE,
  UPS_HID_BEEPER_DISABLE,
  UPS_HID_BEEPER_MUTE,
  UPS_HID_BEEPER_TEST
};

enum UpsHidTestAction {
  UPS_HID_TEST_BATTERY_QUICK,
  UPS_HID_TEST_BATTERY_DEEP,
  UPS_HID_TEST_BATTERY_STOP,
  UPS_HID_TEST_UPS_TEST,
  UPS_HID_TEST_UPS_STOP
};

class UpsHidButton : public button::Button, public Component {
 public:
  void set_ups_hid_parent(UpsHidComponent *parent) { parent_ = parent; }
  void set_beeper_action(const std::string &action) { beeper_action_ = action; button_type_ = BUTTON_TYPE_BEEPER; }
  void set_test_action(const std::string &action) { test_action_ = action; button_type_ = BUTTON_TYPE_TEST; }
  void set_power_action(PowerAction action, uint32_t shutdown_delay, uint32_t start_delay) {
    power_action_ = action;
    shutdown_delay_ = shutdown_delay;
    start_delay_ = start_delay;
    button_type_ = BUTTON_TYPE_POWER;
  }
  
  void dump_config() override;

 protected:
  void press_action() override;
  const char *power_action_to_string() const;
  
  enum ButtonType {
    BUTTON_TYPE_BEEPER,
    BUTTON_TYPE_TEST,
    BUTTON_TYPE_POWER
  };
  
  UpsHidComponent *parent_{nullptr};
  std::string beeper_action_{};
  std::string test_action_{};
  PowerAction power_action_{PowerAction::SHUTDOWN_STOP};
  uint32_t shutdown_delay_{0};  // seconds
  uint32_t start_delay_{0};     // seconds
  ButtonType button_type_{BUTTON_TYPE_BEEPER};
};

}  // namespace ups_hid
}  // namespace esphome

#endif  // USE_BUTTON
