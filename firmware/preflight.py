"""Read-only comparison of a Hatsu CURRENT.UF2 export and a candidate set.

Only recognized application hashes establish the side. Never print or copy the
settings payload. A matching checksum is an integrity check, not authentication.
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import struct

from verify import application, check, images, PROFILES

# Hash just the application regions of the working legacy pair, never NVS.
WORKING = {
    "left": (248320, "729184dd1a7ca7f74c9fbc8c68c03345ba972841894f9b2685631d34da50c5f1"),
    "right": (162560, "0a18c676fa5c78434b8253e293cab1df0a02ecd172c7f66bfe46aa66aac85180"),
}


# Previous Direct releases. Match code only, never settings.
PRIOR_DIRECT = {
    ("left", "prior-v1.0-enhanced"): (273152, "353122358bbf02585c5cfa51c553d15f1d55b076f8726b5911fa0f8e406d8e66"),
    ("right", "prior-v1.0-right"): (191232, "2d4abd989246eaccf9a19b79ad051a655271a430edd329eb5aae5f0490fe16e9"),
    ("right", "prior-power-right"): (201984, "fedf5bf680b8586b1555a8fa5d976c6c5f9f9a9e9c6854eefae4f1dbfe87492b"),
    ("left", "prior-engine-enhanced"): (271872, "8ea312cba9a305918acbcbf8e74af8db7fdf4b8d5b3ea449568ea075c34d1ee9"),
    ("right", "prior-engine-right"): (199680, "c0803b98d8107719425d3e17b9dc370ce5c41072c125a2460ad41f8633f14e74"),
    ("left", "prior-wave-enhanced"): (269568, "bfc1e6203ee7f2f84bd92654cb8f00d2954ac03939acc0b25115f3a69bce96fa"),
    ("right", "prior-wave-right"): (198400, "394fc547d4b4e0ef4512ab81779bf7cb5d6572beee0cd0939d3bf07deec993fa"),
    ("left", "prior-direct-stock"): (267776, "93433fbf00533f341b5a9938575818bababc3ed546c820d8f840c41060efa29c"),
    ("right", "prior-direct-stock"): (198144, "0ce5f4c911b130a7b16bc9c23da4641e69e81517b85d98a3514d8a65b3c77b98"),
    ("left", "prior-usb-bright-stock"): (268032, "5b4cc4ed2512b7750d4526526aa4a0b7fb331180bac7fa04f8c41552fe15c87b"),
    ("left", "prior-usb-bright-enhanced"): (269312, "4fd924fedbc61764ccdbc729ad11084ccb6adcde7e9be6ac15b501a9b0661799"),
    ("right", "prior-usb-bright-right"): (198400, "bbd80d6c3cb19403d33cda9b2d0e9db133e638cce93f3164dd561b374adb46ef"),
}


def export_data(raw):
    check(len(raw) == 3728 * 512, "Expected an AM_HATSU bootloader export")
    data = bytearray()
    for number in range(3728):
        b = raw[number * 512:(number + 1) * 512]
        header = (0x0a324655, 0x9e5d5157, 0x2000, 0x1000 + number * 256,
                  256, number, 3728, 0x23a400b7)
        check(struct.unpack_from("<8I", b) == header and b[-4:] == bytes.fromhex("306fb10a"),
              "Incorrect bootloader family, block address or framing")
        data.extend(b[32:288])
    return data


def package(path):
    expected = {name: role for role, _, _, name in images()}
    checksums = {}
    for line in (path / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        check(name in expected and name not in checksums, "Unexpected or duplicate candidate")
        checksums[name] = digest
    check(checksums.keys() == expected.keys(), "Incomplete set")
    result = {}
    for name, role in expected.items():
        raw = (path / name).read_bytes()
        check(sha256(raw).hexdigest() == checksums[name], f"Damaged candidate: {name}")
        result[name] = application(raw, role)
    return result


def identify(data, candidates):
    matches = []
    for side, (length, digest) in WORKING.items():
        if sha256(data[:length]).hexdigest() == digest:
            matches.append((side, "working"))
    for name, app in candidates.items():
        if name.startswith("dongle-xiao-"):
            continue
        if data.startswith(app):
            matches.append((name.split("-")[1].split(".")[0], name))
    if not matches:
        for identity, (length, digest) in PRIOR_DIRECT.items():
            if sha256(data[:length]).hexdigest() == digest:
                matches.append(identity)
    check(len(matches) == 1, "Unknown or ambiguous installed image. Stop and inspect the backup.")
    return matches[0]


def select(data, candidates, mode, profile, target=None):
    side, installed = identify(data, candidates)
    filename = f"{mode}-{side}" + (f"-{profile}" if mode == "direct" and side == "left" else "") + ".uf2"
    check(filename in candidates, "Unsupported transition")
    if target is not None:
        check(filename == target, f"Incorrect target. Expected {filename}")
    start = (0xdc000 if mode == "direct" else 0xe3000) - 0x1000
    blank = data[start:start + 0x7000] == b"\xff" * 0x7000
    check(blank or installed != "working", "Nonblank destination on legacy device. Review before reuse.")
    check(not installed.startswith("prior-") or mode == "direct" or blank,
          "Review occupied dongle settings before switching from prior Direct Stock.")
    return side, installed, filename, blank


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("current", type=Path, help="One bootloader CURRENT.UF2 or its private backup")
    parser.add_argument("bundle", type=Path, help="Directory containing all candidates and SHA256SUMS")
    parser.add_argument("--mode", choices=("direct", "dongle"), default="direct")
    parser.add_argument("--profile", choices=PROFILES, default="stock")
    parser.add_argument("--target", help="Optionally require this exact candidate filename")
    args = parser.parse_args()
    data = export_data(args.current.read_bytes())
    side, installed, filename, blank = select(data, package(args.bundle), args.mode, args.profile, args.target)
    print(f"Hatsu {side} / {installed} / settings bank {'blank' if blank else 'in use'}")
    print(f"Matching file: {filename}")
    if args.mode == "dongle":
        print(f"Separate XIAO receiver: dongle-xiao-{args.profile}.uf2")
    print("Read-only check complete. No firmware or settings written.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
