"""Check the source fragments without resolving Kconfig or fetching dependencies."""
from pathlib import Path
import re


def require(path, *names):
    lines = Path(path).read_text().splitlines()
    for name in names:
        key = "CONFIG_" + name
        values = [line for line in lines if line.startswith(key + "=")]
        if values != [key + "=y"]:
            raise SystemExit(f"{path}: expected {key}=y once, found {values}")


manifest = Path("config/west.yml").read_text()
for project in ("zmk", "ErgoAstra-Modules"):
    block = re.search(rf"(?m)^    - name: {project}\n(?:      .*\n)*", manifest)
    if not block or not re.search(r"(?m)^      revision: [a-f0-9]{40}$", block[0]):
        raise SystemExit(f"Missing commit pin for {project}")
if 'scripts/build.py" ea3 "$@"' not in Path("scripts/build.sh").read_text():
    raise SystemExit("Wrong build target: expected ea3")

prefix = "boards/shields/ergoastra_ea3/ergoastra_ea3"
require(prefix + "_left.conf", "LAB_RF24_PRESET_LEFT", "ZMK_TRIMODE_HOST_HALF")
require(prefix + "_right.conf", "LAB_RF24_PRESET_RIGHT")
require(prefix + "_dongle.conf", "LAB_RF24_PRESET_DONGLE", "ZMK_SPLIT_ROLE_CENTRAL")
require("config/lab-half-common.conf", "LAB_RF24", "LAB_RF24_KEYMAP_SYNC",
        "ZMK_TRIMODE_STANDALONE_HALF")
require(prefix + "_dongle_screen.conf", "LAB_SCREEN_PRESET_STANDARD",
        "LAB_RF24_PRESET_DONGLE", "LAB_RF24_KEYMAP_SYNC", "ZMK_SPLIT_ROLE_CENTRAL")
print("ea3: build target, pins and role fragments passed")
