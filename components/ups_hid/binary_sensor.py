import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import (
    CONF_DEVICE_CLASS,
    CONF_TYPE,
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_BATTERY_CHARGING,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_PROBLEM,
)

from . import ups_hid_ns, UpsHidComponent, CONF_UPS_HID_ID

DEPENDENCIES = ["ups_hid"]

UpsHidBinarySensor = ups_hid_ns.class_(
    "UpsHidBinarySensor", binary_sensor.BinarySensor, cg.Component
)

# Default device class per type. "battery" means "low" when on, so it only fits low_battery.
BINARY_SENSOR_TYPES = {
    "online": DEVICE_CLASS_POWER,
    "on_battery": DEVICE_CLASS_PROBLEM,
    "low_battery": DEVICE_CLASS_BATTERY,
    "fault": DEVICE_CLASS_PROBLEM,
    "overload": DEVICE_CLASS_PROBLEM,
    "charging": DEVICE_CLASS_BATTERY_CHARGING,
}


CONFIG_SCHEMA = binary_sensor.binary_sensor_schema(UpsHidBinarySensor).extend(
    {
        cv.GenerateID(CONF_UPS_HID_ID): cv.use_id(UpsHidComponent),
        cv.Required(CONF_TYPE): cv.one_of(*BINARY_SENSOR_TYPES, lower=True),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_UPS_HID_ID])
    sensor_type = config[CONF_TYPE]
    config.setdefault(CONF_DEVICE_CLASS, BINARY_SENSOR_TYPES[sensor_type])

    var = await binary_sensor.new_binary_sensor(config)
    await cg.register_component(var, config)

    cg.add(var.set_sensor_type(sensor_type))
    cg.add(parent.register_binary_sensor(var, sensor_type))
