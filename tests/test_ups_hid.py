"""Fast tests for the ups_hid component. They need neither ESPHome nor hardware."""

import ast
import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).parent.parent
COMPONENT = ROOT / "components" / "ups_hid"


def test_protocol_and_state_logic(tmp_path):
    """Compile and run the C++ unit tests against the real component headers."""
    compiler = shutil.which("g++") or shutil.which("clang++")
    if compiler is None:
        pytest.skip("no host C++ compiler")

    binary = tmp_path / "protocol_unit_tests"
    subprocess.run(
        [
            compiler, "-std=c++17", "-Wall", f"-I{COMPONENT}",
            str(ROOT / "tests" / "protocol_unit_tests.cpp"), "-o", str(binary),
        ],
        check=True,
    )
    result = subprocess.run([str(binary)], capture_output=True, text=True)
    assert result.returncode == 0, result.stdout


def _config_types(filename, variable):
    """Keys (dict) or items (list) of a module-level constant, without importing ESPHome."""
    for node in ast.parse((COMPONENT / filename).read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and node.targets[0].id == variable:
            value = node.value
            return [n.value for n in (value.keys if isinstance(value, ast.Dict) else value.elts)]
    raise AssertionError(f"{variable} not found in {filename}")


@pytest.mark.parametrize(
    "filename, variable, namespace",
    [
        ("sensor.py", "SENSOR_TYPES", "sensor_type"),
        ("binary_sensor.py", "BINARY_SENSOR_TYPES", "binary_sensor_type"),
        ("text_sensor.py", "TEXT_SENSOR_TYPES", "text_sensor_type"),
    ],
)
def test_every_configurable_type_is_published(filename, variable, namespace):
    """Each type accepted in YAML must be handled in update_sensors()."""
    constants = (COMPONENT / "constants_ups.h").read_text(encoding="utf-8")
    block = re.search(rf"namespace {namespace} \{{(.*?)\n\}}", constants, re.S).group(1)
    names = {value: name for name, value in re.findall(r'(\w+) = "(\w+)"', block)}

    source = (COMPONENT / "ups_hid.cpp").read_text(encoding="utf-8")
    update = source[source.index("void UpsHidComponent::update_sensors()"):]
    handled = set(re.findall(rf"\b{namespace}::(\w+)", update))

    missing = [t for t in _config_types(filename, variable) if names.get(t) not in handled]
    assert not missing, f"accepted in {filename} but never published: {missing}"


@pytest.mark.parametrize(
    "vendor_id, creator",
    [
        ("0x051D", "create_apc_protocol"),
        ("0x0764", "create_cyberpower_protocol"),
        ("0x075D", "create_goldenmate_protocol"),
        ("0x06DA", "create_goldenmate_protocol"),
    ],
)
def test_vendor_is_registered_with_its_protocol(vendor_id, creator):
    source = (COMPONENT / "protocol_factory.cpp").read_text(encoding="utf-8")
    assert re.search(
        rf"info\.creator = {creator};[^}}]*\}};[^}}]*register_protocol_for_vendor\({vendor_id}, info\);",
        source,
    )
