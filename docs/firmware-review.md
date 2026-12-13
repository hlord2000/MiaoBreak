# AM Hatsu firmware review

Reviewed 2026-12-12. This describes the **original pinned implementation**, before the recovery changes. The immediate repair is a left application change. Preserve the working split bond, right application and bootloaders. A replacement firmware platform is a separate release.

## Scope and evidence

I compared [Hatsu ZMK 54d11392](https://github.com/hlord2000/zmk/tree/54d11392081c857930ffbf47518ddb5452b43053/app) with its upstream merge base [34c8b3f1](https://github.com/zmkfirmware/zmk/tree/34c8b3f1e30725d2711d5a75cd2da8e60da7b995). The diff spans 42 files, 2,066 additions and 23 deletions. I followed the board definitions into the split transport, keymap, battery, USB and LED code, including the separate Zephyr driver. I checked the project hardware notes, the CW2015 and SGM41511 datasheets, and the reported USB and pairing behavior. The device observations come from the recovery session. The source review did not touch the hardware.

I counted the matrix entries, layer bindings and LED indices in the pinned sources and evaluated the battery bar arithmetic at boundary values. The results below distinguish observed behavior from code paths that still need testing. There is no OEM flash image, measured stock latency or power trace in this repository. Neither a source diff nor a successful typing test establishes full factory parity.

## Release blockers

### Critical · The central deletes Bluetooth bonds during normal startup

The left half [loads settings and then calls `zmk_ble_unpair_all()` on line 658][ble-init], outside the conditional ending on line 656. Turning off `CONFIG_ZMK_BLE_CLEAR_BONDS_ON_START` alone cannot fix it. [The helper][ble-helper] unpairs the default Bluetooth identity and deletes host profiles. It leaves the split address slot behind. The [right peripheral][peripheral] directs advertising to its remembered partner when bonded. The two sides can therefore remember the same device address while disagreeing about the bond. The [build selects this central BLE code only for the central][cmake].

This matches the startup warning, deleted left record, surviving right record and successful pairing after the right settings reset. The [originating change](https://github.com/hlord2000/zmk/commit/c072f75563ab855588a14d5de043d7ef7973924d) came through the boot-key branch. The later keymap update did not remove it.

* Remove the unconditional call, keep the ordinary build's clear-on-start option off, and preserve the explicit recovery path. Check the effective configuration and compiled startup path. Do not ship the original left UF2 as an upgrade.
* Verify that the repaired left restarts twice with the right powered, reconnects without resetting either side's settings, and types from both sides. Then check right-only and simultaneous cold starts. A new pairing after erasure is insufficient evidence of persistence.
* The [ordinary Bluetooth clear action][host-clear] affects the active host profile. Keep it distinct from split recovery. For a future deliberate full reset, provide separately labeled, board-specific [settings reset builds](https://zmk.dev/docs/troubleshooting/connection-issues) for both halves. Never require a reset during routine updates.

### High · The left release can log what the user types

The [left defconfig][left-config] enables debug-level USB logging, an 8-second startup delay and a 20,000-byte log buffer. [Matrix positions][kscan] and [press and release keycodes][keycodes] are logged. A local reader of the CDC port could reconstruct input. In the session, buffer-full messages also drowned out connection diagnostics. The [right defconfig][right-config] does not enable the same debug stream. Silence on its serial port is expected.

Use a separate diagnostic build. Disable USB debug logging, RTT and unused consoles in the daily build while retaining USB HID. Restrict diagnostics to connection state, timings and error counts. Test that a normal typing session produces no key events on diagnostic interfaces. Keep raw logs and `CURRENT.UF2` backups private because they can contain input history or Bluetooth settings respectively.

### High · The battery indicator can read past its channel maps

The [gauge driver][gauge-get] returns the high byte of the state-of-charge register. The [battery cache][battery] saves it before checking the Bluetooth service result. The [indicator][indicator] converts this into a segment count without validating the sample. With 12 channels and four RGB segments, 124 gives four segments, 125 gives five and 255 gives ten. The loop can then read 15 or 30 entries from 12-element arrays. This requires an invalid gauge reading. It was not observed on the user's board.

Reject samples outside 0–100 before storing or publishing them. Represent an unavailable gauge separately from empty, limit the loop to the actual array length, and assert equal channel and color counts divisible by three. Add tests for 0, 1, 24, 25, 50, 75, 99, 100, 101, 124, 125, 255 and a bus error. Today's floor calculation produces a completely dark bar at 1–24% and lights all four segments only at 100%. Verify low-battery semantics against the stock reference before changing the thresholds.

### High · Indicator initialization uses an undefined return value

[`set_color_all_leds()`][indicator] reaches line 102 without returning a value, and line 106 consumes the result at startup. The bar loop also overwrites earlier errors, and the top-level update can return an uninitialized variable if neither rendering option is enabled. The [indicator behavior][indicator-behavior] discards the queue submission result. Return a defined success code, propagate the first negative failure, validate the LED device, and enforce one rendering mode. Treat return-type diagnostics as build failures. Test the first, middle and last channel failing separately.

## Reliability and stock behavior

| Priority | Evidence and impact | Recommended change and check |
|---|---|---|
| High | [The system layer][keymap] contains **47 bindings**. Default and function each have 52. Line 45 has 11 entries and the final four-key row is absent. [The keymap array][bindings] zero-initializes the remaining five slots. Missing slots can fall through with a warning and are not explicit transparent bindings. | Make every layer exactly 52 positions and validate after preprocessing. Explicitly choose transparent or blocked behavior. Test both thumb clusters with Fn held and latched. Keep maintenance actions away from normal stock chords. |
| High | [The split central][central] reserves a slot before stopping scanning. On a scan-stop error the function returns without releasing the slot, unlike the connection-create error path. Its scanning flag is cleared before the stop result is known. This inherited failure path could strand a retry. | In a maintained port, test a failed scan stop, connection create and security negotiation. Verify that the slot returns to an available state and the device retries. No evidence ties this path to the observed loss of pairing. |
| Medium | [Gauge mode writes][gauge-mode] serialize two big-endian bytes to the single-byte MODE register. A sleep request would put zero in the first byte and 0xC0 in the following byte. The current initialization only calls wake and ignores its error. [Fetch-all][gauge-get] exits after reading charge alone, and remaining time includes the alert bit. See [CW2015 pp. 8–10](CW2015_Fuel_Gauge/CW2015.pdf#page=8). | Use an 8-bit MODE operation preserving unrelated bits, check initialization errors, fetch every requested channel and mask remaining time to 13 bits. Verify with fake I²C responses including an asserted alert. Keep batteryless USB operation usable. |
| Medium | The [custom AW20216S driver][led-driver] treats 255 as full scale. [ZMK backlight][backlight] supplies 0–100 percent, while the RGB indicator supplies raw 0–255 values. A 100% backlight command gives PWM 100/255. The driver does not bound the index on its brightness path, and on/off can report success after an SPI error. | Separate raw RGB channels from percentage brightness. Preserve the measured light level and current budget before changing scaling. Bound indices, propagate errors, and verify each white and RGB channel. Do not silently raise peak PWM. |
| Medium | The [backlight defaults][power] request on at 40% with no idle-off default. The indicator initializes to a steady color and restores it after the timer. Both halves select +8 dBm, and neither board defconfig enables deep sleep. Current draw has not been measured. | Start with the stock illumination behavior and a measured idle timeout. Coordinate indicator, white LEDs, driver enable and sleep on both sides. Measure idle, active, reconnect and wake current separately before choosing radio power or enabling deep sleep. |
| Medium | The [boot listener][boot-key] responds to any qualifying press during the 500 ms startup window. [Position 0 or 11][matrix] is enabled locally by the corresponding board. That gives a valuable offline recovery path but can switch to USB storage during an ordinary early keypress. The [reset helper][reset] describes a full reset but only clears BLE data. | Retain independent left Esc and right backslash recovery, as well as a deliberate connected maintenance shortcut. Test with the peer unavailable and on battery wake. Distinguish a held-at-power-on gesture from an ordinary early tap. Never attach a settings erase to normal wake. |
| Medium | The [manifest][manifest] names a moving Zephyr fork branch. Its custom LED driver is outside the pinned ZMK tree. There are no Hatsu-specific automated tests in the fork delta. | Freeze the complete West manifest and build environment, archive generated devicetree, effective config, map, SHA-256 and source revision per artifact, and reject an unexpected target or memory range. |

### Board wiring and charging

The [matrix transform][matrix] contains 52 distinct row/column pairs, 26 per half. The [left][left-dts] applies row offset 8 and column offset 4. The [right][right-dts] reverses the first six row pins and swaps the first and third columns relative to the left. Both use row-to-column diodes. Keep the transform and pin arrays together. The physical order cannot be reconstructed by simply mirroring key names. I found 38 distinct LED channels per board, matching the [LED notes](BFWH_AW20216S_LED_Driver/doc.md) as sets. Left SPI uses SPIM and right uses SPI. Test both before consolidating those definitions.

The boards define CW2015 at 0x62 on I²C1, with SDA P0.12 and SCL P0.11. The [SGM41511 note](SGM41511_Battery_Charger/doc.md) places the charger on this bus, while the [Qi receiver note](CP2031_Qi_Charger/doc.md) only reports that no I²C connection was apparent. The reviewed board configuration does not implement a charger policy. The [SGM41511 datasheet, pp. 19–20](SGM41511_Battery_Charger/SGM41511.pdf#page=19) describes autonomous operation after reset. That is not proof of actual current limits or charging health on this PCB. Leave charger registers and limits unchanged. Verify wired and Qi behavior independently on each assembled half before claiming charging support.

### Update boundary

The [pinned partitions][flash] place the MBR below 0x1000, application at 0x1000–0xD3FFF, settings at 0xD4000–0xF3FFF and bootloader at 0xF4000–0xFFFFF. Check every application UF2 block against the application range. A bootloader's exported file can span part of the settings area without covering all of it. Treat it as a private snapshot, not a stock image or a routine update. Both bootloader volumes have the same label. Identify the side from its application and validate it immediately before any write. The original [OpenOCD script](../flashing/angry_miao.cfg) calls recovery before writing the bootloader and provides no subsequent explicit verification. It is unsuitable for normal upgrades on these already-working UF2 boards.

## Modernization path

1. **Stabilize first.** Preserve the current application layout, bootloader entry, key scanning and split protocol for the pairing repair. Verify restart persistence before connecting a new feature build. Keep a known-good corrected pair of application images available offline.
2. **Move hardware into an external board module.** ZMK's [board guide](https://zmk.dev/docs/hardware-integration/new-board) covers keyboards with integrated MCUs. At review time the latest [published release](https://github.com/zmkfirmware/zmk/releases/tag/v0.3.0) uses [Zephyr 3.5](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/west.yml). The [reviewed main snapshot](https://github.com/zmkfirmware/zmk/blob/603bc3c75759ae59ead26d7e772f91157833a2e8/app/west.yml) uses Zephyr 4.1 and [new board metadata](https://github.com/zmkfirmware/zmk/blob/603bc3c75759ae59ead26d7e772f91157833a2e8/app/boards/kinesis/adv360pro/board.yml). Choose and pin one target per build. Avoid mixing layouts from these two generations. Start with paired USB HID, split BLE and offline boot entry. Port the necessary CW2015 and AW20216S functionality in isolated modules with tests. Do not replace the working bootloader solely to modernize ZMK.
3. **Give the stock layout priority.** Maintain a 52-position stock profile with the original modifier sides, Fn actions, thumb assignments and documented hold times. Match output and indicators before offering alternate layouts. Keep tap-hold, combos, alternate layers and new timing algorithms opt-in. Validate all key-down and key-up events, cross-half chords and simultaneous rolling keys on real hardware.
4. **Make customization reversible.** Add a [physical layout](https://zmk.dev/docs/hardware-integration/physical-layouts) aligned with the transform, and optional [ZMK Studio](https://zmk.dev/docs/features/studio) over USB on the central with an explicit unlock gesture. Provide a way to restore the stock keymap independently of Bluetooth bonds. Keep the debug serial endpoint separate from Studio.
5. **Measure both halves.** Use [split battery fetching and optional proxying](https://zmk.dev/docs/config/split) to show both levels where the host supports it. Test [sleep and soft off](https://zmk.dev/docs/config/power) with wake sources on each side. Ensure a wake gesture cannot accidentally put either half into the bootloader. Measure input latency and missed or repeated events over USB and Bluetooth before and after tuning.

## Acceptance checklist

| Test | Pass condition |
|---|---|
| Reboot and retention | Two left restarts, right-only restart, then both startup orders. Both halves type each time without clearing settings. A paired host reconnects without re-pairing. |
| Stock typing | Check all 52 physical positions in every layer, Fn toggle and hold, cross-half modifiers, rapid alternation, held-key release and deliberate maintenance gestures. Compare actual host events with the factory reference. |
| Interrupted split | Power down the right with a key held. Verify release on the host, then reconnect and type without a stuck modifier or manual reset. |
| Independent recovery | Each half can enter its own UF2 bootloader without its partner. A normal restart exits recovery. Updates preserve settings. |
| Power and lighting | Check separate battery levels, no-gauge error, USB and Qi behavior, idle lighting, overnight battery drain and wake from both sides. Record readings instead of claiming an unmeasured runtime. |
| Build and privacy | Build both roles from a clean pinned manifest. Check every layer length, unique matrix entries, LED bounds, partition limits and release logging. Keep per-device raw backups and serial traces out of public artifacts. |

[ble-init]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/ble.c#L613-L666
[ble-helper]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/ble.c#L279-L326
[host-clear]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/ble.c#L212-L224
[cmake]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/CMakeLists.txt#L39-L76
[peripheral]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/split/bluetooth/peripheral.c#L46-L66
[central]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/split/bluetooth/central.c#L420-L463
[left-config]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_left_defconfig#L15-L70
[right-config]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_right_defconfig
[kscan]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/kscan.c#L58
[keycodes]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/behaviors/behavior_key_press.c#L20-L33
[gauge-get]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/module/drivers/sensor/cw2015/cw2015.c#L81-L159
[gauge-mode]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/module/drivers/sensor/cw2015/cw2015.c#L42-L78
[battery]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/battery.c#L35-L66
[indicator]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/battery_indicator.c#L37-L137
[indicator-behavior]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/behaviors/behavior_battery_indicator.c#L23-L45
[keymap]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.keymap#L15-L51
[bindings]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/keymap.c#L36-L68
[led-driver]: https://github.com/hlord2000/zephyr/blob/59ac6226203a17e76003cb086e569ac8fac0fcfc/drivers/led/aw20216s.c#L128-L198
[backlight]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/backlight.c#L52-L80
[power]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/Kconfig#L290-L339
[boot-key]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/boot_magic_key.c#L37-L80
[matrix]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.dtsi#L26-L57
[left-dts]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_left.dts
[right-dts]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_right.dts
[reset]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/reset.c#L43-L48
[manifest]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/west.yml#L1-L17
[flash]: https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.dtsi#L94-L134
