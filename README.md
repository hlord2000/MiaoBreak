# MiaoBreak · AM Hatsu

ZMK firmware, keymaps and hardware notes for the 52-key Angry Miao Hatsu.

![Hatsu split keyboard with graphite shells and mint light bars](site/hatsu.svg)

**[Download Direct Enhanced v1.0](site/hatsu-v1.0.zip)** · [Recovery guide](firmware/releases/v1.0/README.md) · [Release files and hashes](firmware/releases/v1.0/)

This release is for keyboards already running ZMK with the Angry Miao UF2 bootloader. The left half handles USB, Bluetooth and ZMK Studio. The right half connects wirelessly to the left.

> [!WARNING]
> The old `hatsu_left.uf2` at the repository root clears Bluetooth bonds on every boot. The scripts in `flashing/` erase the controller. Keep both away from a working ZMK installation.

## Using the keyboard

Open [index.html](index.html) in a browser from a local checkout to switch between the Base, Function and Dot layouts, search shortcuts and inspect the receiver designs. The site needs no build step or server.

| Control | Action |
| --- | --- |
| Hold Fn / tap FnSW | Temporarily switch layers / latch the other layer |
| Hold either outer bottom thumb key (Dot) and tap P | Show both battery levels |
| Dot + Z / X | Select USB / Bluetooth |
| Dot + Tab / A / S | Select Bluetooth slot 1 / 2 / 3. Holding for three seconds clears that bond. |
| Shift on each sleeping half | Wake both sides and wait for reconnection |

[All release shortcuts and recovery steps](firmware/releases/v1.0/README.md#quick-reference)

## Checking a release

Run `python -B check.py` inside the extracted download, or run this from the repository root.

```sh
python -B firmware/releases/v1.0/check.py
```

The checker verifies both applications without writing to a device. Follow the [backup and restore sequence](firmware/releases/v1.0/README.md#restore-this-pair) before copying files. Both halves use the same drive name.

## Development and hardware

- [Firmware builds and pairing repair](firmware/README.md)
- [Factory key assignments and hardware checklist](docs/stock-hatsu.md)
- [Controller](docs/nRF52840_Microcontroller/doc.md), [lighting](docs/BFWH_AW20216S_LED_Driver/doc.md), [fuel gauge](docs/CW2015_Fuel_Gauge/doc.md), [battery charger](docs/SGM41511_Battery_Charger/doc.md) and [Qi charger](docs/CP2031_Qi_Charger/doc.md)
- [Firmware review](docs/firmware-review.md) and [bootloader and tooling review](docs/tooling-review.md)

The [archived factory conversion](docs/factory-conversion.md) documents an irreversible procedure for the original factory controller.
