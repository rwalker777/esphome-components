import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button
from esphome.const import CONF_ID
from . import ups_hid_ns, CONF_UPS_HID_ID, UpsHidComponent

DEPENDENCIES = ["ups_hid"]

UpsHidButton = ups_hid_ns.class_("UpsHidButton", button.Button, cg.Component)

CONF_BEEPER_ACTION = "beeper_action"
CONF_TEST_ACTION = "test_action"
CONF_POWER_ACTION = "power_action"
CONF_SHUTDOWN_DELAY = "shutdown_delay"
CONF_START_DELAY = "start_delay"

BEEPER_ACTIONS = {
    "enable": "enable",
    "disable": "disable", 
    "mute": "mute",
    "test": "test"
}

TEST_ACTIONS = {
    "battery_quick": "battery_quick",
    "battery_deep": "battery_deep",
    "battery_stop": "battery_stop",
    "ups_test": "ups_test",
    "ups_stop": "ups_stop"
}

PowerAction = ups_hid_ns.enum("PowerAction", is_class=True)
POWER_ACTIONS = {
    "load_off": PowerAction.LOAD_OFF,
    "load_on": PowerAction.LOAD_ON,
    "shutdown_return": PowerAction.SHUTDOWN_RETURN,
    "shutdown_stayoff": PowerAction.SHUTDOWN_STAYOFF,
    "shutdown_stop": PowerAction.SHUTDOWN_STOP,
}


def validate_button_config(config):
    if CONF_POWER_ACTION not in config:
        for option in (CONF_SHUTDOWN_DELAY, CONF_START_DELAY):
            if option in config:
                raise cv.Invalid(f"'{option}' can only be used with 'power_action'")
    return config


MAX_DELAY = cv.Range(max=cv.TimePeriod(hours=2))

CONFIG_SCHEMA = cv.All(
    button.button_schema(UpsHidButton).extend({
        cv.GenerateID(CONF_UPS_HID_ID): cv.use_id(UpsHidComponent),
        cv.Optional(CONF_BEEPER_ACTION): cv.enum(BEEPER_ACTIONS, lower=True),
        cv.Optional(CONF_TEST_ACTION): cv.enum(TEST_ACTIONS, lower=True),
        cv.Optional(CONF_POWER_ACTION): cv.enum(POWER_ACTIONS, lower=True),
        cv.Optional(CONF_SHUTDOWN_DELAY): cv.All(cv.positive_time_period_seconds, MAX_DELAY),
        cv.Optional(CONF_START_DELAY): cv.All(cv.positive_time_period_seconds, MAX_DELAY),
    }).extend(cv.COMPONENT_SCHEMA),
    cv.has_exactly_one_key(CONF_BEEPER_ACTION, CONF_TEST_ACTION, CONF_POWER_ACTION),
    validate_button_config,
)


async def to_code(config):
    var = await button.new_button(config)
    await cg.register_component(var, config)

    parent = await cg.get_variable(config[CONF_UPS_HID_ID])
    cg.add(var.set_ups_hid_parent(parent))
    
    # Set action based on which type was configured
    if CONF_BEEPER_ACTION in config:
        cg.add(var.set_beeper_action(config[CONF_BEEPER_ACTION]))
    elif CONF_TEST_ACTION in config:
        cg.add(var.set_test_action(config[CONF_TEST_ACTION]))
    else:
        # The default delays are the ones NUT uses
        cg.add(
            var.set_power_action(
                config[CONF_POWER_ACTION],
                config.get(CONF_SHUTDOWN_DELAY, cv.TimePeriod(seconds=20)).total_seconds,
                config.get(CONF_START_DELAY, cv.TimePeriod(seconds=30)).total_seconds,
            )
        )
