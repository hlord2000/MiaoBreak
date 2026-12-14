# MiaoBreak — Outdated / Archived Repository

> [!CAUTION]
> **Do NOT use the firmware files, scripts, or flashing guide in this repository.**
>
> This repository (`hlord2000/MiaoBreak`) is outdated and no longer maintained for active Hatsu ZMK installs:
> - The root-level `hatsu_left.uf2` here **clears Bluetooth bonds on every boot**.
> - The `flashing/` scripts erase the controller.
> - The `v1.0` firmware and guide below have been superseded.
>
> **Use the active MiaoBreak website and repository instead:**
> - **Website (start here):** **[https://www.miaobreak.com](https://www.miaobreak.com)**
> - **Active GitHub & Latest Releases:** **[https://github.com/Arlandw/MiaoBreak](https://github.com/Arlandw/MiaoBreak)**

## Go to the current MiaoBreak project

| What you need | Where to go |
| --- | --- |
| **Main page & overview** | **[www.miaobreak.com](https://www.miaobreak.com)** |
| **First-time ZMK install guide** (stock Hatsu conversion) | **[www.miaobreak.com/docs/install-guide.html](https://www.miaobreak.com/docs/install-guide.html)** |
| **Latest ZMK firmware & Hatsu Companion** | **[www.miaobreak.com/#firmware](https://www.miaobreak.com/#firmware)** · **[Arlandw/MiaoBreak Releases](https://github.com/Arlandw/MiaoBreak/releases)** |
| **Interactive 52-key layout & Dot shortcuts** | **[www.miaobreak.com/#keymap](https://www.miaobreak.com/#keymap)** |
| **Source code & ongoing development** | **[github.com/Arlandw/MiaoBreak](https://github.com/Arlandw/MiaoBreak)** |

---

<details>
<summary><strong>Archived original README (outdated — kept for historical reference only; do not use for installs)</strong></summary>

## Hatsu v1.0

[Direct Enhanced release and recovery guide](firmware/releases/v1.0/README.md) | [Verified firmware pair](firmware/releases/v1.0/)

This release is for the 52-key Hatsu running ZMK with the Angry Miao UF2 bootloader. The left handles USB, Bluetooth hosts and Studio. The right uses the wireless split link. Run `python -B firmware/releases/v1.0/check.py` from the repository root to verify both images before use.

## Development and hardware notes

- [Verified pairing repair and modern development builds](firmware/README.md)
- [Stock key assignments, source evidence and hardware checklist](docs/stock-hatsu.md)
- [Firmware code review](docs/firmware-review.md) and [bootloader and tooling review](docs/tooling-review.md)

## Archived factory conversion

<p align="center">
  <img src="img/miaobreak.jpg" alt="centered image" />
</p>

# DISCLAIMER: ANGRY MIAO OEM FIRMWARE CANNOT BE RECOVERED AT THIS TIME.
## The nRF52840 implements "access port protection" that prevents the existing Hatsu firmware from being dumped. This means that you cannot restore your Hatsu to factory settings after you flash ZMK.
# DISCLAIMER: THE CASE OF THE HATSU MUST BE OPENED. THE RUBBER FEET AND THEIR ADHESIVE MAY BE PERMANENTLY DAMAGED IN THE PROCESS. TO PURCHASE ADDITIONAL FEET PLEASE CONTACT ME OR ANGRY MIAO

# Step 0: Acquire Debugger
To program the Hatsu, you must have a hardware debugger. Using an ST-Link V2 or a clone will be perfectly fine. 

### Note that different ST-Link clones may have different pinouts.
These debuggers are known to work:

Official:

https://www.adafruit.com/product/2548

Aideepen:

https://www.amazon.com/dp/B01J7N3RE6?psc=1&ref=ppx_yo2ov_dt_b_product_details

# Step 1: Tool Setup

It is required to install OpenOCD to control the ST-Link for programming purposes.

### Linux (Ubuntu)
```
$ apt install openocd
```
### MacOS
```
$ brew install openocd
```

### Windows
Install here: https://gnutoolchains.com/arm-eabi/openocd/

Or, using Chocolatey:
```
$ choco install openocd
```

# Step 2: Open Hatsu
Remove all rubber feet from the bottom of the Hatsu. These feet may be permanently damaged by this removal so be prepared with replacement feet.

Next, remove all of the screws holding the bottom plate of the Hatsu to the case. ***Be very careful when removing the bottom plate, as the battery is glued to it. It is possible to damage the battery connector by removing the bottom plate too quickly.***

Next, remove the battery and bottom plate assembly. Keep it close by.

# Step 3: Ready for Programming

Using the DuPont connectors, connect the "GND," "SWDIO," and "SWCLK" pins to the ST-Link. ***Your pinout may look different from the picture below!***

<p align="center">
  <img src="img/st_link.png" alt="centered image" />
</p>

You will then insert 3 male headers into the other end of the DuPont connectors to hold them together.

<p align="center">
  <img src="img/dupont_headers.png" alt="centered image" />
</p>

Match the pinout to the pinout on the board. This is as follows:

<p align="center">
  <img src="img/pinout.png" alt="centered image" />
</p>

Next, insert these pins into the SWD port of the Hatsu. The location differs on the left and right halves.

**Left**

<p align="center">
  <img src="img/left_side_pinout.png" alt="centered image" />
</p>

<p align="center">
  <img src="img/left_side_plugged.png" alt="centered image" />
</p>

**Right**

<p align="center">
  <img src="img/right_side_pinout.png" alt="centered image" />
</p>

<p align="center">
  <img src="img/right_side_plugged.png" alt="centered image" />
</p>

Finally, connect the Hatsu's USB-C to power the board.

# Step 4: Program

## NOTE: The order of operations must be followed very carefully so that your halves will pair with one another.

"Keeping the batteries disconnected keeps them from binding to eachother as you're flashing them. Maybe less important on the very first try, but if you have to try more than once, then I think it's important." -zpriddy

With the pins inserted into the through holes, tilt them slightly so that they make good contact.

If you are on Linux or MacOS, run the script "flashing/flash.sh"

If you are on Windows, run the script "flashing/flash.bat"

This programs the nRF52840 USB bootloader. 

You should see a flash drive appear on your computer titled "AM_HATSU"

Disconnect all batteries from each half.

Begin by flashing the right half. Copy the right.uf2 to the AM_HATSU drive.

## Disconnect all batteries

Flash the left by copying the left.uf2 to the AM_HATSU drive. Do not connect its battery yet.

Connect the right half's battery.

With the left still connected via USB, plug in its battery. Both halves should successfully pair and bond.

</details>
