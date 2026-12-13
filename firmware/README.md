# Hatsu firmware

## Battery and wake

The [v1.0 baseline](releases/v1.0/README.md) records the Direct Enhanced pair tested on this keyboard. The XIAO receiver stays awake and is outside that baseline.

* Lights still idle after about 30 seconds. On battery, each half scales the white key LEDs together above a combined PWM value of 432. USB brightness, status bars and the temporary LED test are unchanged.
* After about 15 minutes without typing, a battery-powered half may enter System OFF. The two timers can differ by several seconds. USB power blocks sleep on that half only. Unplugging after a long idle can allow sleep at the next check. The controller checks for held keys, LED shutdown and armed matrix interrupts before and after suspending devices. Blocked attempts retry after 30 seconds.
* Tap a Shift key on **each** sleeping half and allow Bluetooth to reconnect before typing. A sleeping radio cannot hear the other half. Wake taps may be lost or reach the host. No settings reset is required.
* To test, check A and J over USB, then on Bluetooth with both cables removed. Keep typing on one side for 16 minutes and check the other side immediately. Then leave both untouched for 16 minutes. Wake each side, type A and J again and check the saved lighting effect. Repeat with the opposite wake order. Confirm sleep current separately. A dark bar alone cannot confirm deep sleep.

## Historical repair

The original left application's Bluetooth initializer loaded settings and then unconditionally called `zmk_ble_unpair_all()`. The right still had the old bond. Resetting only the right Bluetooth records let it pair again. That reset is **not** part of routine upgrades.

On the repaired board, only the left startup call changed. The two routines at 0x5d14 and 0x5db4 matched the legacy ELF, including the Thumb call at 0x5e12. Two NOPs replace the four-byte call. The bootloader received one 4 KiB application page at 0x5000, preserving everything else on that page. Its startup log showed the existing peripheral address, encrypted reconnection and subscription to key events in under two seconds without another pairing. The owner verified right-side J before and after a second left restart. Battery-only use and simultaneous cold starts remain unverified.

[repair.py](repair.py) is an offline generator for those specific old application hashes. It checks the bootloader export format and refuses unknown images. Its output is **only a page**, never a replacement for a full application. Do not reapply it. The [source patch](legacy/preserve-pairings.patch) is the corresponding change against ZMK `54d11392081c857930ffbf47518ddb5452b43053`. Apply in a separate clean checkout of the legacy submodule with LF line endings. The repaired source was compiled with the fork's Zephyr `59ac6226203a17e76003cb086e569ac8fac0fcfc` and SDK 0.15.2. The rebuilt initializer goes directly from loading settings to registering callbacks. Compiler output elsewhere differs from the original, so the installed repair used the known page from the device.

The historical repair retained the old layout and **debug logging capable of exposing typed keys over USB serial**. Only connect it to a trusted host. Keep raw CURRENT.UF2 files private. They contain pairing information and omit part of storage, the bootloader and factory data. An application-only rollback restores code, never lost pairings. Keep each half's working application available before testing a new pair.

## Hatsu Suite development builds

**Start with Direct Stock for the first controlled test.** For new builds, verify the exact files before testing. See the v1.0 record for hardware results on the saved pair. Keep the working pair in service until local recovery is independently available for both controllers. Both bootloaders show the same drive label. Never drag the whole directory to a keyboard, run the archived erase scripts or mix generations.

### Choose one connection mode

The Direct right half and both Dongle satellites use USB for power during normal operation. They should stay out of Windows Device Manager while running. The separate UF2 bootloader still uses USB for updates. Direct left and the XIAO receiver retain USB typing and Studio.

For the Direct Enhanced upgrade from Hatsu Suite Power, only the right image changes. After flashing, check J with the right cable connected, confirm the right application no longer enumerates, then check battery operation and sleep. A disconnected entry under Show hidden devices can remain from older firmware.

