# Hatsu v1.0

Direct Enhanced · 12 December 2026 · Angry Miao Hatsu, 52 keys

This is the working pair saved after the USB cleanup. **No update is needed on the keyboard used to make this release.** The version identifies these two application files. It does not change the name shown by Windows or ZMK Studio.

| Half | Application | Role |
| --- | --- | --- |
| Left | `direct-left-enhanced.uf2` | USB keyboard, Bluetooth host connections, USB Studio, layout and lighting preferences |
| Right | `direct-right.uf2` | Wireless split peripheral. USB supplies power in normal use. The UF2 bootloader still uses USB data. |

## Release notes

The layout uses plain typing keys, momentary Fn inversion and a function latch. The left handles three Bluetooth host slots. The pair keeps saved bonds across normal restarts. USB Studio can edit the layout. Six lighting modes, three palettes, per-output colors, speed and brightness are saved on the left. The right application no longer starts an unused USB interface that triggered a Windows driver warning.

Lighting idles after about 30 seconds. On battery, a shared brightness limit per half reduces demand from many lit keys. Each half checks its own USB power, held keys and wake pins before attempting deep sleep after about 15 minutes of inactivity. Tap Shift on **each** sleeping half and wait for reconnection. The first tap may be consumed.

### Quick reference

Hold an outer bottom thumb key (Dot) and tap the indicated key. Allow three seconds after lighting changes before restarting.

| Key | Action |
| --- | --- |
| Tab / A / S | Select Bluetooth slot 1 / 2 / 3. A three-second hold clears the selected bond. |
| Z / X | USB / Bluetooth output |
| U / P | Unlock USB Studio / show battery colors for three seconds |
| H / J / K | Fn lighting / wave / dark |
| M / comma / period / slash | Ripple / rain / breathing / reactive |
| R / T / Y | Output color / palette / animation speed |
| [ / ] | Dimmer / brighter |
| Q | Reset lighting preferences only |
| W | Restart left |
| E / I | Enter left / right bootloader |

Battery colors run from red below 25% through amber at 25–49%, yellow-green at 50–74% and green at 75% or above. Each half reports its own gauge.

## Restore this pair

1. Extract the archive on the PC. Run `python -B check.py` in the extracted directory to verify both application files. The checker never writes to a device.
2. Connect both halves with USB data cables. With the split working, use left Dot + I for the right. Only one AM_HATSU volume should be mounted. Both halves use the same drive label.
3. Save that volume's CURRENT.UF2 and INFO_UF2.TXT to a new private folder for that side. Run `python -B check.py "path/to/CURRENT.UF2"` on the fresh copy. If the identity is unknown, ambiguous or unexpected, stop and verify the installed release and physical side independently. Future builds may be unknown to this checker.
4. Skip an application that already matches. Otherwise, copy only the matching UF2 to the identified volume. Let it restart and test J. The right should disappear from USB after the bootloader exits.
5. Repeat with left Dot + E and a separate backup folder for the left. Test A and J, lighting, Dot + P and Bluetooth. Keep the cables connected until the USB checks finish.

If a matching half is already in the bootloader, exit by restarting that half or reinstalling its verified same-side application. If the split is unavailable, the firmware also requests local recovery when Esc on the left or backslash on the right is held from a true startup with USB power for at least 1.5 seconds. This fallback still needs an independent hardware test. Plugging in a cable alone may not restart a battery-powered half.

The applications exclude the bootloader and settings banks. A reinstall cannot recover deleted bonds, Studio edits or lighting preferences. Never distribute or flash a raw CURRENT.UF2 export. Keep it private because it can contain pairing data. Do not use the archived erase scripts or mix in the old root-level UF2 files.

## Verification record

Both files matched the installation hashes and fresh builds byte for byte. The source snapshot includes the west manifest and build script. The build used Zephyr SDK 0.17.0, west 1.4.0, Python 3.12.3 and protoc 3.21.12. To compare a rebuilt suite, run `python3 -B firmware/releases/v1.0/check.py --folder /path/to/hatsu-suite`. Build paths or toolchain changes may affect the resulting bytes.

On the final pair, Windows showed a healthy USB keyboard and the right-side warning disappeared. The owner confirmed typing, lighting and battery indicators. Sleep and wake were reported working immediately before the right USB change. Repeat an overnight test on the final pair before drawing conclusions about battery life. Current draw, long-term runtime, independent recovery and a full rollback have not been measured or demonstrated. Stock, Enthusiast and receiver builds are outside this baseline.
