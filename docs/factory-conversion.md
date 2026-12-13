# Archived Hatsu factory conversion

> [!CAUTION]
> The programmer scripts erase the controller. The original Angry Miao firmware cannot be restored with these tools. Opening the case can damage the feet, adhesive and battery connector.
>
> If ZMK is already installed, use the [v1.0 recovery guide](../firmware/releases/v1.0/README.md). The legacy left image in the repository root clears Bluetooth bonds on every boot.

This page records the original conversion for reference. The file names below belong to that historical procedure.

## Debugger and tools

The original setup used an [ST-Link V2](https://www.adafruit.com/product/2548) or an [Aideepen clone](https://www.amazon.com/dp/B01J7N3RE6). Pin assignments vary between clones. Check the markings on your debugger.

| Platform | OpenOCD installation |
| --- | --- |
| Ubuntu | `apt install openocd` |
| macOS | `brew install openocd` |
| Windows | [OpenOCD installer](https://gnutoolchains.com/arm-eabi/openocd/) or `choco install openocd` |

## Opening the case

The screws sit under the rubber feet. Removing the feet may permanently damage them or their adhesive. The battery is glued to the bottom plate. Lift the plate slowly to avoid pulling on the battery connector, then disconnect the battery and keep the assembly nearby.

## Debug connections

The original setup connected GND, SWDIO and SWCLK to the debugger with DuPont leads. Three male headers held the other ends together.

![ST-Link connections](../img/st_link.png)
![DuPont leads and male headers](../img/dupont_headers.png)
![Hatsu debug port pin assignments](../img/pinout.png)

| Half | Debug port | Connected headers |
| --- | --- | --- |
| Left | ![Left pinout](../img/left_side_pinout.png) | ![Left connection](../img/left_side_plugged.png) |
| Right | ![Right pinout](../img/right_side_pinout.png) | ![Right connection](../img/right_side_plugged.png) |

USB-C supplied power. A slight tilt kept the headers in contact with the through holes.

## Historical programming sequence

The original instructions used [flash.sh](../flashing/flash.sh) on Linux and macOS or [flash.bat](../flashing/flash.bat) on Windows to install the nRF52840 USB bootloader. Each half appeared as `AM_HATSU`.

The original contributor, zpriddy, recommended keeping the batteries disconnected during programming to avoid early pairing, especially on repeated attempts.

1. With both batteries disconnected, the right half received `right.uf2` first.
2. Both batteries stayed disconnected while the left received `left.uf2`.
3. The right battery was connected first.
4. With USB still attached to the left half, the left battery was connected to allow pairing.