- **Direct** uses `direct-left-stock.uf2` and `direct-right.uf2`. Left handles USB, Bluetooth hosts and Studio. Right sends keys over the split link. Its application exposes no USB keyboard. For another profile, change only the left file to `direct-left-enhanced.uf2` or `direct-left-enthusiast.uf2`.
- **Dongle** uses both `dongle-left.uf2` and `dongle-right.uf2` plus exactly one `dongle-xiao-<profile>.uf2` on a dedicated Seeed Studio XIAO nRF52840 with the matching ZMK bootloader layout (application at 0x27000). Both halves become wireless peripherals. The [receiver](https://zmk.dev/docs/hardware-integration/dongle) must remain powered for typing. Never put its file on a Hatsu. Confirm receiver bootloader compatibility separately.

Moving from legacy firmware to the modern pair starts with fresh settings. Expect new split and host pairing. Direct and Dongle have independent settings banks on each half. Switching connection modes requires replacing both half applications. All three profiles in each mode share central settings, so saved Studio edits may override compiled defaults. Record customizations before switching. Use Studio's keymap reset to get the compiled layout back if needed. Do not erase Bluetooth settings for a profile change.

### Stock

The [OEM reference](../docs/stock-hatsu.md) covers all 52 switches on both typing layers. Stock and Enhanced use plain typing keys without home-row hold delays. Dot means either outer bottom thumb control, not the punctuation key.

| Input | Candidate behavior |
| --- | --- |
| Either Fn | Invert the active typing layer while held. Both together count as one hold. |
| Fn Switch | Toggle the base/function latch until switched again or restarted. |
| Dot + Tab / A / S | Select Bluetooth host 1 / 2 / 3. Hold for three seconds to clear the selected host profile for pairing. This loses that host bond. |
| Dot + P | Show the local charge color on each side for three seconds when gauge data is available. |
| Dot + U | Physically unlock [ZMK Studio](https://zmk.dev/docs/features/studio) over USB on the active central. It relocks after 120 seconds idle or disconnect. No wireless Studio transport. |
| Dot + W | Restart the left controller. |
| Dot + E / I | Request left / right USB bootloader respectively. |
| Hold Esc on left or backslash on right during a true power-on | Connect USB power and hold from matrix startup for at least 1.5 seconds. The press must start within the first 500 ms. This works independently of pairing. Confirm each one on hardware before relying on it. |

### Enhanced

Keeps Stock typing and adds these Dot shortcuts.

| Hold Dot and press | Action in listed order |
| --- | --- |
| D / F / G | Previous track, play or pause, next track |
| V / B / N | Volume down, volume up, mute |
| Z / X | Select USB or Bluetooth output |
| C | Caps Word |
| H / J / K | Fn lighting, wave, dark |
| L | Step through 26 LED channels at 600 ms each, then resume the chosen effect |
| R | Cycle the active output's color through red, orange, yellow, green, cyan, blue, magenta, white and back to the palette default |
| T | Cycle Jade, Sunset and Glacier palettes. Clears all four color overrides |
| Y | Cycle normal, fast and slow speeds for both keys and bars |
| M | Ripple expands from each press on its own half. Overlapping rings blend by maximum brightness. |
| Comma | Rain falls down staggered columns into the thumb clusters. |
| Period | Breathing fades all keys together. |
| Slash | Reactive lights only the key pressed, then fades it over 640 ms at normal speed. |
| [ / ] | Step down or up through 25%, 50%, 75% and 100% of the existing brightness. |
| Q | Restore Fn lighting, normal speed, full brightness and Jade with no color overrides. Leaves keymaps and bonds alone. |

### Lighting engine

**Upgrade from the calibrated wave release.** Use this release's matching right half and Enhanced left half in Direct mode. For receiver mode use matching satellites and the Enhanced or Enthusiast receiver. The shortcut modifier is the outer thumb Dot key. For Breathing, hold that key and tap the punctuation period. Stock keeps its original controls.

The calibrated wave still takes 2.72 seconds at normal speed. Both halves follow the central's animation clock with periodic corrections for drift. A small Bluetooth delay is possible. Ripple and Reactive use physical positions even after Studio remapping. They stay local so lighting adds no per-key radio messages. The keyboard never saves the press history. Local lighting resumes on activity. The central keeps both sides active during one-handed use and switches them to idle after about 30 seconds.

The active central saves mode, brightness, speed, palette and four host colors two seconds after the last adjustment. Allow three seconds before restarting. These settings are shared by Enhanced and Enthusiast on the same central. The receiver keeps its own copy. Brightness affects key LEDs and bars, with the existing USB boost and battery limits. Battery display, low battery warnings and the LED test bypass dimming. The test is temporary. Dot + K switches off decorative lighting. Dot + P still shows battery levels.

**First hardware test.** Check A and J, then Dot + J. Try each effect on both halves including the thumb keys. Select Breathing, lower brightness one step and switch speed. Wait three seconds, restart with Dot + W and check the saved effect, brightness and speed. Check one-handed typing and idle. Dot + Q returns to defaults. Battery cost and real-world synchronization still need measurement.

### Enthusiast

Includes Enhanced. Hold A / S / D / F for GUI / Alt / Ctrl / Shift. J / K / L / semicolon mirror those modifiers from Shift to GUI. Positional holds favor opposite-hand chords, with a 220 ms tapping term and 125 ms prior idle. Tune these after testing fast rolls.

Hold Dot with Space or Enter for the pointer layer. I / J / K / L move up / left / down / right. W / X scroll up / down. A / S / D click left / middle / right.

### Battery and lighting

Each side reads its own CW2015 gauge. Dot + P requests red below 25%, amber at 25-49%, yellow-green at 50-74% and green from 75%. Invalid samples suppress the display. The central forwards peripheral battery readings to Bluetooth battery services. Host display support varies. Stock pulses green when active. Charging uses a blue-green flow when the SGM41511 reports charging. The driver only reads identification and status. It never sets charge limits. Switch lights follow Fn by default. LED power is disabled at idle after 30 seconds.

#### Enhanced and Enthusiast light bars

Both halves follow the central's actual output, including automatic USB fallback. The default Jade palette uses green for USB, blue for Bluetooth 1, teal for Bluetooth 2 and rose for Bluetooth 3. Select an output and tap Dot + R to customize it independently. Dot + T resets those choices when switching palettes. Dot + Y changes breathing and flow timing. The breathing period cycles from 3.84 to 1.92 to 5.76 seconds. These choices are saved with the lighting settings.

| Signal | Meaning |
| --- | --- |
| One steady white segment | The active host reports Caps Lock. Caps Word is independent |
| Brief green, blue, gold or pink flash fading over 640 ms | Entered Base, Function, Controls or Pointer respectively |
| Purple glow | Studio is unlocked |
| Breathing amber | No active host or a required split link is missing. A detached half can report loss after receiving its first status update |
| Red pulse every 12 seconds | That half has a valid reading at or below 15% and charging has not been detected |

Dot + P overrides other colors for three seconds, even in dark mode. Otherwise dark mode and the LED test suppress the bar. Low battery takes priority over connection loss, followed by Caps Lock on one segment, Studio, layer feedback, charging and the host color. Status changes can wake an idle bar for three seconds. The central retries on reconnect and refreshes the state every ten seconds while active. This is a convenience indicator, not a guarantee of connection or Studio lock state.

For hardware acceptance, check all outputs and Caps Lock from the host, unlock and relock Studio, disconnect each half separately, then test idle, charging and battery operation. Repeat with the XIAO. Confirm that both bars agree on global status and report local charge independently. Use all matching half images from this release, including the shared peripherals.

### Read-only preflight

Extract the bundle to a local folder. Run from that folder with Python 3 and a private copy of one half's current bootloader export. Repeat for the other half using its own export.

```powershell
python -B preflight.py "C:\private\left\CURRENT.UF2" . --mode direct --profile stock --target direct-left-stock.uf2
python -B preflight.py "C:\private\right\CURRENT.UF2" . --mode direct --profile stock --target direct-right.uf2
```

This checks the nine files and their SHA-256 manifest, export framing, installed application, side, requested file and destination bank. It recognizes the repaired legacy pair, earlier Direct Stock, USB Bright Stock/Enhanced calibrated Wave Enhanced, lighting engine and Direct Power builds, and this bundle's Hatsu builds. It refuses unknown images and occupied destination banks on legacy devices. After a rollback, an occupied bank needs manual review. A pass identifies a file only. It cannot verify the connected physical device, authenticate a download or guarantee recovery. It never writes to either controller.

### Storage and release checks

The [manifest](west.yml) pins ZMK 603bc3c7 and Zephyr 4.1 at 10ba6d0c. The Hatsu app occupies [0x1000, 0xd4000). Legacy NVS is reserved through 0xdbfff. Direct uses [0xdc000, 0xe3000) and Dongle [0xe3000, 0xea000). Both banks were erased in the two historical exports. The remaining tail and bootloader at 0xf4000 are excluded. Firmware logging and startup bond resets are disabled in the new builds.

Before daily use, verify independent bootloader access and application rollback, then test all switches, Fn inversion, fast rolls, simultaneous cold starts, restart with bond retention, Studio unlocking and relocking, all host slots, range and battery-only operation. Confirm actual LED order and colors, gauge readings, idle draw and wake on both sides. Test receiver mode separately. Studio geometry is approximate. OEM host flashes and shutdown gestures are outstanding. Sleep and wake were reported working before the USB cleanup. Repeat on the final pair and measure idle current. Dot + O does nothing because there is no OEM restore image. Timing, radio performance and lighting parity remain unmeasured.

### Build and check

Use a separate Linux or WSL directory to avoid collisions with the historical submodules. Install an Arm Zephyr SDK 0.17.0, Python 3.12, Git, CMake 3.31, Ninja, dtc, protoc and a host C compiler. Activate a dedicated Python environment with West 1.4.0. Run the following from this repository's root. The snapshot is separate from the original tree, so refresh it for later edits.

```bash
work=$(mktemp -d)
cp -R firmware "$work/miaobreak"
cd "$work"
unset ZEPHYR_BASE
# Ensure protoc and dtc are on PATH before building Studio.
protoc --version
dtc --version
west init -l miaobreak
west update --narrow -o=--depth=1
python3 -m pip install -r zephyr/scripts/requirements-base.txt 'protobuf<6'
west zephyr-export
bash miaobreak/build.sh
```

The script runs host logic tests, builds nine images, rejects malformed and swapped files, verifies the compiled keymaps, split transforms, settings, recovery registration, vectors and UF2 contents against the linked binaries, then writes `hatsu-suite/` and checks SHA256SUMS. It never flashes hardware. Build paths and tool versions can change hashes. Zephyr flags KSCAN and BT_CTLR as deprecated. Recheck scanning and Bluetooth when migrating those dependencies.
