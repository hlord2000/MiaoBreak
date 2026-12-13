# AM Hatsu factory baseline

The target is the two typing layers in Angry Miao's 2022 [AM HATSU User Manual, pp. 29–32](https://cdn-www.angrymiao.com/pdf/AMHATSUUserManual%E7%94%A8%E6%88%B7%E4%BD%BF%E7%94%A8%E6%89%8B%E5%86%8C.pdf#page=29) ([PDF mirror](https://device.report/m/3a5683a7f2ed50a3ba6e2c0388fb1607218aa2f4ea2c0b9d349ecd00d9451f5c.pdf#page=29)). The [Hatsu configurator](https://diy.angrymiao.com/keyboard/hatsu/) resolves modifier sides and the meaning of Menu. These are target behaviors. A successful split connection alone does not establish parity.

## Typing layers

Read each row from left to right, with the two halves separated by a gap. The short fourth row sits under X/C and comma/period. Symbols show unshifted US key positions. The host keyboard layout determines characters.

**Base · manual p. 31**

```text
Esc    Q      W      E      R      T          Y      U      I      O      P      \
Tab    A      S      D      F      G          H      J      K      L      ;      '
Fn     Z      X      C      V      B          N      M      ,      .      /      Fn
              Caps   FnSW                                   [      ]
```

**Function · manual p. 32**

```text
F1     F2     F3     F4     F5     F6         F7     F8     F9     F10    F11    F12
1      2      3      4      5      6          7      8      9      0      -      =
Fn     Grave  PrtSc  Ins    Home   End        PgUp   PgDn   Menu   Up     Right  Fn
              Caps   FnSW                                   Left   Down
```

**Thumb clusters · unchanged on both layers**

```text
       LShift  Space                      Enter   Backspace
                    LCtrl   Delete   RGui   RCtrl
               LAlt    ●                 ●     RAlt
```

The two dots (●) are local controls. RGui is the SYS or Code key. The inner Delete and RGui keys sit diagonally above the dots. The [pinned matrix transform](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.dtsi) flattens the thumb positions differently from this physical drawing. Preserve its binding order when changing the [pinned keymap](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/boards/arm/angry_miao_hatsu/angry_miao_hatsu.keymap).

| ZMK positions, zero based | Expected bindings in transform order | Configurator indices |
| --- | --- | --- |
| 40–43 | LShift, Space, Enter, Backspace | 7, 56, 156, 107 |
| 44–47 | LAlt, LCtrl, RCtrl, RAlt | 32, 31, 131, 132 |
| 48–51 | Left ●, Delete, RGui, Right ● | 57, 6, 106, 157 |

Verify these thumb positions physically. The factory diagram and configurator specify the intended keys and their geometry. Neither establishes how a particular PCB revision wires the switches.

## Differences from the pinned port

