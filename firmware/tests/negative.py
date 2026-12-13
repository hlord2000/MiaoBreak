"""Reject unsafe candidates or mismatched input without opening a USB device."""
from pathlib import Path
import sys
import struct

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE))
from verify import application, check, images, PROFILES
from preflight import export_data, select
from repair import repair


def reject(action, *args):
    try:
        action(*args)
    except ValueError:
        return
    raise RuntimeError("Invalid image accepted")


root = Path(sys.argv[1])
left = (root / "build-left/zephyr/zmk.uf2").read_bytes()
right = (root / "build-right/zephyr/zmk.uf2").read_bytes()
reject(application, right, "left")
reject(application, left, "right")
reject(application, left[:-1], "left")
reject(application, right[:-512], "right")
for offset, value in [(12, 0xd4000), (12, 0), (20, 1), (28, 0), (32, 1), (36, 0), (508, 0)]:
    bad = bytearray(left)
    struct.pack_into("<I", bad, offset, value)
    reject(application, bad, "left")
reject(repair, left)
reject(repair, right)
apps = {name: application((root / build / "zephyr/zmk.uf2").read_bytes(), role)
        for role, _, build, name in images()}
reject(application, (root / "build-receiver/zephyr/zmk.uf2").read_bytes(), "left")
reject(application, left, "receiver")
reject(export_data, left)
reject(export_data, bytes(3728 * 512))
reject(select, bytes(0xe9000), apps, "direct", "stock")
for name, app in apps.items():
    if name.startswith("dongle-xiao"):
        reject(select, app, apps, "direct", "stock")
        continue
    data = app.ljust(0xe9000, b"\xff")
    side = "left" if "-left-" in name or name == "dongle-left.uf2" else "right"
    for profile in PROFILES:
        for mode in ("direct", "dongle"):
            target = f"direct-left-{profile}.uf2" if (side, mode) == ("left", "direct") else f"{mode}-{side}.uf2"
            check(select(data, apps, mode, profile, target) == (side, name, target, True),
                  "Preflight failed to match installed firmware")
            reject(select, data, apps, mode, profile, "dongle-xiao-stock.uf2")
            reject(select, data, apps, mode, profile,
                   "direct-right.uf2" if side == "left" else "direct-left-stock.uf2")
print("Rejected swapped, truncated, mistargeted and malformed firmware")
