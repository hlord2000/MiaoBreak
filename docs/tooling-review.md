# Hatsu flashing, bootloader and release audit

Reviewed the original MiaoBreak tree at [9c71637](https://github.com/hlord2000/MiaoBreak/tree/9c716377c5d896b540d4a9e149ab52096a1a9e35), its two pinned submodule sources, and the three original binaries. This is a static review. No programmer, keyboard, serial port or private device backup was accessed for this audit. The findings below concern that baseline, even if newer fixes coexist in this checkout.

**Keep the installed USB bootloader for the pairing repair.** Neither an SWD mass erase nor a bootloader replacement is needed to change the application. The pairing bug is in application code. The bootloader has separate limitations that affect recovery and future releases.

## Priority findings

### Critical · The documented installer runs a destructive conversion on every invocation

[The OpenOCD procedure](../flashing/angry_miao.cfg#L1-L21) calls `nrf52_recover` before any file check or image verification. In [OpenOCD 0.12.0](https://github.com/openocd-org/openocd/blob/v0.12.0/tcl/target/nrf52.cfg#L69-L118) this is an ERASEALL operation. A missing HEX, interrupted write or loose connector can leave no working application or USB bootloader. There is no manufacturer restoration image here. The warning about factory firmware loss is warranted.

The [shell](../flashing/flash.sh) and [batch](../flashing/flash.bat) wrappers rely on the caller's working directory for the configuration file. The Tcl procedure computes its path at invocation using `info script`, which can lose the script's source context. A missing configuration normally fails early. A wrong HEX path can fail **after** the erase. The shell script lacks a shebang, and its two-second delay is absent on Windows. Neither wrapper identifies which connected probe and board the user intended.

* Separate ordinary USB updates, pairing recovery and first-time factory conversion into different entry points. Make discovery read-only by default. Reserve conversion for an explicit, separately confirmed workflow.
* Before any destructive step, resolve absolute paths, validate all image records, hashes and target ranges, identify the probe and target, and require a stable fixture. Do not rely on tilting loose pins as described in the [original procedure](../README.md#step-4-program).
* Pin a tested OpenOCD release and scripts. Fail on all errors, perform [readback verification](https://openocd.org/doc/html/Flash-Commands.html) before reset, then verify bootloader USB identity. Test failure paths with a fake OpenOCD executable and dry-run fixtures.

### High · The same USB identity represents both halves

Both sides use [one bootloader board definition](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/boards/angry_miao_hatsu/board.h#L49-L60). The volume label `AM_HATSU`, VID/PID `23A4:00B7` and board ID cannot distinguish left from right. The bootloader accepts both board-specific and generic nRF52840 [application family IDs](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/usb/uf2/ghostfat.c#L405-L446). Both shipped applications use the generic ID. The README calls the files `left.uf2` and `right.uf2`, while the actual names start with `hatsu_`.

Update one half at a time. Bind its normal USB identity to the bootloader by physical USB path and a verified per-device backup. Recheck immediately before copying. Reject an unknown or ambiguous target, mismatched side, wrong family, duplicate or missing blocks, and writes outside the application partition. Track automatic removal and re-enumeration. A disappearing drive alone cannot prove success. Verify the new application identity and both sides' key events.

### High · A USB backup exposes pairing data and omits some flash

The [application partitions](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.dtsi#L104-L130), [release build reservation](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/Makefile#L114-L128), [UF2 limits](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/usb/uf2/uf2cfg.h#L25-L35) and [virtual file code](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/usb/uf2/ghostfat.c#L366-L388) imply these half-open byte ranges for this build.

| Region | Start | End exclusive | Included in CURRENT.UF2 |
|---|---|---|---|
| Master boot record | 0x00000 | 0x01000 | No |
| Application | 0x01000 | 0xD4000 | Yes |
| First 88 KiB of settings | 0xD4000 | 0xEA000 | Yes |
| Final 40 KiB of settings | 0xEA000 | 0xF4000 | No |
| Bootloader and metadata | 0xF4000 | 0x100000 | No |

The 3,728-block file also excludes UICR configuration. It can contain Bluetooth bonding material. Store backups privately outside the repository per physical device, with a checksum and timestamp. Never publish a raw backup or distribute it as release firmware. Replaying a backup can restore stale bonds and leave later settings pages untouched. Provide a separate application-only rollback artifact. Use a tested, version-matched settings migration when state must change.

The bootloader's own [upgrade code](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/usb/uf2/ghostfat.c#L540-L546) stages a replacement in `[0xE0000,0xEA000)`, inside ZMK settings. Application writes also [flush individual pages](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/flash_nrf5x.c#L36-L78) before all blocks arrive. Account for interrupted updates and lack of automatic rollback. Keep the legacy layout until tested migration and recovery paths exist.

### High · Binary provenance and repeatable builds are missing

The UF2s first appeared in [10e192c](https://github.com/hlord2000/MiaoBreak/commit/10e192c248a1c533361e4e24425d029c91c64eb1). The [next submodule update](https://github.com/hlord2000/MiaoBreak/commit/e4df04332d35a2e0e6d2273d7c4687dadc2fb22d) advanced ZMK by [six commits](https://github.com/hlord2000/zmk/compare/0abce90aee11636b7d8fa28b9edbe5bff66bdef2...54d11392081c857930ffbf47518ddb5452b43053), including changes to BLE, keymaps and boot behavior. The order alone cannot establish which sources produced the images. The [west manifest](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/west.yml) resolves a fork's moving branch `v3.2.0+zmk-fixes`, observed at `59ac6226203a17e76003cb086e569ac8fac0fcfc`. The top-level baseline has no build workflow, dependency lock, release manifest or tests. The [bootloader fork's CI](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/.github/workflows/githubci.yml#L87-L113) is separate.

Freeze the recursive manifest, SDK, compiler, Python packages, submodules and build environment. Archive each side's merged devicetree, final Kconfig, linker map, ELF, UF2 and hashes. Publish a signed release manifest with board revision, side, compatible bootloader, source revision, partition boundaries, migration requirements and rollback instructions. Require cold-boot pairing persistence before promoting a release.

### Medium · Bootloader pin assumptions conflict with the hardware notes

The [Hatsu bootloader](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/boards/angry_miao_hatsu/board.h#L36-L43) calls P1.08 unconnected and assigns it to the second button. [Board initialization](https://github.com/hlord2000/Adafruit_nRF52_Bootloader/blob/f2f0290a11fc1e8920999689d8b04a56496876b3/src/boards/boards.c#L47-L79) configures a pull-up. The [LED notes](BFWH_AW20216S_LED_Driver/doc.md) and [left](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_left.dts#L141-L145) and [right](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu_right.dts#L133-L137) devicetrees identify it as active-high LED enable. Measure the pin, LED state and current through boot and suspend before changing the board definition. No causal link to pairing loss was established.

The [KiCad board](nRF52840_Microcontroller/schematic/schematic.kicad_pcb) contains one footprint and zero routed segments or vias. Treat it as a reverse-engineering aid. Document board revision, physical orientation, connector latch and removal direction, battery and Qi isolation, measured supply rails, and verified reset access. Keep the distinction between observations and assumptions in the [charger notes](CP2031_Qi_Charger/doc.md). Ignore generated KiCad caches, locks and session files.

### Medium · The LED exploration tool writes immediately to an unverified port

[main.py](../led_tickler/main.py#L16-L60) imports `serial` while [requirements.txt](../led_tickler/requirements.txt) installs `pyusb`. Importing the module starts a sweep of `/dev/ttyACM2`, reopens the port each time, writes before any confirmation, and continues after errors. There is no protocol check, previous-channel cleanup or guaranteed shutdown. A normal ZMK CDC interface may provide logging only.

`range(217)` includes channel 216. The custom [driver header](https://github.com/hlord2000/zephyr/blob/59ac6226203a17e76003cb086e569ac8fac0fcfc/include/zephyr/drivers/led/aw20216s.h) uses a last index of 0xD7 (215). The [brightness implementation](https://github.com/hlord2000/zephyr/blob/59ac6226203a17e76003cb086e569ac8fac0fcfc/drivers/led/aw20216s.c#L128-L171) checks brightness but omits the channel bound. Restrict the diagnostic to known channels and an explicitly identified development shell. Require a main guard, dry run, `pyserial`, bounded reads and writes, response validation, low initial brightness, one active channel, cleanup on exit and mocked serial tests. Do not include the shell in production.

## Original artifact checks

Calculated from Git blobs at the baseline. Both UF2s pass magic, sequence, count, family, payload size, alignment and contiguous address checks. Their reset vectors point inside the corresponding application. Intel HEX record lengths and checksums pass. Its data occupies `[0,0xB00)`, `[0xF4000,0xFC434)`, `[0xFD800,0xFD858)` and `[0x10001014,0x1000101C)`. The final region sets the bootloader and MBR parameter page addresses. These checks establish structure only.

| Artifact | Blocks or format | End exclusive for applications | SHA-256 |
|---|---|---|---|
| hatsu_left.uf2 | 970 | 0x3DA00 | `9882e71a261f9490e7d319f12e7a28b905fc892b41e4489476a7c00ae45ffe20` |
| hatsu_right.uf2 | 635 | 0x28B00 | `4726b69e074c3217038afd04c62d9de7dbed80c34bb5837650e834ce41a06a11` |
| angry_miao_hatsu_bootloader-0.8.0_nosd.hex | Intel HEX, LF | — | `4b7764ad1d4f99280bc74c86636a3174b051fc8474859c9ed527931aad654e68` |

This Windows checkout converted the HEX to CRLF, changing its file hash. Set explicit Git attributes for firmware artifacts and shell line endings. Verify exact release bytes before installation.

## Release checks

1. In CI, reject files with bad checksums, swapped halves, malformed ranges, truncated writes, invalid vectors and any settings overlap in an ordinary update. Simulate missing files, paths with spaces, probe loss, wrong directories, duplicate drive labels and interrupted copies without touching hardware.
2. On a spare matched pair, verify independent bootloader entry and recovery on each side, ordinary application update, rollback, paired cold starts in both orders, BLE host profile persistence, USB-only operation, sleep/wake and every physical key. Test the battery and lighting paths on the same board revision.
3. Keep development diagnostics opt-in. Publish only application images and public verification data in the routine release. Keep programmer conversion and any destructive reset procedure separate, with explicit consequences and prerequisites.
