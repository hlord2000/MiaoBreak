"""Validate and package the Hatsu and XIAO images. Never opens a USB device."""
import argparse
from pathlib import Path
from hashlib import sha256
import re
import struct



def check(ok, message):
    if not ok:
        raise ValueError(message)


NAMES = {"left": "Hatsu Left", "right": "Hatsu Right", "satellite": "Hatsu Sat Left",
         "satellite-right": "Hatsu Sat Right", "receiver": "Hatsu Receiver"}
PROFILES = ("stock", "enhanced", "enthusiast")


def application(raw, side):
    origin, limit = (0x27000, 0xec000) if side == "receiver" else (0x1000, 0xd4000)
    check(len(raw) and len(raw) % 512 == 0, "Truncated UF2")
    image = bytearray()
    for i in range(len(raw) // 512):
        block = raw[i * 512:(i + 1) * 512]
        addr = origin + 256 * i
        check(addr + 256 <= limit, "Settings overlap")
        expected = (0x0a324655, 0x9e5d5157, 0x2000, addr, 256, i, len(raw) // 512, 0xada52840)
        check(struct.unpack_from("<8I", block) == expected and
              block[-4:] == bytes.fromhex("306fb10a"), f"Invalid block {i}")
        image.extend(block[32:288])
    stack, reset = struct.unpack_from("<II", image)
    check(0x20000000 < stack <= 0x20040000 and stack % 8 == 0, "Stack pointer")
    check(reset & 1 and origin < reset < origin + len(image), "Reset vector")
    check(NAMES[side].encode() + b"\0" in image, "Wrong half")
    return image


def check_keys(dts, left, profile):
    layers = re.findall(r"bindings = < ([^;]+) >;", dts.split('compatible = "zmk,keymap";')[1])
    rows = [[s.strip() for s in layer.split("&")[1:]] for layer in layers]
    check([len(row) for row in rows] == [52] * (4 if profile == "enthusiast" else 3), "Incomplete layer")
    # Expected USB keyboard-page usages in switch order, independent of key aliases.
    base = """29 14 1a 08 15 17 1c 18 0c 12 13 31
              2b 04 16 07 09 0a 0b 0d 0e 0f 33 34
              fn 1d 1b 06 19 05 11 10 36 37 38 fn
              39 fnsw 2f 30 e1 2c 28 2a e2 e0 e4 e6 dot 4c e7 dot""".split()
    fn = """3a 3b 3c 3d 3e 3f 40 41 42 43 44 45
            1e 1f 20 21 22 23 24 25 26 27 2d 2e
            fn 35 46 49 4a 4d 4b 4e 76 52 4f fn 39 fnsw 50 51""".split() + base[40:]
    for layer, reference in enumerate([base, fn]):
        for i, key in enumerate(reference):
            actual = rows[layer][i]
            if layer and actual == "trans":
                actual = rows[0][i]
            expected = {"fn": "fn", "fnsw": "fnsw", "dot": "mo 0x2"}.get(key, "kp 0x700" + key)
            if profile == "enthusiast" and layer == 0:
                for start, hand, mods in [(13, "l", [3, 2, 0, 1]), (19, "r", [5, 4, 6, 7])]:
                    if start <= i < start + 4:
                        expected = f"home_{hand} 0x700e{mods[i - start]} 0x700{key}"
            check(actual == expected, f"Layer {layer}, position {i}: {actual} != {expected}")
    control = rows[2]
    check(control[12:15] == [f"host {i:#x} {i:#x}" for i in range(3)], "Host selection")
    check(control[10] == "ind 0x0" and control[9] == "none", "Battery / reset")
    check(control[3] == control[8] == "bootloader", "Maintenance shortcuts")
    if left:
        check(control[7] == "studio_unlock", "Missing Studio unlock")
    check(control[4:7] == (["none"] * 3 if profile == "stock" else ["ind 0x9", "ind 0x7", "ind 0x8"]),
          "Palette / speed controls")
    if profile != "stock":
        check(control[18:22] == [f"ind {i:#x}" for i in range(3, 7)], "Lighting modes")
        check(control[1] == "ind 0x10" and control[31:35] == [f"ind {i:#x}" for i in range(10, 14)]
              and control[38:40] == ["ind 0xe", "ind 0xf"], "Lighting engine controls")
        check(control[25:28] == ["out 0x1", "out 0x2", "caps_word"], "Output / Caps Word")
    if profile == "enthusiast":
        check(control[41:43] == ["mo 0x3", "mo 0x3"], "Pointer activation")
        check(rows[3][13:16] == ["mkp 0x1", "mkp 0x4", "mkp 0x2"], "Mouse buttons")
        check(sum(key.startswith("mmv ") for key in rows[3]) == 4, "Mouse movement")
    check(dts.count("&key_physical_attrs ") == 52, "Studio geometry")
    transform = re.search(r"^\s*map = < ([^;]+) >;", dts, re.M)[1]
    coords = [int(x, 16) for x in transform.split()]
    check(len(set(coords)) == len(coords) == 52, "Matrix duplicates")
    check(sum(c >> 8 >= 8 for c in coords) == 26, "Unbalanced split")
    check(all((c >> 8) < 16 and (c & 255) < 8 and ((c >> 8) >= 8) == ((c & 255) >= 4)
              for c in coords), "Matrix bounds")
    check(coords[0] == 0x804 and coords[11] == 0x502, "Recovery corners")


def verify(folder, side, profile):
    z = folder / "zephyr"
    config = set((z / ".config").read_text().splitlines())
    receiver = side == "receiver"
    central = receiver or side == "left"
    satellite = side.startswith("satellite")
    half = "left" if side in ("left", "satellite") else "right"
    target = "xiao_ble/nrf52840/zmk" if receiver else f"hatsu_{half}/nrf52840"
    check(f'CONFIG_BOARD_TARGET="{target}"' in config, "Unexpected PCB")
    check(f'CONFIG_ZMK_KEYBOARD_NAME="{NAMES[side]}"' in config, "Device name")
    check(("CONFIG_ZMK_POINTING=y" in config) == (profile == "enthusiast"), "Pointer")
    check(("CONFIG_ZMK_HID_INDICATORS=y" in config) == (profile != "stock"), "Host LED feedback")
    if profile != "stock":
        check("CONFIG_ZMK_LOW_PRIORITY_WORK_QUEUE=y" in config, "Status work queue")
        check("CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_QUEUE_SIZE=12" in config, "Status queue")
        symbols = (z / "zmk.map").read_text()
        check("settings_handler_hatsu_light" in symbols, "Missing lighting preferences")
        for event in ("layer_state_changed", "endpoint_changed", "hid_indicators_changed",
                      "studio_core_lock_state_changed", "activity_state_changed"):
            check("zmk_event_sub_hatsu_statuszmk_" + event in symbols, "Missing " + event)
    if central:
        check("CONFIG_ZMK_STUDIO_LOCK_IDLE_TIMEOUT_SEC=120" in config, "Studio timeout")
        check("CONFIG_ZMK_STUDIO_LOCK_ON_DISCONNECT=y" in config, "Studio disconnect")
        check("CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_PROXY=y" in config, "BAS proxy")
        count = 2 if receiver else 1
        check(f"CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS={count}" in config, "Peripheral count")
    check(("CONFIG_ZMK_BATTERY_REPORTING=y" in config) != receiver, "Local sensor")
    for flag in ["LOG", "ZMK_BLE_CLEAR_BONDS_ON_START", "ZMK_SETTINGS_RESET_ON_START",
                 "ZMK_USB_LOGGING", "ZMK_RTT_LOGGING", "ZMK_STUDIO_TRANSPORT_BLE", "ZMK_SLEEP"]:
        check(f"CONFIG_{flag}=y" not in config, flag)
    for flag in ["ZMK_SPLIT_BLE", "SETTINGS_NVS", "RETENTION_BOOT_MODE"]:
        check(f"CONFIG_{flag}=y" in config, flag)
    for flag in ["ZMK_SPLIT_ROLE_CENTRAL", "ZMK_STUDIO", "ZMK_STUDIO_LOCKING",
                 "ZMK_STUDIO_TRANSPORT_UART", "ZMK_USB", "USB_DEVICE_STACK",
                 "USB_DEVICE_DRIVER", "USB_DEVICE_HID"]:
        check((f"CONFIG_{flag}=y" in config) == central, flag)
    check("CONFIG_ZMK_BOOTMODE_BOOTLOADER_MAGIC_VALUE=0x57" in config, "UF2 magic")
    dts = (z / "zephyr.dts").read_text()
    symbols = (z / "zmk.map").read_text()
    for symbol in ("zmk_usb_init", "usb_enable", "usb_dc_attach"):
        check((f".text.{symbol}\n" in symbols) == central, f"USB role mismatch for {symbol}")
    if not receiver:
        for symbol in ("bootmode_set", "hatsu_charging"):
            check(f".text.{symbol}\n" in symbols, f"Missing {symbol}")
    power = "zmk_event_sub_hatsu_powerzmk_position_state_changed"
    relay = "zmk_event_sub_hatsu_relayzmk_position_state_changed"
    check((power in symbols) != receiver, "Sleep listener role")
    check((relay in symbols) == (central and profile == "stock"), "Stock activity relay")
    if receiver:
        check("zmk,kscan-mock" in dts and "cellwise,cw2015" not in dts, "Receiver scanner")
        regions = ["0x27000 0xc5000", "0xec000 0x8000"]
    else:
        for flag in ("POWEROFF", "ZMK_PM_DEVICE_SUSPEND_RESUME", "PM_DEVICE_SYSTEM_MANAGED",
                     "ZMK_LOW_PRIORITY_WORK_QUEUE"):
            check(f"CONFIG_{flag}=y" in config, flag)
        check("CONFIG_ZMK_IDLE_TIMEOUT=30000" in config, "Lights idle timer")
        check("CONFIG_ZMK_KSCAN_MATRIX_POLLING=y" not in config, "Matrix interrupts")
        matrix = dts.split("kscan0: kscan {")[-1].split("};")[0]
        check("wakeup-source;" in matrix and 'diode-direction = "row2col";' in matrix, "Wake pins")
        check("zmk_pm_suspend_devices" in symbols and "sys_poweroff" in symbols, "System OFF")
        check("zmk_event_sub_hatsu_recoveryzmk_position_state_changed" in
              (z / "zmk.map").read_text(), "Missing recovery listener")
        symbols = (z / "zmk.map").read_text()
        sub = "zmk_event_sub_hatsu_key_lightzmk_position_state_changed"
        check(sub in symbols, "Missing local key lighting")
        check(symbols.index(power) < symbols.index(sub), "Sleep listener order")
        for listener in ("keymap", "behavior_hold_tap", "split_peripheral"):
            other = "zmk_event_sub_" + listener + "zmk_position_state_changed"
            check(other not in symbols or symbols.index(sub) < symbols.index(other), "Key lighting order")
        check("CONFIG_SETTINGS_NVS_SECTOR_COUNT=7" in config, "Settings size")
        check("CONFIG_SETTINGS_NVS_SECTOR_SIZE_MULT=1" in config, "Sector multiplier")
        bank = "receiver_settings" if satellite else "direct_settings"
        check(f"zephyr,settings-partition = &{bank};" in dts, "Wrong settings bank")
        check(("row-offset = < 0x8 >;" in dts) == (half == "left"), "Matrix offset")
        regions = ["0x1000 0xd3000", "0xd4000 0x8000", "0xdc000 0x7000",
                   "0xe3000 0x7000", "0xea000 0xa000", "0xf4000 0xc000"]
    for region in regions:
        check(f"reg = < {region} >;" in dts, "Flash map")
    check_keys(dts, central, profile)
    raw = (z / "zmk.uf2").read_bytes()
    image = application(raw, side)
    binary = (z / "zmk.bin").read_bytes()
    check(image == binary.ljust(len(image), b"\0"), "UF2 differs from linked binary")
    return raw, re.search(r"^\s*map = < ([^;]+) >;", dts, re.M)[1]


def images():
    for role, target in [("left", "direct-left"), ("right", "direct-right"),
                         ("satellite", "dongle-left"), ("satellite-right", "dongle-right"),
                         ("receiver", "dongle-xiao")]:
        central = role in ("left", "receiver")
        for profile in PROFILES if central else ("stock",):
            build = "build-" + role + ("" if profile == "stock" else "-" + profile)
            name = target + ("-" + profile if central else "") + ".uf2"
            yield role, profile, build, name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("--package", type=Path)
    args = parser.parse_args()
    artifacts = {}
    transforms = set()
    for role, profile, build, name in images():
        raw, transform = verify(args.workspace / build, role, profile)
        artifacts[name] = raw
        transforms.add(transform)
    check(len(transforms) == 1, "Mismatched split transforms")
    sums = "".join(f"{sha256(data).hexdigest()}  {name}\n" for name, data in artifacts.items())
    if args.package:
        destination = args.package.resolve()
        for parent in (destination, *destination.parents):
            check(not (parent / "CURRENT.UF2").exists(), "Refusing bootloader drive")
        destination.mkdir(parents=True, exist_ok=True)
        for item in destination.iterdir():
            if item.suffix.lower() == ".uf2" or item.name == "SHA256SUMS":
                check(not item.is_symlink() and (item.name in artifacts or item.name == "SHA256SUMS"),
                      "Unexpected firmware or symlink in output directory")
        for name, data in artifacts.items():
            (args.package / name).write_bytes(data)
        (args.package / "SHA256SUMS").write_text(sums)
    print(sums, end="")


if __name__ == "__main__":
    main()
