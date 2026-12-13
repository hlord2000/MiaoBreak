"""Generate a single-page fix for the two identified 2023 Hatsu left images.

Input is a bootloader CURRENT.UF2. Output is a local file, never a device.
No settings, identifiers, or pairing data are copied into the output.
"""
import hashlib
import struct
import sys
from pathlib import Path

APP_HASHES = {
    "bb86a6ffc98c55850852d304b3814f67b4ea1d9de385447f61a9436eb551587b",
    "1c5099493cd22c301e99a9a78fb22cd4e9ef9c4b415a593c0af3fa93924039b8",
}
PAGE, CALL = 0x5000, 0x5E12
MAGIC = (0x0A324655, 0x9E5D5157, 0x2000)
END = bytes.fromhex("306fb10a")


def repair(raw):
    if len(raw) != 3728 * 512:
        raise ValueError("Expected a full Hatsu bootloader export")
    app = bytearray()
    for number in range(970):
        block = raw[number * 512:(number + 1) * 512]
        header = (*MAGIC, 0x1000 + number * 256, 256, number, 3728, 0x23A400B7)
        if struct.unpack_from("<8I", block) != header or block[-4:] != END:
            raise ValueError("Unexpected UF2 structure")
        app.extend(block[32:288])
    if hashlib.sha256(app).hexdigest() not in APP_HASHES:
        raise ValueError("Unrecognized left firmware or already repaired")
    page = app[PAGE - 4096:PAGE]
    offset = CALL - PAGE
    # Thumb BL to zmk_ble_unpair_all at 0x5d14, between settings_load_subtree
    # and bt_conn_cb_register. Both surrounding functions match the rebuilt ELF.
    if page[offset:offset + 4] != bytes.fromhex("fff77fff"):
        raise ValueError("Unexpected startup instruction")
    page[offset:offset + 4] = bytes.fromhex("00bf00bf")  # two Thumb NOPs
    return b"".join(
        struct.pack("<8I", *MAGIC, PAGE + i * 256, 256, i, 16, 0x23A400B7)
        + page[i * 256:(i + 1) * 256] + bytes(220) + END
        for i in range(16)
    )


if __name__ == "__main__":
    result = repair(Path(sys.argv[1]).read_bytes())
    with Path(sys.argv[2]).open("xb") as output:
        output.write(result)