| Input | Factory behavior | Pinned ZMK revision `54d1139` |
| --- | --- | --- |
| Either Fn | Temporarily invert the current typing layer. Release restores the latched layer. | [Momentary layer](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/src/behaviors/behavior_momentary_layer.c) always activates Function on press and deactivates it on release. This fails when Function is latched. |
| FnSW | Toggle the latched layer on each tap. Start on Base. | Toggle exists. Test interaction with both Fn keys. |
| Fn + comma | Keyboard Menu, usage page 0x07, usage 0x76 (`K_MENU`). | `K_APP` sends Application, 0x65. [ZMK usage definitions](https://github.com/hlord2000/zmk/blob/54d11392081c857930ffbf47518ddb5452b43053/app/include/dt-bindings/zmk/hid_usage.h) distinguish them. |
| ● + Tab, A or S | Tap to select host 1, 2 or 3 respectively. Hold for 3 seconds to pair that host. | Tab cycles forward. A and S fall through to the active typing layer. ● + left Fn cycles backward. |
| ● + P / F11 | Show battery level on the side bar. | Battery indication is mapped to P and Q. Color and timing need comparison. |
| ● + O / F10 | Hold 3 seconds for the OEM factory reset. | An immediate system restart. A ZMK reset cannot restore OEM firmware. |
| Left ● + Esc | Hold 1 second to start the left half or 5 seconds to shut down both halves. | Toggles lighting. |
| Right ● + backslash | Hold 1 second to start the right half. | Toggles lighting while connected. Holding backslash on startup can enter the USB bootloader. |

The port also binds ● + W to restart, ● + E or I to the bootloader and ● + R or U to Bluetooth clearing. These recovery shortcuts need a documented alternative before removal. A stock-like profile should keep maintenance actions away from ordinary taps. Pairing a host must preserve the split bond and unrelated hosts. Do not map an OEM reset gesture to erasing the entire device.

For Fn, track the latched layer separately from held Fn keys. A useful test model is `effective_function = latched_function XOR (held_fn_count > 0)`. The manual defines single-key behavior. Treat the two-Fn overlap rule as an engineering choice pending comparison with a stock board. Test both release orders.

## Lighting and power

The [manual, pp. 29–30](https://device.report/m/3a5683a7f2ed50a3ba6e2c0388fb1607218aa2f4ea2c0b9d349ecd00d9451f5c.pdf#page=29) specifies these cues.

- Base starts with switch lights off. Function lights the associated layer keys. The precise illuminated subset requires comparison with OEM hardware.
- The side bar pulses green during normal operation and standby, goes dark in sleep or power-off, and flows blue-green while charging.
- Battery display progresses through red, orange, light green and green at 25%, 50% and 75%. The diagram overlaps endpoints and gives no exact RGB values.
- The selected Tab/A/S indicator pulses while pairing and flashes rapidly for three seconds on a connection-state change. The OEM reset flashes all keys for three seconds.

True power-on requires a wake path for each half, including the disconnected right half. A central keymap alone cannot implement it. Test wake with a reliable recovery route before enabling deep sleep. Stock debounce, latency, lighting waveforms, idle timers and long-press release behavior are unspecified.

## Evidence and verification

The [manufacturer's keyboard editor bundle](https://diy.angrymiao.com/js/app.a89878eb.js) contains the `HATSU` default profile (module `51b4`) and position table (module `df56`). The editor numbers layers starting at one. In the profile's zero-based data, `key_layer.layer_data[1].layer[153]` is `#00070076` for Menu and index 106 is `#000700E7` for right GUI on both typing layers. The editor stores seven layers. The third contains media bindings on the first six positions and the remaining four repeat Base at the 52 visible keys. The original manual describes two typing layers. Keep any extra layers opt-in. The editor does not prove what firmware shipped on every unit.

### Acceptance checks

Record the results for USB and Bluetooth separately where applicable.

1. Capture key-down and key-up reports for each of the 52 positions on both layers. Check modifier sides and the raw Menu usage. Local controls should emit no standalone host key.
2. Hold left Fn and tap P, then release and tap P again. Expect F11 then P. Repeat with right Fn and Q for F2 then Q. Latch Function with FnSW, repeat both checks with the outcomes reversed, and toggle back. Check Shift + Fn + A for the shifted 2 key. Release modifiers in both orders.
3. Check all six small thumb keys across both sides plus Delete and RGui against the diagram. Verify Space, Shift, Enter and Backspace separately. Test navigation, both brackets and the punctuation immediately beside them.
4. Verify the three host selections and battery indication on both typing layers. Exercise long holds and any destructive reset behavior in a simulator or on a dedicated test device. Confirm no plaintext letter, firmware restart or bond deletion on a brief press.
5. With the pairing fix installed, restart the central and peripheral separately, then together. Check right-hand typing, a cross-half chord and host reconnection after each. Recheck after idle and after returning from battery to USB. Confirm an uninterrupted bond without repeating setup.
