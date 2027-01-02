# Hardware Fact Base — Waveshare ESP32-S3-Touch-AMOLED-2.06

This file records what is known about the board and how it is known. Read it before hardware work;
update it when a validator or measurement changes the picture.

Source tags: **[SCH]** schematic V1.0, **[DS]** datasheet, **[REF]** reference code (BSP, Waveshare
examples, SensorLib/XPowersLib, Rust watch firmwares), **[HW]** validated on this board,
**[?]** unknown / to be tested.

## 1. Pin Map

| GPIO | Function | Notes | RTC GPIO (deep-sleep wake) |
|---|---|---|---|
| 0 | BOOT key | 10k pull-up, active LOW [SCH]; strapping pin (held low at reset: download mode). Read as an input in active mode only (back, `runActiveMode`), never a wake source | yes |
| 1 / 2 / 3 / 17 | SD MOSI(CMD) / SCK / MISO(D0) / CS | 10k pull-ups to VCC3V3 [SCH] | – |
| 4–7 | QSPI SIO0–3 (display) | [SCH][REF] | – |
| 8 | LCD_RESET | [SCH] | yes (can be held) |
| 9 | TP_RESET (touch) | [SCH] | yes (can be held) |
| 10 | PWR key state (SYS_OUT) | BSS138 inverter, 10k pull-up (R11) to VCC3V3, **HIGH while pressed**; the MOSFET conducts while the key is idle, so R11 draws ~0.33 mA all the time [SCH] | **yes** |
| 11 / 12 | QSPI SCLK / LCD_CS | [SCH] | – |
| 13 | LCD_TE | [SCH] | – |
| 14 / 15 | I2C SCL / SDA (shared) | 2.2k pull-ups (R49 / R23) to **VCC3V3**; a line held low would draw ~1.5 mA; BSP: port 1, 400 kHz [SCH][REF] | – |
| 16 / 40 / 41 / 42 / 45 | I2S MCLK / DSDIN / SCLK / ASDOUT / LRCK | [SCH] | – |
| 18 | Vibration motor | NPN low-side, motor supply = ALDO3 [SCH]; **not fitted on this board**: the place marked "motor" is empty (owner, watch opened 2026-11-19) [HW] | – |
| 19 / 20 | USB D− / D+ | native USB-Serial-JTAG [SCH] | – |
| **21** | **QMI8658 INT1** | push-pull when enabled [SCH][DS] | **yes** |
| 38 | Touch INT | [SCH] | **no** (light sleep only) |
| 39 | PCF85063 INT | open-drain [SCH][DS] | **no** (light sleep only) |
| 43 / 44 | UART0 TX / RX | [SCH] | – |
| 46 | Speaker amplifier enable (PA_CTRL) | [SCH] | – |

I2C devices on the shared bus [SCH][REF]: FT3168 touch `0x38`, PCF85063 `0x51`, QMI8658 `0x6B`,
AXP2101 `0x34`, ES8311 codec `0x18` (CE low through R50), ES7210 ADC `0x40` (AD0/AD1 to AGND).
Speaker amplifier NS4150B: CTRL (GPIO46) has a 10k pull-down, so it is off unless driven. The
microphones are biased from ES7210 MICBIAS12.

Not connected to the ESP32 [SCH]: QMI8658 INT2 (test point TP15 only), AXP2101 IRQ (RP5 10k pull-up
to VCC-RTC; official example uses `CONFIG_PMU_INTERRUPT_PIN=-1`), PCF85063 CLKOUT.

## 2. Parts and Power Tree

- MCU: **ESP32-S3R8** (8 MB octal PSRAM in package). No 32 kHz crystal on the ESP32 [SCH].
- Chip revision v0.2 [HW].
- Flash: **GD25Q256, 32 MB** [SCH]; detected at boot as GigaDevice, 32768 KiB, running in DIO mode
  [HW]. The project configures 32 MB (the Waveshare examples use 16 MB). ESP-IDF supports 32-bit
  addressing for the GD25Q256: the area above 16 MB can hold data; executing code from it needs the
  experimental `CONFIG_BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH`, so application partitions stay
  below 16 MB [ESP-IDF docs, SPI flash optional features].
- Board check against the documents (2026-11-04) [HW]: esptool reads ESP32-S3 (QFN56) v0.2 with
  embedded 8 MB PSRAM (AP, 3.3 V) and flash JEDEC ID `0xC8` / `0x4019` (GigaDevice GD25Q256).
  Package markings in photos of both sides: `063A` (PCF85063A, the variant with alarm
  registers), `GigaDevice 25Q256EYIG`, `ESP32-S3 ... R8...`, `7210` (ES7210), `AXP2101`,
  `NS4150B`, `8658` (QMI8658; the marking does not show A or C) and a 40 MHz crystal. The ES8311
  marking was not legible and the FT3168 sits on the display flex. The silkscreen shows no board
  revision. Identity registers read once after power-on (`logChipIds`, touch step):

  | Part | Register | Read | Datasheet / reference |
  |---|---|---|---|
  | ES8311 | 0xFD / 0xFE / 0xFF | `0x83 0x11 0x01` | `0x83 0x11 0x00`: newer chip version |
  | ES7210 | 0x3D / 0x3E / 0x3F | `0x72 0x10 0x04` | `0x72 0x10 0x00`: newer chip version |
  | QMI8658 | 0x00 / 0x01 | `0x05 0x7C` | QMI8658A (section 3) |
  | AXP2101 | REG03 | `0x4A` | `0x4A` (XPowersLib) |
  | FT3168 | 0xA0 / 0xA3 / 0xA6 / 0xA8 | `0x03 0x64 0x02 0x11` | 0xA0 `0x03` = FT3168 (Waveshare `Arduino_FT3x68`); vendor `0x11` FocalTech; 0xA3 `0x64` is shared with the FT6336U in SensorLib's table |

  So the parts match the schematic and the datasheets used, except that both codecs are a
  later chip version than their datasheets (ES8311 rev 10.0, ES7210 rev 21.0), which may bear on
  the ES8311 0x0D result (section 4). The cell is labelled
  `402728 3.7V 400mAh`, but between 4.11 and 4.05 V it behaves like a cell of about 150 mAh
  (battery run R, section 4). The cell itself measures 28.1 × 23.3 × 4.0 mm and was not swollen
  (2026-11-11); the cavity is about 35 × 5 mm, 21 mm wide at the bottom and widening by
  1–2 mm towards the top. Quality cells of this volume
  (for example 402030, 4 × 20 × 30 mm) are rated about 160–200 mAh, so the cell is about what its
  size allows and only the 400 mAh label is wrong. A replacement that fits the cavity, with room
  for its protection board and for swelling, would gain at most a few tens of percent
  (estimate from typical datasheets); the cell is kept.
- AXP2101 PMIC rails [SCH]:

| Rail | Net | Loads | Rule |
|---|---|---|---|
| DCDC1 | VCC3V3 | ESP32 (the flash and the in-package PSRAM through its VDD_SPI, which ESP-IDF switches off in deep sleep), QMI8658, AMOLED VCI/VDDIO, touch, SD card, ES8311 DVDD and PVDD (R51 0R), NS4150B VDD (shut down by the CTRL pull-down R31), pull-ups (I2C, SD, R8 on GPIO0, R9 on CHIP_PU, R11 on GPIO10) | always on |
| ALDO1 | A3V3 | ES8311 AVDD and **all of ES7210** (which sits on the shared I2C bus) | **keep on**: an unpowered ES7210 hangs the I2C bus |
| ALDO2 | — | pull-up of DSI_PWR_EN (AMOLED panel power enable) | **on while the display shows anything**: with ALDO2 off the image goes dark at once [HW] |
| ALDO3 | — | vibration motor | off unless haptics |
| RTCLDO | VCC-RTC | PCF85063 VDD, AXP IRQ pull-up | RTC keeps time while a battery is present, even with the system off |
| others | — | no load found | – |

- The LDOs are fed from VSYS (ALDOIN "must be VSYS" [AXP DS]), not from DCDC1, so the DCDC1
  voltage does not change the current of the ALDO1 loads.

- AXP PWROK → ESP32 CHIP_PU, with R9 10k to VCC3V3; PWROK only pulls low ("outputs low level,
  which will be pulled up" [AXP DS §6.5.4]), so R9 carries no current while the chip runs.
  PWR key → AXP PWRON (short/long press) and GPIO10 [SCH].
- AXP VBACKUP (pin 27, net VBAT2) has only CP9 2.2 µF; no backup cell is fitted [SCH].
- Battery: MX1.25 connector; 10k thermistor RP2 on AXP TS [SCH].

### Mechanical dimensions [HW] (2026-12-20)

Heights by the owner's caliper, measured from the face of the cover glass to the top of the part on the board's back:

| Part | Height (mm) |
|---|---|
| Battery socket (MX1.25) | 9.8 |
| Microphones, the highest parts after the socket | 7.3 |
| USB-C socket | 6.8 |
| Board without parts | 6.2 |

- Screen and board together are about 46.6 × 38.2 mm (photo in a caliper); Waveshare's drawing gives the glass as
  46.8 × 38.1 mm (scaled from the vector drawing). The ring around the glass, up to 50.8 × 42.0 mm, belongs to
  the back shell: the screen part drops into the shell like a lid, and two screws from the back go into brass inserts
  in its plastic frame. The frame's side is 5.20 mm high, with feet that go into the board.
- Places on the board, from the same photo, ±1 mm. The first value is the distance from the 12 o'clock end of the
  glass, the second from its edge on the card slot side:

  | Part | From 12 o'clock | From the card slot edge |
  |---|---|---|
  | Antenna (red chip antenna) | 4–6 | 4–12 |
  | Battery socket with its pins | 4–12.5 | 14–21 |
  | USB-C socket | 19–28 | at the opposite edge |
  | Speaker pads | 39–41 | 2–7 |
  | Microphones | 4–8 and 39–42.5 | 33–37 |
  | Screw holes | 1.4 and 45.4 | 18 |

- 3D scan of the opened watch (2027-01-02), ±0.1 mm, from the middle of the glass; + is towards 12 o'clock and towards the keys. Heights
  are over the bare board, whose back is 6.1 mm from the glass face (the owner's value). All parts: `case/watch_model.py`.

  | Part | Across | Along | Height |
  |---|---|---|---|
  | Battery socket, body / its ends | −3.2–0.9 / −2.2–0.5 | 12.1–16.9 / 10.9–18.4 | 3.6 / 2.8 |
  | Microphones | 14.1–17.0 | 14.0–17.6 and −18.4–−14.8 | 1.1 |
  | Antenna | −12.9–−7.1 | 17.0–19.2 | 1.0 |
  | Highest chips | | | 0.85 |
  | USB-C socket | 12.6–19.0 | −4.9–4.0 | 0.65 |
  | Keys (face at 18.2, glass edge at about 18.9) | 18.2 | 10.05 and −10.95 | 4.2 from the glass face |
  | Plastic frame | −18.4–18.85 | −23.3–22.65 | |

- Glass by the caliper, screen taken out (2027-01-02): 46.45 × 37.6 mm; the scanned edge gives about 46.9 × 38.0.
- The battery plug enters its socket from the card slot side. Seen from the back with the 12 o'clock end to the left
  and the USB-C socket down, minus is the left pin and plus the right one (silkscreen).
- The card slot's opening in the stock case is 18–32 mm along the 50.8 mm edge (Waveshare's drawing).

## 3. Device Notes

### QMI8658A IMU (`0x6B`, SA0 = GND)
Two datasheets were compared: QMI8658**A** Rev A (2022) and QMI8658**C** Rev 0.6 (2021, "advance
information"). **The board has the QMI8658A** [HW, 2026-11-04]: REVISION_ID reads `0x7C`, the
value in the A datasheet text (both register tables say `0x68`, the C text `0x79`), and the
package marking ends in `RB`, the A marking scheme (C: `DA`). The WoM section (C: §9, Table 33, Fig. 10) and the
CTRL2 ODR table are identical in both; codes 1001–1011 are "N/A", which explains why `CTRL2=0x0A`
failed. **They differ on the CTRL9 handshake:**

| | QMI8658A Rev A | QMI8658C Rev 0.6 |
|---|---|---|
| CmdDone bit | STATUSINT `0x2D` bit7 | STATUS1 `0x2F` bit0 |
| Acknowledge | write CTRL9 = `0x00` (CTRL_CMD_ACK) | read STATUS1 |
| INT1 during handshake | raised unless CTRL8.bit7 = 1 | always raised, pulled low by the STATUS1 read |
| CTRL8 | bit7 selects handshake signalling | "Reserved: Not Used" |

The validator saw STATUSINT.bit7 set and completed the handshake by writing CTRL9 = `0x00` [HW],
i.e. the chip behaves at least partly like the A description; SensorLib does the same [REF].
Whether CTRL8.bit7 has any effect on this chip, and whether a STATUS1 read alone also completes the
handshake, is [?]. Both datasheets agree that INT1 is driven during the handshake.

CTRL1 also differs: the C datasheet marks bits 4:1 as reserved, the A datasheet defines bit3 as
INT1_EN and bit4 as INT2_EN. INT1 worked with `CTRL1=0x48` on this board [HW], as the A
datasheet describes. The watch no longer wakes on motion (it samples the accelerometer at
wide intervals instead), so INT1 and WoM are kept here as background only.

The register notes below follow the A datasheet unless marked.

- CTRL1 `0x02`: bit6 ADDR_AI, bit5 BE (big-endian, default 1), bit4 INT2_EN, bit3 INT1_EN,
  bit0 SensorDisable. Enabled INT pins are push-pull, disabled pins are high-Z [DS Table 22, §6].
- CTRL2 `0x03`: bits 6:4 range (000 = ±2 g), bits 3:0 ODR; low-power codes 1100 = 128 Hz,
  **1101 = 21 Hz**, 1110 = 11 Hz, 1111 = 3 Hz, gyro must be off [DS Table 22].
- CTRL8 `0x09` bit7: 0 = the CTRL9 command handshake is also signalled on **INT1**;
  1 = only on STATUSINT.bit7 [DS §5.10].
- CTRL9 `0x0A` protocol: write parameters → write command → wait STATUSINT(0x2D).bit7 CmdDone →
  write `0x00` (ACK) → CmdDone clears. WoM command = `0x08` [DS §5.10, Table 28].
- WoM [DS §12, Table 39, Fig. 25]: CAL1_L `0x0B` = threshold in mg (0 disables WoM);
  CAL1_H `0x0C` bits 7:6 = 00 INT1/initial 0, 10 INT1/initial 1, 01 INT2/initial 0,
  11 INT2/initial 1; bits 5:0 = blanking (samples ignored after enable).
  Sequence: CTRL7 = 0 → CTRL2 → CAL1_L/H → CTRL9 `0x08` handshake → CTRL7.aEN = 1; the pin must be
  enabled in CTRL1.
- **Each WoM event toggles the selected INT line. Reading STATUS1 (`0x2F`) clears bit2 (WoM) and
  returns the line to its initial level** [DS §12.4]. The line is not latched.
- Current at 1.8 V: low-power accel 21 Hz ≈ 42 µA, 11 Hz ≈ 35 µA, 3 Hz ≈ 30 µA; power-down ≈ 6 µA
  [DS Tables 15, 31].
- Reference: SensorLib `configWakeOnMotion()` encodes CAL1_H the same way; its default pin is INT2,
  which is not routed on this board [REF].

Validated on this board [HW] (validator in `archive/wom-validator/`, tag `wom-validator`):
- Communication at `0x6B` works.
- Accel-only normal output is valid at 125, 62.5 and 31.25 Hz (±2 g, gyro off). 31.25 Hz is the
  lowest normal ODR tested, not a proven minimum.
- `STATUS0.aDA` stays clear even while valid samples are available; do not gate reads on it.
- Low-power 21 Hz WoM works with `CTRL1=0x48`, `CTRL2=0x0D`, `CAL1_L=100` (mg), `CAL1_H=0x08`
  (INT1, initial LOW, blanking 8). `CTRL2=0x0A` was invalid and caused continuous false WoM events.
- Stationary: quiet. Intentional wrist motion: `STATUS1.WoM` with INT1/GPIO21 high.
- Reading STATUS1 acknowledges a genuine event and returns GPIO21 low.
- One movement can cause a finite burst of further genuine events for several seconds.
- After an acknowledged event, INT1 may reassert high while STATUS1 shows no event, then clear by
  itself (`INT1_TOGGLE_EDGE_CASE`). Do not count it as motion from the GPIO level alone.
  Possible explanations from the datasheet (not yet tested): the toggle semantics above, or the CTRL9
  handshake on INT1 while CTRL8.bit7 = 0.
- Before deep sleep, require INT1 stably low and use STATUS1.WoM to tell real events from this case.
- Deep-sleep wake via GPIO21 (EXT1) **works** [HW, 2026-11-23, `configs/womwake`]: WoM armed as
  above but with CAL1_L = 2 mg, GPIO21 left out of the sleep isolation (no pull) and added to the
  PWR key's EXT1 mask (ANY_HIGH); 2 s after the sleep entry the ESP32 woke with cause EXT1
  (`causes=0x8`), INT1 high and STATUS1.WoM set, on a desk. After the STATUS1 read the watch slept
  again with INT1 low.
- Wakes per threshold [HW, 2026-11-23, run 2, 5 min each, the owner's working desk with an arm
  touching it now and then; a stage ends after 100 wakes]: 2 mg 100 wakes in about 1:45 min, 4 mg
  100 in about 2:45, 8 mg 54, 16 mg 1, 32 mg 6, 64 mg 2; every wake had STATUS1.WoM set. From 16 mg
  a desk in use wakes the CPU less than once a minute.
- **INT1 can stay HIGH for minutes** [HW, same run]: before each sleep the validator reads STATUS1
  for up to 1 s while INT1 is high, and sleeps 1 s without the GPIO21 wake when it stays high.
  That happened 4, 45, 82, 0, 44 and 97 times in the six stages, so at 64 mg INT1 was high for more
  than half of the 5 min, and the watch was blind to motion meanwhile. The datasheet says a STATUS1
  read returns the line to its initial level [DS §12.4]; the counts look rather like a line that
  toggles at each event and waits for the next one, when events are rare. In the first run the
  CTRL9 handshake also left INT1 high at each arming (the acknowledgement now waits for CmdDone
  to clear). Open question 10, answered below.
- **INT1 in WoM mode only toggles; a STATUS1 read does not reset it** [HW, 2026-11-23, trace
  "m 0 64 65" of `configs/womwake`, taps on the desk]: STATUS1 read `0x04` (WoM) and INT1 stayed
  HIGH; with the ESP32's internal pull-down it still read 1, so the QMI8658 drives it. The line
  changed only at the next event (e.g. 1 → 0 at 44059 ms, 0 → 1 at 44419 ms) and stayed LOW for 14 s
  after the last tap. This contradicts DS §12.4 ("Reading STATUS1 … will reset the chosen interrupt
  line … to the WoM Interrupt initial value") and explains the long HIGH phases at 32 and 64 mg:
  with rare events the line waits HIGH for the next one. The CTRL9 handshake is not the cause: with
  CTRL8.bit7 = 0, INT1 rose at CmdDone and fell when CmdDone cleared after the ACK (3 ms). A
  STATUS1.WoM bit can also be set without a visible INT1 change (two events within one poll, or the
  first samples after enabling).
- Consequence: a level wake (EXT1, ANY_HIGH) on INT1 misses every other event. The wake has to be
  armed on the level opposite to INT1's level at the sleep entry: EXT0 on GPIO21 (one pin, level
  chosen per sleep), the PWR key staying on EXT1.
- With that wake [HW, 2026-11-23, run 3, 2 min per threshold; the owner left the desk from 18:41,
  no sound]: 2 mg and 4 mg 100 wakes each (about half of the sleeps with INT1 HIGH, all woken,
  cause EXT0), 8 mg 31, 16 mg 3 (two before 18:41, one in the quiet part), **32 mg and 64 mg none**.
  On a desk left alone the false wakes stop at 32 mg; run 2's wakes at 32 and 64 mg came from a desk
  in use (an arm on it, perhaps a video's bass from the speakers).
- **WoM outlives ESP32 resets and stops the data output** [HW, 2026-11-23]: the QMI8658 keeps its
  registers while the ESP32 resets (its supply stays on), so a WoM left set by the validator froze
  every later accelerometer reading (the first run of the guided test "raise": 12006 identical
  samples) until the chip left WoM. Leaving it as DS §12.6 says works: CTRL7 = 0, CTRL1 = `0x40`
  (the oscillator on for the command, 15 ms), CAL1_L = 0, the CTRL9 WoM command, then power-down
  (`Motion::endWakeOnMotion`). The watch now does that once after each reset (not after a
  deep-sleep wake), and the validator at its end and at a PWR wake. Checked: WoM left armed gave
  one distinct value in 78 samples; after flashing (a reset) 44 distinct values in 79.
- A soft reset (RESET `0x60` = `0xB0`, the result register `0x4D` read `0x80`) is not a substitute:
  at the chip's next power-up CTRL1 went back to its default `0x20` (no address auto-increment),
  although `0x40` had just been written, so the first stream read one register three times
  (x = y = z, varying); the second power-up was fine. Not used.

No-Motion engine (DS §9; trace "q", `Motion::traceNoMotion`, development build) [HW, 2026-12-15, on the desk]:
- Configured as DS §9.4 says (sensors off, CAL registers, two CTRL9 `0x0E` commands with CAL4_H 1 and 2,
  MOTION_MODE_CTRL `0xF0`: No-Motion on X, Y and Z with AND logic), CTRL8 `0xC4` (handshake on STATUSINT,
  motion events on INT1, No-Motion on), CTRL1 `0x48`, then CTRL7.aEN. SensorLib does the same [REF].
- **It works in low-power mode (CTRL2 `0x0D`, 21 Hz)**: the DS does not say so; the data registers update too.
- **INT1 pulses, it is not a level**: while the watch is still INT1 goes HIGH for about 14 ms at every sample
  (period about 44 ms, "synced to the DRDY"); STATUS1 bit6 stays set meanwhile (reading it does not clear
  it). The first pulse came 0.37 s after the start with a window of 6 samples, 0.64 s with 12.
- Threshold byte: the DS gives 1/32 g per step (unsigned, 5 fraction bits); SensorLib writes
  round(mg / 31.25) << 3, i.e. eight times the DS value [REF]. On the desk (sample-to-sample noise about
  5-8 mg) byte `0x01` gave steady No-Motion and `0x00` none, which fits the DS (31 mg) better than
  SensorLib (4 mg).
- **Worn, with movement** [HW, 2026-12-17, guided test `nomotion`, `test-logs/nomotion-20261217-120233.log`,
  byte `0x02` (62.5 mg), window 6, 136 s]: a still run began inside the medium cone (25 degrees) in 7 of 9
  looks, 2.0-2.8 s after the prompt, and lasted 0.6-3.3 s. Of the other two, one began at 27 degrees (inside
  the high cone, 30), and in the other (walking) the watch never came within 73 degrees of the look axis,
  so no detector could have found it. Walking on the spot gave short still runs (0.2-0.6 s) only at the
  bottom of the swing (about 90 degrees), and no onset in the cone; the arm hanging, standing and the desk
  none in the cone either. One false look: turning the wrist slowly paused 3.3 s at 19 degrees. 32 still
  runs began in the 136 s, so a design that wakes at each one must sleep again quickly outside the cone.
- **EXT0 wakes on the 14 ms pulses** [HW, 2026-12-17, on the desk, host command "s 20", development
  build]: the engine armed as above, the ESP32 in deep sleep with EXT0 on GPIO21 HIGH beside the PWR key.
  The first wake came 0.57 s after the start, then one every 0.27-0.30 s (the boot of about 0.25 s
  and 44 ms of app time; the pulses come every 44 ms, so a still watch wakes as soon as it sleeps):
  71 wakes in 20.6 s, each with STATUS1 bit6 set, INT1 read HIGH at a third of them. The TRM gives no
  minimum width for EXT0 (EXT1: three slow-clock cycles, about 22 µs).
- **Worn, from deep sleep** [HW, 2026-12-17, guided test `nomosleep`, `test-logs/nomosleep-20261217-122826.log`,
  USB unplugged]: 73 wakes in 68 s, all with STATUS1 bit6, 0.27-0.30 s apart while still. All three looks
  woke inside the medium cone (1-8 degrees walking, 18 seated), the first such wake 1.9-3.2 s after the
  prompt, as in the trace. Walking 15 s: six wakes at about 44 degrees in its first 2 s (standing up),
  then one; no wake inside the cone outside the looks (those at the start of "lower" are the look's hold).
  The slow wrist turn did not reach the cone this time. **A still watch wakes every 0.3 s, so the ESP32 is
  awake about 85 % of the time**: the engine must not stay armed while the watch rests outside the cone.
- **USB with wakes every 0.3 s** [HW, 2026-12-17]: the host's port (1-9) gave up after about 40 wakes
  ("device not accepting address", error -71) and saw no device again until the cable went to another
  port. Validators with fast wake cycles run without USB and print at the next PWR wake.
- Open: current at 21 Hz with the engine (DS: low-power accel 21 Hz about 42 µA, engine not stated).

Raise to wake in the product (`main/RaiseWake.*`) [HW, 2026-12-13]:
- Since 2026-12-17 the product uses the No-Motion engine after each motion wake, without a back-off
  (`docs/power.md`); the entries below are about the earlier window with its back-off.
- **First day worn with No-Motion** [HW, 2026-12-17, release build of 85627b7, medium, event log
  `test-logs/events-20261217-170552.log`]: worn 13:48-15:08 (80 min), PWR pressed at each look, 13 times.
  The window table was lost: the watch lay on the desk and powered off for no motion at 16:18 (RTC memory),
  so only the always-on end counters remain. 4 of the 13 periods ended by PWR had no look at all (misses);
  the other 9 had 1-5 looks, which does not tell whether the face was lit at the press. 4049 motion and
  still wakes in about 78 min of always-on: **about 0.9 wakes a second while worn** (the earlier window
  design: 10-200 an hour). On the desk afterwards 4 wakes in 71 min. Battery 100 % to 98 % in the 80 min,
  no meter reading.
- **Second evening worn with No-Motion** [HW, 2026-12-17, release build of 748c7b8, medium, event log
  `test-logs/events-20261217-194710.log`]: worn 18:41-19:47 (66 min), 7 PWR presses at looks: **6 lit by a
  look** (the still wake 0-2 s before the press, 6-19 degrees), 1 miss. The miss (19:01:52) was a look
  lying down: still wakes came 1 and 2 s before the press, at 85 and 83 degrees to the look axis, so the
  engine saw the still wrist and the fixed cone (relative to gravity) rejected it; the owner does not need
  Raise lying down. 19 more looks without a press: the owner pressed at every look, so these lit the face
  without one (about 400 s of 21 s timeouts, about 10 % of the time worn); six of them 18:42-18:45, about
  22 s apart (display timeout plus one still wake): a wrist that stays still in the cone lights the face
  again after each timeout. The owner judged Raise to work and closed the motion measurements here. About 2330 motion and still wakes in the 66 min,
  **about 0.6 a second**; battery 100 % to 99 %, no meter reading.
- WoM at 32 mg (medium) with the EXT0 wake above, the panel in deep standby (dark mode) or showing
  the always-on face: motion wakes came, a window without a look slept again after about 1.6 s of
  app time, the minute wakes went on (about 270 ms of app time), and dark mode on the desk had no
  wake in 2.5 min. The owner tried looks on the wrist (no count taken) and found it working well.
- **On the wrist the back-off makes Raise blind** [HW, 2026-12-15, `test-logs/events-20261215-141726.log`,
  release build, medium, about 2 h worn, mostly walking outdoors, mostly dark mode (the always-on face on
  near the end)]: 160 windows, 1 look. 143 of them began within
  about 1 s of their rest's end (window ends 2-3 s apart beyond the rest), so at 32 mg the worn watch, walking,
  moves enough at almost any moment and the rest stays at 60 s: motion is noticed only in about 1.6 s of every
  62 s. All nine PWR presses after a raise (the owner looked, saw no change, pressed) fell into a rest.
  The detector itself was not the limit: the windows came at random attitudes (nearest angle mostly
  30-110 degrees), not during looks.
- The boot hides the raise: simulated on the three recordings of the guided test "raise" (21 Hz WoM
  samples, the detector starting 350 ms after the event, no back-off), 7 of 11, 6 of 12 and 8 of 12
  looks were found when the detector had to see the arm outside the cone itself, and 11 of 11, 11
  of 12 and 12 of 12 with the motion wake counted as the movement. With the back-off of 2 to 60 s:
  9 in each, the ESP32 awake 13 to 16 % of that time of nearly constant movement; with 0.5 to 4 s
  10, 11 and 11, awake 26 to 27 %.
- Currents by the meter: dark mode 1.4 mA between wakes (section "Battery current measured with a meter"). Open:
  always-on with Raise on against off, and the average while worn.

Motion check (M6, `main/Motion.*`) [HW, 2026-11-12]:
- One reading: CTRL1 = `0x40` (oscillator on, address auto-increment, little-endian, INT pins
  high-Z), 15 ms for the system turn-on time t0, CTRL2 = `0x06` (±2 g, 112 Hz from the internal
  oscillator), CTRL7 = `0x01`. Power-down keeps the output registers [DS Table 31], so a new
  sample is recognised by the sample time stamp (`0x30`–`0x32`) advancing, not by the data. The
  first new sample came 11 ms after CTRL7 (21 ms on the first reading after power-on), as
  t2 ≈ 3 ms plus one sample period predicts. Three samples are dropped (t5 = 3/ODR) and eight
  averaged; then CTRL7 = 0 and CTRL1 = `0x41` (power-down). The watch is awake 109 ms longer
  per reading; one reading every 10 min adds under 0.01 mA on average (estimate).
- Measurement (`configs/motionlog`, one reading per always-on minute, `tools/guided_test.py
  motion` steps): **on a desk** 31 readings over 30 min stayed within 3 mg on every axis; the
  eight samples of one reading spread by 5–12 mg. **On the wrist** for 65 min (sitting, typing,
  walking, a while with the arm still) two readings one minute apart differed by as little as
  2 mg, but **readings 10 min apart always differed by at least 21 mg** on their largest axis.
- Product rule: every 10 min (`CONFIG_WATCH_MOTION_CHECK_MIN`) one reading is compared with the
  previous one; a change of more than **10 mg** on any axis counts as motion. After 30 min
  (`CONFIG_WATCH_MOTION_OFF_MIN`, three checks) without motion the watch powers off. A failed
  reading counts as no motion, so a broken sensor cannot keep the watch out of off mode.
- Validated with `configs/motionquick` (a check every minute, power-off after 3 min;
  `tools/guided_test.py motioncheck` and `motionhand`): on the desk the changes were 1 mg and
  the watch powered off after the third check; held in the hand the changes were 361 and 539 mg,
  each resetting the count, and back on the desk it powered off three checks later. A PWR wake
  takes a new reference.

Axes against the screen and active-mode streaming (spirit level, alidade; 2026-11-21):
- The sensor's axes [inferred, not yet tested on purpose]: lying face up on the desk every
  logged reading was z ≈ -1047 mg (`test-logs/`, motion runs), so +Z points into the screen.
  Another project for this board moves a ball with `vel_x -= ay` ("tilt right = ball right") and
  `vel_y += ax` (waveshare-watch-rs-infinition, `src/apps/maze.rs`) [REF], which fits +Y towards
  the right edge and +X towards the top edge (right-handed with +Z into the screen). The firmware
  uses that (`main/Tilt.*`); the guided check is still open: raise the right edge, the level's
  roll must grow positive and its bubble move right; raise the top edge, the pitch positive.
- The scale reads about 4.7 % high (1047 mg for 1 g); the angles come from ratios of the axes
  and do not depend on it.
- Streaming: CTRL2 = `0x07` (±2 g, ODR code 0111, 62.5 Hz nominal, about 56 Hz from the internal
  oscillator; 62.5 Hz was valid output on the validator), the newest sample read from AX_L
  `0x35` 25 times a second by the LVGL task (the I2C driver serialises it with the touch reads),
  then power-down as after a motion check. It runs only while the level or an alidade mode shows
  (`Motion::setStreaming`). A reset while it runs leaves it on until the next always-on motion
  check powers it down (at most 10 min) [?: the current while streaming is not measured].

### PCF85063A RTC (`0x51`)
- INT is open-drain [DS Table 3]; on this board it goes to GPIO39 (no deep-sleep wake).
- Control_1 `0x00` bit0 CAP_SEL: 0 = 7 pF, 1 = 12.5 pF. The Waveshare component writes `0x01`
  (12.5 pF); the correct value for Y1 + C22/C23 is [?] → compare drift over several days (the
  watch currently runs with the reset value, 7 pF).
- Control_2 `0x01`: AIE(7) AF(6) MI(5) HMI(4) TF(3) COF[2:0]. Flags clear by writing 0.
  **CLKOUT runs at 32.768 kHz from power-on (COF = 000); disable with COF = 111** [DS §7.2.2.4].
  The Waveshare component never disables it, and `enable_alarm` rewrites the whole register [REF].
- Timer mode `0x11`: when unused, keep TCF = 1/60 Hz for lowest power [DS].
- Supply current ≈ 220 nA typical with CLKOUT off [DS Table 40].
- Time access [DS §7.4]: seconds through years must be read or written in one I2C access (the
  counters are frozen during it, for at most 1 s). Seconds bit7 is the OS flag: set while the
  oscillator is stopped or starting after power-on, cleared only by writing the seconds.
- Setting to the exact second [DS §7.2.1.2]: STOP = 1 holds the prescaler in reset; after the
  time is written and STOP is cleared, the first increment follows 0.507 8 s later.
- Accessed through a small custom class (`main/Rtc.*`): the Waveshare component writes Control_1
  (CAP_SEL 12.5 pF) and Offset on every init, masks the OS flag when reading, sets the time
  without STOP and uses a 1 s I2C timeout. The class keeps the time in UTC, 24-hour mode.

Validated on this board [HW] (guided test `rtc`, 2026-10-31):
- First read: Control_1 `0x00` (CAP_SEL 7 pF, running), Offset `0x00` (the reset values), OS = 1
  and the time 2000-01-03 20:07:21, i.e. counting since a power-on reset about 2 days 20 h earlier
  and never set.
- Set with STOP from the host clock (sent at the host's second + 0.48 s); OS then reads 0.
- After 72 s in off mode the RTC read OS = 0 and 0.10 s behind the host timestamp, which then
  still included up to 0.1 s of host read latency (since fixed in `tools/guided_test.py`). The
  PCF85063 keeps time while the AXP2101 is off, as expected from RTCLDO.
- Drift and the right CAP_SEL: repeat the guided test `clock` over hours and days; each RTC line
  in its log carries the RTC − host difference. First two readings after the reader fix, 14.5 min
  apart: −0.128 s → −0.164 s, i.e. about −40 ppm (3.5 s/day slow), on a desk at room
  temperature. Two more readings (`clock`, `display`) over 33 min in all: **−41.8 ± 0.2 ppm**
  (3.6 s/day slow), residuals under 0.5 ms. A higher load capacitance (CAP_SEL 12.5 pF) would slow
  it further, so CAP_SEL stays 7 pF and the Offset register corrects the rate: −41.8 / 4.34 ≈ −10
  in MODE 0 (`0x76`; a slow clock takes a negative value, datasheet Figure 11), leaving about
  +1.6 ppm. MODE 0 corrects once every two hours, one pulse per minute in minutes 00 to 09 of
  that hour (about 31 ms each, 0.31 s in all; datasheet Table 13), so the check needs readings
  several hours apart. Offset `0x76` was written at 18:11 UTC; one hour later the readings still
  followed −42 ppm, as expected before the first correction cycle.

### AXP2101 PMIC (`0x34`)
- **The BSP never initialises the AXP2101**; rails are at their eFuse defaults unless configured [REF].
- Rail enables: REG80 (DCDC1–4, bits 0–3), REG90 (ALDO1–4 bits 0–3, BLDO1/2 bits 4/5, CPUSLDO bit6,
  DLDO1 bit7). Defaults come from eFuse → read them back. Always read-modify-write [DS §6.13].
- PWRON timing REG27: long-press power-off default 6 s. IRQ enable 40h–42h, status 48h–4Ah
  (write 1 to clear). PWRON short press = REG49 bit3 [DS].
- Battery %: REGA4. VBAT: REG34[5:0] + REG35. ADC channel enable: REG30. Software power-off: REG10 bit0.
- The 14-bit ADC measures only VBAT, VBUS, VSYS, TS and die temperature; **there is no battery
  current measurement** [DS §6.10]. On-board power data is therefore indirect (see docs/power.md).
- Quiescent current ≈ 40 µA [DS Table 5-5], specified only with no VBUS, the BATFET disabled and
  only RTCLDO on, i.e. the off state. The current with DCDC1 and an LDO on is not given.
- Sleep mode (REG26 bit0) only records REG80/90/91 and restores them on wakeup; the datasheet
  names no lower internal current for it [DS §6.5.4.4]. Wakeup (bit1) restores the rails and,
  with REG26 bit3 set (power-on value here, `0x08`), pulls PWROK low, which resets the ESP32.
  Setting only bit0 before deep sleep and clearing it at each wake (battery run T) made no
  difference to the drain, so the firmware does not use it.
- Charger at power-on [HW, 2026-11-10]: REG61–64 = `0x05 0x08 0x15 0x03`: 125 mA precharge,
  200 mA constant current, termination on at 125 mA, 4.2 V. That suits a 400 mAh cell, not this
  one (about 100–150 mAh in use, at most about 220–300 mAh for its size): 200 mA is above 1C, and
  125 mA ends the constant-voltage phase early, so charging stopped with the cell resting at
  about 4.10–4.11 V. The firmware now writes 25 mA precharge, 100 mA constant current and 25 mA
  termination (`0x01 0x04 0x11`) at every power-on and PWR wake (`Axp2101::setChargeCurrents`).
  The values read back, and after a USB re-plug the charger restarted in constant current. A
  lower termination gains only a few percent; 0 mA or termination off would hold the cell at
  4.2 V indefinitely, which ages it. After a full charge with the new setting the cell rested at
  about 4.155 V one hour after unplugging, against 4.10–4.11 V before (run U); the capacity
  itself is still open (question 8).
- Backup charger (REG18 bit2, reset 0): a linear charger of 100 µA into VBACKUP, termination set by
  REG6A [DS §6.12.2]. LilyGo lists deep-sleep currents with "backup power" on and off: 530 / 460 µA
  (T-Watch S3) and 1.1 mA / 840 µA (T-Watch Ultra), and switches it off before sleep [REF]. On this
  board it is off: REG18 = 0x0A (gauge and cell charger on, backup charger and watchdog off),
  REG6A = 0x03 [HW, 2026-11-10]. The firmware only changes bit3 (gauge), read-modify-write.
- Power-on sources from the off state [DS §6.5.4.2]: PWRON key longer than ONLEVEL, and, only if
  enabled "by customization" (factory eFuse, not a register), VBUS or VBAT rising, IRQ pin low
  for more than 16 ms, or the battery charged above 3.3 V. On this board the IRQ pin has only its
  pull-up (net label EXIO5/AXP_IRQ, not routed) and the PCF85063 INT goes only to GPIO39 [SCH],
  so an RTC alarm cannot power the board on.
- Accessed through a small custom class (`main/Axp2101.*`). XPowersLib was reviewed as a reference
  but not added: only a few registers are needed, and a custom class keeps the register meaning
  visible and the I2C timeout short (50 ms).

Power-on defaults read on this board [HW] (eFuse values; nothing was written except IRQ clears):

| Register | Value | Meaning |
|---|---|---|
| REG80 / REG82 | `0x0F` / 3300 mV | DCDC1–4 on, DCDC1 = 3.3 V |
| REG90 / REG91 | `0xFF` / `0x01` | **all LDOs on**: ALDO1–4, BLDO1–2, CPUSLDO, DLDO1, DLDO2 |
| REG92–95 | 3.3 / 3.3 / 3.0 / 1.8 V | ALDO1 / ALDO2 / ALDO3 (motor) / ALDO4 |
| REG27 | `0x14` | long-press IRQ 1.5 s, power off 6 s, power on 128 ms |
| REG30 | `0x03` | ADC: VBAT and TS channels on |
| REG10 | `0x34` | bit5: a rail switched off is discharged (so DSI_PWR_EN is held low through R10 while ALDO2 is off); bit2: holding PWRON 16 s shuts the PMIC enable |
| REG50 | `0x12` | TS pin is a fixed input that does not affect the charger; TS current source off (50 µA when on) |
| REG41 | `0xFC` | VBUS/battery insert/remove and PWRON short/long press IRQs enabled |
| REG26 | `0x08` | sleep/wakeup at reset value |
| REG81 | `0x00` | DCDC1 automatic PWM/PFM (no forced PWM) |
| REG20 | `0x04` / `0x01` | power-on source: VBUS insert / PWRON key |

With USB connected: STATUS1 `0x38` (VBUS good, battery present), charging CC then CV, battery
3.87–4.20 V. ALDO3 (motor supply) and the unused rails are on by default; switching them off is
part of the sleep preparation (M2).

PWR key [HW]:
- GPIO10 reads 0 while idle and 1 while the key is pressed (schematic polarity confirmed).
- EXT1 `ANY_HIGH` on GPIO10 wakes the ESP32 from deep sleep reliably (causes bit EXT1,
  `esp_sleep_get_ext1_wakeup_status()` bit 10). RTC memory survives the sleep.
- The press that wakes the chip also sets the AXP short-press flag (REG49 bit3); so does a
  160 ms press while the chip is awake, seen at the same time as GPIO10 going high.
- Holding the key about 6 s powers the whole board off (AXP OFFLEVEL); a short press powers it on
  again with RTC memory cleared and REG20 = `0x01`.
- REG49 bit1 (PWRON falling edge) is set when a press starts, bit0 when it ends; both latch
  although their IRQs are disabled. After a PWR wake REG49 reads short, long (key held 1.5 s)
  and press start set [HW, 2026-11-16]. The AXP2101 debounces: a press caught on GPIO10 within
  20 ms may not have set bit1 yet.
- REG24 VOFF (VSYS power-off level, bits 2:0, 2.6-3.3 V in 0.1 V steps, reset at POR to an eFuse
  value [DS §6.5.4.3, §6.13.2.22]) read `0x00` = 2.6 V on this board; the firmware writes 3.0 V
  (`0x04`) at each active start [HW, 2026-11-21].

Second board without the PWR key pull-up [HW, 2026-11-15/16] (PCB rev
not printed; battery replaced by a Sertec 402030 3.7 V 200 mAh cell with BMS):
- Symptom: PWR neither ended active mode nor woke the watch from always-on; the AXP2101 still
  saw the key (power-on and the 6 s power-off by the key worked, event log "PMU on by PWR key").
- In ROM download mode GPIO_IN_REG bit 10 stayed 0 through presses (IO_MUX GPIO10 `0xa00`:
  input enabled, no internal pull); BOOT on GPIO0 went 1 → 0 → 1 as expected. With the internal
  pull-up written on (IO_MUX bit 8, `0xb00`) GPIO10 went 1 for each press: T1 (BSS138, marking
  "J1", next to the PWR key) and R16 work, the pull-up R11 (10K to VCC3V3 on SYS_OUT) does not.
  The photo shows an empty two-pad footprint straight above T1's drain pin, the likely R11 place
  (not checked with a meter).
- Firmware workaround (`runActiveMode`, `powerKeyMissed`, `Settings::PowerKeyPullUp`): from the
  second second of active mode the AXP2101 key flags are read every 200 ms; a press start there
  while GPIO10 is low (read after the AXP2101) switches the internal pull-up on, saves the
  setting and ends active mode as a PWR press. `DeepSleep::enter` then enables the RTC pull-up,
  which ESP-IDF holds through deep sleep without the RTC_PERIPH domain. A board with R11 never
  takes this path: its press ends active mode on GPIO10 first, and the internal pull-up stays off
  (on it, the idle MOSFET would draw about 73 µA through the internal pull-up; an estimate from
  its nominal 45 kΩ).
- Verified on the second board with the development build: the first press after the flash took
  the AXP2101 path ("internal pull-up on"); later presses ended active mode on GPIO10, also after
  a reset that cleared RTC memory (the setting is in NVS); a PWR press woke it from always-on
  after three minute wakes (boot #5, causes EXT1, no fallback sleeps). On the first board (with
  R11) the same build never took the AXP2101 path: every press ended active mode on GPIO10 and
  woke it from always-on, also a wake press held 2–3 s (REG49 short, long and press start set at
  boot) after which the watch stayed in active mode for 21 s on USB until the next press.
- A serial logger that lowers DTR while RTS is still high resets the chip (`rst:0x15`
  USB_UART_CHIP_RESET) each time the port returns after a sleep; keep pyserial's defaults, as
  `tools/read_events.py` does.

Off mode [HW] (guided test `off`, 2026-10-31; `main/Axp2101.*`):
- Writing REG10 bit0 powers the board off: the USB connection drops within 40 ms of the last log
  line. A PWR press powers it on again with REG20 = `0x01` (PWR key) and REG21 = `0x02`
  (software power-off), RTC memory cleared; the sleep preparation then runs again (6/6).
- REG27 ONLEVEL set to 512 ms (`0x14` → `0x15`) is still `0x15` after each off/on cycle, as the
  datasheet's POR reset type says; it returns to the eFuse value only after a power-on reset
  (battery removed). Three brief taps left the watch off; a press of about 1 s powered it on.
- With USB plugged in the watch stayed off for 5 min after the power-off: VBUS that is already
  present does not power it on (only a VBUS insert does, REG20 `0x04`).
- Logging starts about 0.8 s after the ESP32 boots, as after a deep-sleep wake; the press itself
  must last at least 512 ms first.
- On the wrist (2026-11-14, release build, on battery) the watch powered off after the motion
  auto-off; two PWR presses of "about 1 s" (not timed) within 30 s did not power it on, a USB
  plug did. A repeat by the tester (always-on off, then presses of about 2 s right after the
  power-off, 1–2 s after and 30 s after) powered it on every time, so the presses were most
  likely shorter than 512 ms. Each boot now logs REG20 and REG21 in the event log
  (`tools/read_events.py`: "PMU on by PWR key / VBUS insert, last off by ..."), so that a case
  like this can be told apart afterwards.
- Clock rate: each setup portal save that sets the time first measures the clock's error against
  the browser's time at a clock tick (`Rtc::measureErrorMs`); after at least two days since the
  last set it adds the error's ppm / 4.34 to the Offset register (MODE 0, kept as a setting) and
  ignores errors above 100 ppm (a time set some other way). Not yet observed over days.
- Battery limit (2026-11-13, a test build with the limit at 100 % and 4.5 V, on battery): the end
  of active mode powered the watch off instead of starting always-on, and an always-on minute
  wake after USB was unplugged powered it off within a minute. A press of about 1 s powered it on
  again; the face appears 2–3 s after the press.
- The battery charges in the off state: after the cell was discharged to 80 % with the display on
  (`configs/drain`), 5.3 min off with USB plugged in raised the gauge from 80 to 85 % (about
  20 mAh, roughly 0.2 A on average; an estimate), and the charger read constant current at the
  next power-on.

### Display (CO5300 AMOLED, 410 × 502, QSPI)
- The BSP drives it with the `esp_lcd_sh8601` driver: RGB565, x-gap 22, QSPI 40 MHz; it offers
  display on/off (0x29/0x28) and brightness (0x51) only. `bsp_display_start()` always resets the panel [REF].
- QSPI clock: the CO5300 needs a write clock cycle of at least 20 ns, so at most 50 MHz, and 100 ns
  for reads [DS V0.01 §6.4]. The ESP32-S3's SPI clock divides the 80 MHz APB clock, so 40 MHz is
  the fastest clock within the datasheet; 80 MHz is 1.6 times over it. Another project runs 80 MHz
  on two boards (a full frame 12.6 ms instead of 22.8 ms; chipguyhere, research notes 2026-11-20);
  not used here (2026-11-21): out of the datasheet, for smoother swipes only, no battery gain.
- CO5300 commands: 0x28 display off, 0x10 sleep in, 0x11 sleep out (wait 120 ms; must precede 0x29),
  0x39 idle mode, 0x4F deep standby, 0x51 brightness [REF].
- Mirroring, MADCTL (0x36): the datasheet (V0.01, §7.5.29) gives MY = bit 7 (rows bottom to top) and
  MX = bit 6 (columns right to left) [DS]; Waveshare's Arduino CO5300 driver flips with 0x02 and
  0x05 and a column offset of 0 when flipped, and `esp_lcd_sh8601` calls MY unsupported [REF].
  Guided test `mirror` (2026-11-18, test-logs/mirror-20261118-191031.log) [HW]: 0x40 mirrors
  left-right, 0x80 top-bottom, 0xC0 turns the picture around; with the column gap kept at 22
  nothing is cut (the GRAM has 22 columns on each side, 454 in all), a gap of 0 cuts an edge.
  0x02 also mirrors left-right (not in the datasheet), 0x05 changes nothing. The firmware uses
  0x40/0x80 (Settings::Mirror, `Display`) and mirrors the touch points to match
  (`esp_lcd_touch_set_mirror_x/y`); the always-on wakes keep the register, as the panel is not
  reset between them.
- CO5300 datasheet currents [DS §6, p.103]: Sleep In ≈ 85–110 µA (VDDI) + 25 µA (VCI); deep
  standby ≈ 2 µA + 1 µA. **No figures are given for normal, idle or partial display**, so the
  always-on panel current must come from a battery run.
- Idle mode (0x39) reduces colours to 8, set by the MSB of R, G and B; 0x38 leaves it. Partial mode
  (0x12) shows only the window set by 0x30/0x31; 0x13 returns to normal mode [DS §7.5]. AMOLED
  current grows with lit pixels and brightness.
- The panel refreshes itself from its GRAM. Whether the image is kept while the ESP32 deep-sleeps
  with the panel powered is [?] (needed for always-on). The QSPI pins (GPIO4–7, 11, 12) are digital
  pads; on the ESP32-S3 they can keep their level through deep sleep with `gpio_hold_en()` plus
  `gpio_deep_sleep_hold_en()` (CS must stay high) [ESP-IDF `gpio.h`].
- Reference: the infinition Rust firmware estimates its always-on mode (HH:MM at ~10 % brightness
  on black, CPU awake between minute updates) at ~8 mA; this is an estimate, not a measurement [REF].

Visible area [HW] (2026-11-13, a temporary drag-and-mark test overlay):
- Not published: Waveshare's drawings give only the case (50.8 × 42 mm) and the back pocket
  (R4.5); panel vendors give the active area, 33.09 × 40.51 mm at 80.7 µm pitch, but no corner
  radius. A related 1.96" 410 × 502 CO5300 panel (Osptek AM196Q410502LK) draws rounded active-area
  corners without a value (about 80 px measured from the drawing), which proved too small here.
- Measured: each corner hides the pixels outside a quarter circle of **about 120 px radius**
  (≈ 9.7 mm) tangent to both edges. Quarter circles of 100, 110 and 115 px were not visible at
  all, 120 px only partly (its ends on the edges), 130 and 140 px fully. 45-degree lines touched
  the visible edge at 34–36 px from both edges (a 120 px circle: 35 px); the edges were seen to
  curve from about 77 px (the circle leaves the edge slowly). Row and column 0 are visible
  along the straight edges.
- Hidden length at each end of row y (and of column x likewise): 120 − √(120² − (120 − y)²),
  e.g. 98 px at y = 2, 89 at y = 4, 77 at y = 8, 68 at y = 12. A text box near a corner needs
  its corner point (x, y) inside the circle: (120 − x)² + (120 − y)² ≤ 120².

Validated on this board [HW] (guided test `display`, 2026-10-31; `main/Display.*`):
- `bsp_display_start()` (LVGL 9.6, `esp_lvgl_port` 2.9) shows the image after the sleep
  preparation's deep standby: its reset pulse leaves deep standby. Panel start, touch included,
  takes about 0.4 s after ALDO2 is switched on. The LVGL draw buffer is 410 × 100 pixels in
  internal RAM (the BSP ignores its PSRAM flag); PSRAM was not enabled then.
- DSI_PWR_EN needs ALDO2: with the time on screen, switching ALDO2 off darkened the panel at once
  while the controller kept running. So the panel's high-voltage supply follows ALDO2, and ALDO2
  off also removes that supply's quiescent current whenever the display is not needed.
- The BSP aborts (`ESP_ERROR_CHECK`) if the QSPI bus cannot be initialised; the sleep
  preparation frees the bus after its deep-standby command, so the BSP finds it free.

LVGL start without `bsp_display_start()` [REF][HW] (M8, 2026-11-12; `main/Display.cpp`):
- `bsp_display_start()` adds this QSPI panel with `lvgl_port_add_disp_rgb()`. On that path
  `esp_lvgl_port` 2.9 calls `lv_display_flush_ready()` right after `esp_lcd_panel_draw_bitmap()`,
  which for QSPI only queues the DMA transfer; LVGL then draws the next band into the single
  buffer while it is still being sent. On the board this showed as horizontal stripes: a few
  lines on the watch face, the settings rows unreadable. It also passes the SH8601 panel handle
  to `esp_lcd_rgb_panel_register_event_callbacks()`, which writes RGB-panel fields past the end
  of the SH8601 object [REF: `esp_lcd_panel_rgb.c`]. Waveshare's LVGL example uses the same BSP code.
- `Display` repeats the BSP's steps with public calls: `lvgl_port_init()`, `bsp_display_new()`
  (it also sets the handles that `bsp_display_brightness_set()` uses), `lvgl_port_add_disp()`
  (flush done on the QSPI transfer-done callback), the BSP's even/odd area rounder, and
  `bsp_touch_new()` with `lvgl_port_add_touch()`. No stripes since then.
- Since 2026-12-30 `buff_dma = true` with `sw_rotate = true` (section PSRAM). With `buff_dma = true` and `sw_rotate = false` (the BSP has `false` and `true`) the touch
  controller raised no interrupt at all (TP_INT stayed high during swipes, no LVGL press); with
  the BSP's flags it works. Which of the two flags matters, and why, is [?].
- Large dark-grey areas (0x202020 row backgrounds) shimmer continuously on this panel at every
  brightness; white on black does not. The settings rows are black with a grey outline.

Internal RAM in active mode [HW] (log line "Display started", 2026-11-12; PSRAM is not enabled):
- `esp_lvgl_port` allocates the draw buffer and, with `sw_rotate`, a second one of the same size.
  With 100 lines (2 × 82 KB) 99.6 KB stayed free (largest block 55 KB); with 40 lines (2 × 33 KB)
  203.8 KB (155 KB). Drawing in 40-line bands showed no visible difference.
- With the setup portal linked (M9): 166 KB free before Wi-Fi starts and **97 KB free, largest
  block 57 KB, with the soft AP, DHCP, DNS and HTTP servers running**. M10 (three face layouts,
  the always-on page, LVGL on the ESP-IDF heap instead of its 64 KB pool, 13 KB of panel strips
  removed): **95 KB free, largest block 55 KB**, with the portal running. LVGL's own pool had
  run out: the 170 px digits (about 13 KB per glyph while drawn) were not drawn at all. The Wi-Fi, lwIP IRAM
  optimisations are off (`sdkconfig.defaults`).
- Image (`idf.py size`): with the portal 1.0 MB of flash code, 101 KB loaded into RAM at every
  start (IRAM code and .data) and 102 KB .bss; without it (`configs/noportal`) 0.47 MB, 84 KB
  and 87 KB. The default 1 MB application partition is too small: `partitions.csv` gives 4 MB.
- Development screenshots (`tools/screenshot.py`): rows are sent from the LVGL task while it
  flushes; rendering a full screen in the main task overflowed its stack.

Setup portal [HW] (M9, 2026-11-12; `main/Portal.*`):
- Checked from a laptop joined to the access point: the DNS server answers every name
  (connectivitycheck.gstatic.com, captive.apple.com) with 192.168.4.1; the OS captive-portal
  checks (`/generate_204`, `/hotspot-detect.html`) get a 302 to the page; page 6.4 KB, city list
  22.5 KB; shortest of five round trips 24–25 ms.
- **Time from the page: RTC − host −0.004 s** at the next RTC tick, with the laptop on NTP
  (offset about 1 ms). A phone in the earlier run gave −0.79 s: the browser sends the phone's
  own clock, so the result is as good as that clock.
- The example DNS server deleted its task while it waited in `recvfrom()`; the socket stayed
  open and the next start of the portal in the same session could not bind port 53 (errno 112),
  so the phone's captive check failed. Fixed in `main/dns_server.c` (receive timeout, the task
  closes its socket).
- Always-on minute wake with the portal linked: 228 ms from reset to `app_main` plus 138 ms in
  the app, the same as without it (230 + 137 ms, M5).
- The access point closed 5 min after the last request (`CONFIG_WATCH_SETUP_PORTAL_TIMEOUT_S`;
  2 min since 2026-11-21, the pages pinging it every 10 s while visible).
- Network slow to appear in a phone's list (2026-11-18, v0.0.2 development build, channel 1,
  default beacon interval, no country set): "Portal on" came 0.2–0.3 s after the start command,
  and a laptop scanning once a second (`nmcli dev wifi rescan`) listed the network after 3.0,
  15.9 and 9.5 s. The watch beacons at once; the wait is the scanner's: NetworkManager and
  phones scan at their own intervals and show cached lists in between.

Always-on face [HW] (guided test `aod`, 2026-10-31; `main/Panel.*`, `main/AlwaysOn.*`):
- **The CO5300 keeps its image while the ESP32 deep-sleeps**, with ALDO2 on and the panel pins
  held (CS high, SCLK and SIO0–3 low, LCD_RESET high; all are RTC pads, so `gpio_hold_en` holds
  them through deep sleep). A timer wake opens the QSPI bus and the `esp_lcd_sh8601` panel without
  a reset or init commands and redraws only the digits: the HH:MM changed at each minute with no
  blanking or flicker, over 4 minutes in two runs.
- The BSP is not used on these wakes: `bsp_display_start()` would reset the panel. A PWR wake
  releases the holds and `Display` starts the active face as usual; the sleeping touch controller
  wakes from the BSP's reset pulse.
- `bsp_display_new()` ends its init commands with display on and then brightness 0xFF, so the
  panel showed the always-on image in its memory at full brightness until LVGL's first frame (a
  visible flash on every PWR wake). `Panel::openForLvgl` sends the same commands without the
  last one, and `Display` sets the brightness when LVGL reports its first frame ready: no flash
  [HW] (2026-11-12).
- Face (M5–M9): seven-segment HH:MM drawn as filled rectangles (no LVGL, no fonts) at brightness
  10 % in idle mode (39h), moved within ±8 pixels each minute against burn-in.
- Face since M10 [HW] (2026-11-12): one of 14 styles of 1-bit bitmaps (`main/AodGlyphs.c`) with
  the Moon's phase (yellow), the date and a low-battery mark (red, below 15 % and not charging),
  rendered in 8-row bands into one 6.5 KB buffer and sent with `esp_lcd_panel_draw_bitmap`; a
  NOP command after each band waits until the buffer is out (`esp_lcd` sends queued transfers
  before a command). No trace of the old digits was seen when the face moved, and the screen
  cleared fully from the active face. Lit share of the screen in the screenshots (19:19, Moon,
  date and battery mark): JetBrains Mono 4.0–5.5 %, the dotted seven segments 1.2–2.4 %, against
  4.5 % for the earlier face without the items. Whether the panel current follows the lit
  pixels was tested in battery run V (blank, Sparse and Light in turn): the blocks differ by
  less than the block-to-block noise (about ±4 mV/h, under 1 mA) and not in the order of the lit
  share, so the style can be chosen for readability. The always-on cost is a fixed panel cost.
- Wake length per minute (RTC memory statistics): 382 ms from reset to `app_main` plus 112 ms in
  the app with the image check on; **230 + 137 ms** with
  `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP` (now the default; the check still runs after
  power-on and reset). The remaining 230 ms likely include the bootloader and startup logs
  written to UART0 at 115200 baud [?].
- The wake lands about 1–1.5 s after the minute changes (the sleep is computed from whole RTC
  seconds plus 100 ms); the digits change that much late.

### FT3168 Touch (`0x38`)
- Register 0xA5 power mode: 0 active, 1 monitor, 2 standby, 3 hibernate (wake needs TP_RESET) [REF].
- Current: active 1.5 mA, monitor 30 µA, sleep 10 µA [DS Table 3-2].
- In monitor or sleep mode it may stop answering I2C after another device on the bus was accessed
  [DS §2.3]; send its commands right after a reset, before other bus traffic.
- After a reset it answers with power mode 0x00 (active); after `0xA5=0x03` it no longer answers
  I2C, which confirms sleep [HW].
- The BSP drives it with the `esp_lcd_touch_ft5x06` driver: the FT3x68 point registers (count
  0x02, first point 0x03–0x06, second 0x09–0x0C) match the FT5x06 layout. Neither the BSP nor
  Waveshare's Arduino example (`06_LVGL_Arduino_v9`, raw coordinates to LVGL) applies an offset,
  swap or mirror; the 22-pixel column offset belongs to the panel's GRAM only [REF].

Validated on this board [HW] (guided test `active`, 2026-11-12; `main/Display.*`, M7):
- Touch coordinates need no correction: touches about 1 cm from the corners read (97, 101),
  (328, 102), (347, 415) and (75, 430), top left clockwise, so x grows to the right and y
  downwards within the panel's 410 × 502 (1 cm is about 120 pixels).
- LVGL's tileview moves between the pages with a horizontal swipe. LVGL's inactivity time
  (`lv_display_get_inactive_time`) follows the touches: with a tap every 3 s the display stayed
  on for 23 s and the timeout came 10.0 s after the last tap.
- From a PWR wake the active face appears about 1.1–1.4 s after the boot log (1.7–2.1 s after
  reset), part of it the development logging's wait for the USB host.

Touch that does not wake (2026-11-14, event log and a diagnostic build) [HW]:
- Symptom: after some PWR wakes from always-on no touch worked for the whole session. The event
  log showed 0 touch presses and the controller silent on I2C (`0xA5` no answer) right after the
  display start, while in working sessions it answered `0x00` (active).
- The BSP's FT5x06 driver pulses TP_RESET low for 10 ms and writes its thresholds 10 ms later;
  the datasheet asks for at least 5 ms low and gives 70 ms until it reports points (Trsi,
  Table 3-5). After a flash (reset boot) the controller answered from the start; after wakes from
  always-on (where it was sent to sleep, `0xA5=0x03`) it often stayed silent for the whole first
  second despite that reset. Why the BSP's pulse fails there is [?].
- A reset of our own (10 ms low, then 100 ms) woke it every time (3 of 3, then every wake of the
  following tests), and touches worked. The firmware now checks the controller after the display
  start and resets it only when it is silent (`Peripherals::wakeTouch`, event flag
  `TouchRecovered`).
- At the end of a session the controller often does not answer either: idle, it moves to monitor
  mode (the driver sets 2 s) and, per DS §2.3, may ignore I2C after other bus traffic. Touches
  still wake it; this is no fault.

Scrolling speed (2026-11-14, `configs/perf`: LVGL's system monitor) [HW]:
- With the page swipe the whole screen is redrawn each frame in 40-line bands. Render time per
  frame while swiping, averaged over the busy samples: 134 ms (DIO flash, 160 MHz), 120 ms
  (240 MHz), 80 ms (quad flash reads `QIO` and 64-byte data cache lines, as in the Waveshare
  examples), flush 20–30 ms. LVGL waits on flash reads of code and fonts, so the CPU clock barely
  matters; QIO and the cache line are now the default, the CPU stays at 160 MHz.
- The corner gauges take about a quarter of the render time (101 ms without them, DIO).
- Since 2026-11-15 the gauges are no LVGL objects: `main/CornerView.cpp` writes the ring's
  pixels into each rendered band at the flush start. Measured with scripted page swipes (host
  command `W <page>`, pages 2 3 2 1 0 1, twelve rounds; QIO, 160 MHz): 130 ms per frame with the
  four arcs (last commit), 84–90 ms with the colours computed when a gauge changes and kept in
  RAM, 85–90 ms with the painting switched off in the same firmware. The colours kept in RAM took
  14.8 KB, so the ring's geometry went into a table in flash (`main/CornerTable.c`, 1327 pixels of
  one corner, the others mirrored; `tools/make_corner_table.cpp`) and the colours are computed
  per pixel while painting: 86 ms, no measurable cost. The always-on face reads the same table,
  so the always-on page shows its corners pixel for pixel; its notches in the three mirrored
  corners moved by one pixel against the earlier per-corner rounding.
- The launcher's list (2026-11-21, `build-devperf`: the development build with `configs/perf`,
  `-Og`, QIO, 160 MHz; LVGL's system monitor, scripted with host commands): scrolled by 300 px
  with LVGL's scroll animation (`W 3`, `W 4`, 18 scrolls, 76 frames) it takes 93–95 ms per frame
  (render 43 ms, flush 50 ms on average), the whole list area redrawn each frame. The page swipe
  in the same firmware (`W 2 1 0 1`, six rounds, 56 frames): 113–115 ms per frame between the
  launcher and the opened page, 142–160 ms to and from the watch face. The scroll costs less than
  the page swipe, so it adds no new limit; this build's figures run above the 85–90 ms above
  (another build). A finger's scroll with momentum has not been measured [HW].
- The launcher rows' trial (2026-11-21, 18:12; narrowing and dimming became the default the same
  day, the page names included; same method and build with the scroll mark and the
  highlight added; host command `n <mode>`, six `W 3`/`W 4` pairs per mode, about 40 frames
  each): one width 115–116 ms per frame, narrowing 115–118 ms, narrowing and dimming 116–118 ms
  (render 47–48 ms, flush 65–66 ms in all three). Narrowing the rows on screen in the scroll event
  costs about 2 ms or less. All three ran after dusk, probably with the red night mode converting
  each band in the flush, which would explain the flush's 65 ms against 50 ms in the afternoon's
  run [HW].
- LVGL rendering on both cores (`LV_OS_FREERTOS`, 2 draw units, as in the Waveshare LVGL example)
  crashed five times in three minutes (LoadProhibited on core 0) and rendered slower (143 ms):
  rejected.

Taps on the settings page (M8, `main/Display.cpp`) [REF][HW]:
- LVGL cancels a click once the finger moved more than the indev scroll limit, 10 px by default
  (0.8 mm here), and starts a scroll instead [lvgl issue #2600]. `lv_indev_set_scroll_limit()`
  sets it to 30 px (2.4 mm); the page swipe still works.
- LVGL objects are press-locked by default: a finger that slides onto another row still clicks
  the first one on release (seen on the board). The rows clear the press lock, so sliding off
  a row cancels the tap (checked on the board).
- Rows are 108 px high (8.7 mm), about the Wear OS minimum touch target of 48 dp (~9 mm).

### Internal RAM in active mode [HW] (2026-11-15, development build; `main/Display.cpp`)
Before the PSRAM (next section): LVGL and Wi-Fi shared the internal heap.
- With every page built at a PWR wake (about 600 LVGL objects after the clock page was added),
  1.64 s went to building the pages and the first frame, 76 KB of heap remained, and with the
  setup portal's Wi-Fi on only 6.9 KB: LVGL crashed drawing a corner arc (core dump:
  `lv_draw_sw_mask` without its buffer).
- The calendars drawn by one object each (instead of 84 labels), and fewer Wi-Fi buffers
  (static RX 10 → 4, dynamic RX and TX 32 → 16, no AMPDU; `sdkconfig.defaults`): 103 KB with the
  pages, 43.8 KB with the portal on, no crash.
- Pages built when a neighbour is shown (`Display::ensureBuilt`): the watch face and its
  neighbours take 0.54 s at a PWR wake, with 155 KB of heap left.
- The portal is always started with every page built (the Setup part lies beyond them). With
  the languages, ordering, updates and the corner overlay only 18.6 KB remained with the portal
  on (largest block 9.2 KB): the page loaded only in part, its values not at all, and the phone
  failed to join several times (reason 15). Static RAM had grown by 23 KB: 14.8 KB of corner
  colours and two 4 KB buffers of the update and core dump downloads. One shared 1.5 KB buffer
  for the portal's requests (one at a time in the server task) and the corner table in flash:
  44.8 KB free with the portal on, largest block 31.7 KB (2026-11-15, host commands `W 2`..`W 4`,
  then `P`).
- 2026-11-19 (development build, 9 KB LVGL and 8 KB main stacks): where the heap goes in active
  mode, from 281 KB free before LVGL: LVGL with the panel and touch 92 KB (the two 40-line draw
  buffers of 33 KB are most of it), the tiles, corner gauges and brightness control 3.4 KB, the
  clock page 20 KB, the watch face 8.5 KB; 155 KB free with the face shown. The information page
  cost 43 KB as about 150 labels; drawn by one object per table part (`main/TablePart.*`) 8 KB.
  The settings page 12.5 KB, 11.7 KB with shared styles (`main/Styles.*`; LVGL's per-object
  styles turned out cheap: about 1 KB in all). The setup portal's Wi-Fi takes 57 KB.
- The information and settings pages are freed when neither they nor a neighbour is shown, and
  the information page also while the portal runs and it is not shown: **86 KB free with the
  portal on** (49 KB before these changes), the lowest of a session 75 KB. After the portal has
  run once, the largest free block stays at 37–43 KB (94 KB before); a free-and-build round of
  the pages without the portal leaves it unchanged, so the Wi-Fi start and stop cause it.
- 2026-11-21, the launcher (face, launcher, one opened page; development build, "Display
  started" and "Page ... built" log lines): 154.5 KB free with the face and the launcher built
  (142.3 KB before, with the face and the clock page), 128.4 KB once the launcher is shown and
  the clock page built in the third tile (181 ms, 26 KB). With the portal on in that state:
  71.7 KB free, largest block 31.7 KB. The launcher's 24 rows and 4 names take about 14 KB (about
  260 bytes per object; their size and the label's place from one shared style saved 1.6 KB).
  The portal is started from the settings page, which then replaces the clock page (12 KB
  instead of 26 KB): about 86 KB expected with the portal on, as before (not measured) [HW].
- 2026-11-19, the planets page (`main/PlanetPages.*`): 3.3 KB of heap when built; a session that
  built it and ran the portal had 69 KB free at its lowest. The day's rise and set of the seven
  planets take 0.43 s in the main task (five planets: 1.7 s before the places were interpolated
  through the day, 0.31 s after).

### Computations and the minute wake [HW] (2026-12-30, `configs/times`: the release build's `-O2`; host command "c", `main/ComputeTimes.*`)
A `double` is computed in software: the Sun's position takes 0.46 ms, the Moon's 1.25 ms, so what counts is how many of them a search needs.

| | before | after |
|---|---|---|
| Sky day, whole (once a day or after a changed setting) | 819 ms | 217 ms |
| Sun's day, six pairs of events | 106 ms | 48 ms |
| Moonrise and moonset | 153 ms | 26 ms |
| Face table, build / a new day in always-on | 107 / 239 ms | 16 / 48 ms |
| Planets' day | 411 ms | 113 ms |
| Hijri date / month, Diyanet | 8 / 1038 ms | 7 / 26 ms |
| Next Milky Way night, 120 nights | 742 ms | 279 ms |
| Tonight | 46 ms | 15 ms |
| An alarm at sunrise / moonrise | 317 / 480 ms | 46 / 92 ms |

- The results are the same to the second, compared with the old code at 15 places from pole to pole on 420 days each (`docs/astronomy.md`, "Searches").
- A minute wake (time from the start of `esp_timer`): 51 ms ESP-IDF's start, 3 ms chips, 1 ms opening the panel, 1 ms gauges and
  layout, 53 ms the face, 12 ms the corners (37 ms of both is sending), 2 ms until sleep: **124 ms instead of 202**. The other 78 ms were the console waiting for a USB host
  twice, 40 ms each, to print the GPIO driver's "conflict found" warnings about the held panel pins, in the release build too
  (`DeepSleep::onBoot` now silences them in the short wakes). Without a USB host the wait is limited to about 50 ms a burst, so the gain on battery is not measured.
- Left as it is: drawing a band while the last one is sent would save about 25 ms of a wake, for a second DMA buffer of the scarce internal RAM.

### PSRAM [HW] (2026-12-30, development build; `sdkconfig.defaults`)
In use since 2026-12-30 as more heap: 8 MB, octal, 80 MHz (found: AP, generation 3, 64 Mbit). What the internal RAM keeps: stacks, DMA buffers, static data, Wi-Fi's own.
- Internal heap, without PSRAM / with every `malloc` in it (`SPIRAM_MALLOC_ALWAYSINTERNAL=0`): 93.5 / 136 KB free with the face; with the
  launcher shown during an internet update 1.3 KB at the least, where HTTPS failed, / **74 KB**. With only blocks over 16 KB in PSRAM: 6.8 KB.
- Drawing the same swipes: 97 to 117 ms a frame / 95 to 116 ms. Pages built in 236 / 227 ms.
- A minute wake: 47 / 49 ms from reset to `app_main`, the program's 197 ms unchanged (warnings only in the log). Without the memory test
  (`SPIRAM_MEMTEST=n`), so PSRAM starts at every boot; the later start (`SPIRAM_BOOT_INIT=n`) is not worth its code.
- `esp_lvgl_port` asks for its draw buffers with `MALLOC_CAP_DEFAULT`, which is PSRAM first whatever the limit: the SPI driver then copies each
  band through internal RAM, and when that failed ("Failed to allocate priv TX buffer") the LVGL task waited for ever (task watchdog).
  So `buff_dma` is set in `Display.cpp`, with `sw_rotate` as before (the touch controller, section FT3168).
- The AES unit does the same with TLS records ("esp-aes: Failed to allocate memory"): software AES instead.
- Deep sleep: VDD_SPI, which feeds the PSRAM, is cut as before (below). The current is not measured with the meter since. [?]

### Astronomy computation time [HW] (M10, 2026-11-12; `main/Astronomy.*`, `main/Hijri.*`)
The ESP32-S3 has a single-precision FPU only; the astronomy code uses `double`, done in software.
Measured on the board (`esp_timer`, active mode, default build):
- Sun events of a day (10-minute altitude samples, bisection to 1 s): 108 ms; Moon rise and set:
  165 ms; Moon phase: 6 ms.
- Hijri date by Diyanet's rule (land cells searched until one qualifies): 8 ms; by local crescent
  visibility: 508 ms with a full-day moonset search, much less with the forward search from
  sunset (`Astronomy::moonsetWithin`).
- All values of the astronomy pages for a day (`Sky::computeDay`, including yesterday's day
  length and the dark window): 518 ms. They are kept in RTC memory (804 bytes of RTC slow memory
  in all) and computed again only when the day or the location, UTC offset or Hijri method
  changes.

### ESP32-S3
- EXT0/EXT1 wake only on RTC GPIOs 0–21; EXT1 supports ANY_HIGH [DS].
- Deep sleep ≈ 7–8 µA [DS Table 5-10]. Each wake from deep sleep is a full boot.
- VDD_SPI is in 3.3 V mode (VDD3P3_RTC through R_SPI) and feeds the GD25Q256 and the in-package
  PSRAM. ESP-IDF v6.1 hands it to the sleep state machine with `RTC_CNTL_SDIO_PD_EN` set in deep
  sleep, so the switch opens [TRM §10.3.4.3; `rtc_sleep.c`]. Until 2026-12-30 `CONFIG_SPIRAM` was off and the PSRAM
  never initialised; its data lines GPIO33–37 were not reserved, so ESP-IDF isolated them in deep
  sleep together with the other digital pads once `gpio_deep_sleep_hold_en` is set (always, run H).
- Reports of mA-level deep sleep on ESP32-S3R8 boards (Arduino Nano ESP32: about 1.75 mA) trace
  to flash lines left floating with the flash powered from the main 3.3 V rail; here the flash is
  on VDD_SPI [SCH]. Another report (970 → 14 µA) was an ADC unit left open at sleep entry; this
  firmware opens none.
- Reset to `app_main` takes about 255 ms with the default configuration (log timestamps, 160 MHz,
  DIO flash, INFO logging, image validation on) [HW]. This is the baseline for wake latency.
- The internal RC slow clock drifts seconds per day: use it only as a wake timer; the PCF85063 is the clock.
- The native USB-Serial-JTAG connection drops while the chip is in deep sleep. After a wake the
  host needs about 0.4 s to re-enumerate and reopen the port; earlier log lines are lost, and so is
  a line written just before sleep unless the console is flushed [HW]. Development builds
  (`CONFIG_WATCH_DEV_LOGGING`) therefore wait for the host and flush before sleeping; with it,
  logging starts about 0.77 s after the wake instead of about 0.26 s.

### Speaker and alarm sound (research and first measurements 2026-11-19)
No vibration motor is fitted (section 1), so alarms sound through the speaker. The path [SCH]:
ESP32-S3 I2S (MCLK GPIO16, SCLK 41, LRCK 45, DOUT 40) → ES8311 DAC → NS4150B class-D amplifier
(CTRL GPIO46, 10k pull-down) → speaker on P5/P6. The amplifier's input comes only from the
ES8311, so a beep needs the codec and I2S running; a GPIO tone cannot reach the speaker. The
speaker's impedance, size and response are published nowhere (Waveshare: "onboard speaker").
Measured [HW, 2026-11-20, owner]: a box speaker 15 × 10.5 × 4.73 mm (4.0 mm without its double-sided
tape, 2026-12-20; the sound port is in the large face), marked "AC21021 1A2" and
"129Z1" (part not identified), coil resistance 7 Ω, so an 8 Ω part.

- NS4150B [NS4150B DS V1.1, pp. 2–7]: supply 3.0–5.0 V (here VCC3V3); quiescent 3.0 mA typ at
  3.6 V without load (4 mA on the front page); shutdown 0.1 µA typ, 10 µA max; CTRL has two
  states only (≥ 1.2 V on, ≤ 0.2 V shutdown, no pulse modes); start-up 120 ms, shutdown 80 ms,
  pop suppression built in; efficiency up to 90 % near full power, much lower at small output.
  Gain 240 kΩ / Rin; with the board's 150 kΩ input resistors [SCH] 1.6× (+4.1 dB).
- ES8311 [ES8311 PB rev 11.0, p. 9; DS rev 10.0, pp. 18–25]: DAC full scale 0.9 Vrms at AVDD
  3.3 V (about 1.44 Vrms after the amplifier, about 0.26 W into 8 Ω: estimate); 8 mA "normal
  operation" measured with DVDD 1.8 V (here DVDD and PVDD are 3.3 V), 0 µA in power-down, entered
  by the power-down registers first and then stopping the clock. Volume register 0x32: 0x00
  −95.5 dB, 0.5 dB steps, 0xBF 0 dB, 0xFF +32 dB (above 0 dB a full-scale signal clips).
  Power-down bits: 0x0D (analog, bias, ADC bias, ADC and DAC references, VREF, VMID), 0x0E (PGA,
  ADC modulator), 0x12 bit 1 (DAC), 0x0F (low-power modes, e.g. LPDAC bit 7, LPDACVRP bit 2).
  Sample rates 8–96 kHz; MCLK 256·Fs is the datasheet's test condition.
- `esp_codec_dev` 1.5.11 `es8311_start()` powers the ADC side too, even in DAC mode
  (0x0E `0x02`, 0x14 `0x1A`, 0x0D `0x01`, i.e. PDN_VREF cleared); `es8311_suspend()` ends with
  0x0D `0xFC`. Section 4 records that clearing PDN_VREF raised the sleep drain about tenfold and
  that the raised state outlasted the register value: **the sleep current after a beep must be
  measured**. The off state is not affected (DCDC1 and ALDO1 go off).
- The BSP configures the codec for a 5 V amplifier (`pa_voltage = 5.0`); here it runs from 3.3 V.
- ESP32-S3: the I2S driver holds an `ESP_PM_APB_FREQ_MAX` lock while a channel is enabled, so
  the chip cannot light-sleep during a beep; the CPU can only wait (WAITI: 27.6/42.3 mA at
  160 MHz, 22.0/36.1 mA at 80 MHz, 13.2/18.8 mA at 40 MHz [ESP32-S3 DS, Table 5-9]).
- Hearing: the ear is most sensitive at 2–5 kHz; a tone shorter than about 200 ms sounds quieter
  (about 3 dB per halving); alarm standards use pulses of 75–200 ms (IEC 60601-1-8).
- Expected cost (estimate): ESP32 waiting about 30–40 mA, codec at least 8 mA, amplifier 3–5 mA,
  plus the speaker's share: an alarm of 60 s at about 70 mA is about 1.2 mAh, under 1 % of the
  cell. The fixed costs are about as large as the sound itself, so the amplifier stays on for
  the whole alarm (120 ms start-up) and silence is written between beeps.
- To measure on the board: the battery current of each stage (codec on, amplifier on and idle,
  tones at several frequencies and levels, a beep pattern, the codec's low-power bits), the
  loudness with a phone's dB meter at a fixed distance, and the current after the codec is
  suspended (active, always-on, sleep).
- Loudness measured [HW] (2026-11-19, `CONFIG_WATCH_SOUND_TEST`, `main/Sound.*`): the speaker is
  fitted and loud; full scale at 2700 Hz rang in the owner's ears across a room. A phone (phyphox
  "Audio amplitude", uncalibrated, so relative dB) at 10 cm compressed the levels (30 dB of steps
  read as 8 dB); at 1 m facing the speaker, room −62 dB:
  - 2700 Hz sine, DAC volume −30/−24/−18/−12/−6/0 dB: −45.8, −40.0, −32.9, −27.2, −22.0, −19.1:
    6 dB a step up to −6 dB, then only +2.9 dB for four times the power (the amplifier or the
    speaker saturates): an alarm needs no more than about −6 dB.
  - At −12 dB: 1000 Hz −14.3, 2000 Hz −30.8, 2700 Hz −27.2, 3500 Hz −23.6, 4000 Hz −26.8. The
    1 kHz tone was 13 dB louder for the same signal; one position only (room reflections can
    favour single frequencies): a finer sweep is to come.
  - Square wave at −12 dB: +1.2 dB over the sine. The codec's low-power bits (0x0E `0x6A`,
    0x0D `0x31`, 0x0F `0x84`): −2.9 dB. Codec and amplifier on without signal: no hiss above the
    room. The volume register reads back what was written at every step.
  - Sweep at −12 dB, 500–4000 Hz in 100 Hz steps of 3 s, twice with the watch turned by 90°
    between the passes (`CONFIG_WATCH_SOUND_TEST_SWEEP`), phone at 1 m, room −60 dB; mean of the
    two passes: 500–700 Hz −37 … −30; **800–1600 Hz −21 … −16, peaks at 1000 Hz (−16.2) and
    1500 Hz (−16.6) in both positions**, a dip at 1200 Hz (−29); 1700–3000 Hz −35 … −24 (2700 Hz
    −28.4); a second peak at 3100–3400 Hz (−24 … −21); a deep dip at 3700 Hz (−39) in both
    positions. The speaker gives about 12 dB more at 1–1.5 kHz than at 2.7 kHz for the same
    signal (the phone's microphone response is not known; the ear is a few dB more sensitive
    at 3–4 kHz).
- Battery current while playing [HW] (2026-11-19, meter in the battery's + lead, development
  build, active mode with the display on, `CONFIG_WATCH_SOUND_TEST`): on the 200 mA range the
  base 37.6 mA, the codec started (DAC, ADC side off) 51.6 mA (+14.0), the amplifier on without
  signal 57.8 mA (+6.2), 2700 Hz at -30/-24/-18/-12 dB 64.6/66.3/72.6/96.8 mA; at -6 dB the
  screen flickered and the board browned out (the 200 mA range's burden voltage). On the 10 A
  input (resolution 10 mA): base 0.03 A, 2700 Hz -12 dB 0.08 A, -6 dB **0.17 A**, and 0 dB
  browned the board out twice. The owner's clip leads are of doubtful resistance, so the series
  path had more than the cell's own resistance; the owner advised against further readings with
  them. Conclusions: full scale is not safe on this board; a ringing of 60 s at -6 dB costs about
  2-2.5 mAh (estimate), and the current peak, not the energy, limits the level at a low cell.
- The alarm sound (`main/Ringer.*`, chosen from these measurements, 2026-11-19; a marimba phrase at
  the same levels since 2026-12-20, `main/Melody.*`): beeps of 100 ms
  every 250 ms alternating 1000 and 1500 Hz, from -18 dB rising 3 dB every 2 s to -12 dB (the
  owner's choice after the current readings below), at most
  60 s, the codec's ADC side powered down (0x0E `0x6A`, 0x0D `0x31` read back after start), the
  amplifier switched on once per ringing. The codec ends each ringing with the driver's suspend
  sequence (0x0D `0xFC`). The sleep current after a ringing
  is not higher but lower (0.9 against 1.38 mA, 2026-12-20, section 4). The battery current while ringing is 60-80 mA.
- Panel deep standby from normal mode (`Panel::sleep`, for the alarm pending sleep without the
  face): display off (0x28), sleep in (0x10), 120 ms, deep standby (0x4F `0x01`); every active
  start resets the panel. On the board the panel started normally after it [HW]; its current in
  that state is not measured.

## 4. Sleep Preparation (`main/Peripherals.*`)

Done once after power-on or reset (RTC flag); everything survives deep sleep. Verified with the
guided tests `m2` (until commit `dd54aec`) and `off` after a full power cycle [HW]:

| Step | Read-back on the board | Datasheet current before → after |
|---|---|---|
| FT3168: reset pulse, `0xA5=0x03` | answered before (mode 0x00), no answer after | 1.5 mA (active) → 10 µA |
| CO5300: reset pulse, QSPI `0x4F 0x01` (deep standby) | command accepted; panel stays dark | ~135 µA (Sleep In) → ~3 µA |
| QMI8658: CTRL7 = 0, CTRL1 bit0 = 1 | CTRL1 `0x21`, CTRL7 `0x00`, WHO_AM_I `0x05` | ~15 µA → ~6 µA |
| PCF85063: Control_2 COF = 111 | CONTROL2 `0x07` | CLKOUT 32.768 kHz → off |
| AXP2101: DCDC2–4, ALDO2–4, BLDO1–2, CPUSLDO, DLDO1–2 off | REG80 `0x01`, REG90 `0x01`, REG91 `0x00` | not specified |
| AXP2101: IRQ enables only PWR short/long press, all IRQ flags cleared | REG40–42 `0x00 0x0C 0x00`, REG48–4A `0x00 0x00 0x00` | see below |

- After each later deep-sleep wake the IMU and RTC still answer on I2C: switching the unused rails
  off does not disturb the bus [HW].
- **The codecs were left at their reset state** until 2026-12-20; since then the ES8311 is started and suspended once
  (`suspendCodec`), which saves about 0.5 mA in sleep (meter readings below). After a power cycle they read their datasheet
  reset values [HW]: ES8311 0x14 `0x10`, 0x0E `0x6A`, 0x0D `0xFC`, 0x01 `0x00` (analog blocks
  already powered down); ES7210 0x40 `0x80`, 0x01 `0x20`, 0x06 `0x00`. A power-down step was
  tried in battery run C (ES8311: 0x14 `0x00`, 0x0E `0x6E`, 0x0D `0xF8`, 0x01 `0x00`; ES7210:
  0x40 `0xC0`, 0x01 `0x7F`, 0x06 `0x07`, the ES7210 values being those of Espressif's
  `es7210_stop()`). Every write read back correctly, but the sleep drain rose about tenfold, and
  run D without the step returned to the level of runs A/B; it was removed. Runs I to L traced
  the rise to ES8311 0x0D `0xF8` (PDN_VREF cleared, section 4 below). Earlier observations:
  - Run C read ES8311 0x0D as `0xFC` again after the 5 h run while the drain stayed high, which
    first argued against PDN_VREF; run L shows that this write alone raises the drain, so the
    raised state outlasts the register value (not explained).
  - The suspicion on ES7210 0x06 (pin pull-ups off, floating I2S lines) is ruled out by runs I
    and J.
  Neither datasheet gives a standby current.
- AXP2101 IRQ: the line has a 10k pull-up to VCC-RTC and is not read by the ESP32. Any pending
  enabled IRQ (the defaults enable charger, gauge and VBUS events) holds it low and draws up to
  ~0.3 mA through the pull-up. Only the PWR key IRQs stay enabled; their flag is cleared on every
  wake. The PWRON edge flags (REG49 bits 1:0) still latch on a press (REG49 `0x0B` after a PWR
  wake [HW]) but, being disabled, do not drive the line.
- GPIO8 (LCD_RESET) and GPIO9 (TP_RESET) have no pull resistor on the board; they are driven HIGH
  and held (`gpio_hold_en`) through deep sleep, because a low level would leave deep standby/sleep.
- The panel QSPI bus is opened with the BSP pin definitions for this one command: the BSP has no
  API that opens the panel IO without switching the display on.
- If the PWR key is still high when active mode ends, the watch sleeps with a 60 s timer
  instead of the key wake. With the window restarting on every press, this needs a key held for
  more than 10 s, but the AXP powers the board off at 6 s, so it only guards against a stuck line.
- Estimated sleep current after preparation, from datasheet values: ESP32-S3 ~8 µA, AXP2101
  ~40 µA, touch 10 µA, IMU 6 µA, panel 3 µA, RTC <1 µA → **roughly 70 µA**, plus the unknown
  ES8311/ES7210 reset-state current and **~0.33 mA through the PWR key pull-up R11**, which no
  software can switch off (about 0.4 mA in total). Before preparation the touch controller alone
  was ~1.5 mA. These are estimates; see the battery drain runs for evidence from the board.

### Battery drain runs (estimates, not measured current)

Method: the watch sleeps on battery only and wakes every 15 min to log VBAT and the AXP2101 gauge
(`CONFIG_WATCH_BATTERY_LOG`). Slopes are least-squares fits over the samples after the first hour
(charger relaxation excluded). Run R calibrated the slope with a known load: **about 5.8 mV/h of VBAT per 1 mA** of
battery current (±12 %), valid near full charge (4.05–4.11 V). The current column uses that
factor; runs that went below about 4.0 V (C, E, F, I, K, L) are rough there, since the mV-per-mAh
relation changes with the state of charge. Before run R the column was gauge slope × 400 mAh,
shown in brackets; it overstated every current by about 2.6 times. Durations from a slope (hours
of always-on per charge) did not depend on the capacity assumption and stay valid. The AXP2101 gauge has no current sense, so its
percentage is a model of the voltage, not an independent measurement. Each logging wake costs
about 0.3 s awake (log: 52 ms after boot), under 0.02 mA on average.

| Run | Firmware state | Duration | VBAT slope | Gauge slope | Estimated average current |
|---|---|---|---|---|---|
| A (2026-10-29/30) | peripherals at power-on defaults (`configs/noquiesce`) | 9.5 h fitted (10.7 h total), 4.10 → 4.01 V | −8.8 ± 0.6 mV/h | −1.00 ± 0.02 %/h | **≈ 1.5 mA** (≈ 4) |
| B (2026-10-30) | sleep preparation on (section 4) | 9.5 h fitted (10.5 h total), 4.04 → 3.94 V | −8.8 ± 0.5 mV/h | −0.96 ± 0.02 %/h | **≈ 1.5 mA** (≈ 3.9) |
| C (2026-10-31) | B + codec power-down + AXP IRQ step | 4.0 h fitted (5.2 h total), 4.10 → 3.71 V | −69 ± 2 mV/h | −9.4 ± 0.1 %/h | **≈ 12 mA**, rough (≈ 35–40) |
| D (2026-10-31) | B + AXP IRQ step (codec step skipped) | 2.0 h fitted (3.1 h total), 3.92 → 3.89 V | −11 ± 5 mV/h | unusable (see below) | **same level as A/B** |
| E (2026-10-31/11-01) | always-on face, brightness 10 %, idle mode off (`configs/aodlog`) | 10.8 h fitted (11.8 h total), 4.06 → 3.74 V | −28.8 mV/h | −3.96 %/h | **≈ 5 mA**, rough (≈ 13–16) |
| F (2026-11-01/02) | E with idle mode on (39h) | 10.5 h fitted (18.9 h total), 4.09 → 3.87 V | −18.5 mV/h | −2.33 %/h | **≈ 3.2 mA**, rough (≈ 8.5–9.5) |
| G (2026-11-02) | B + idle pads held in every second hour (see below) | 10.75 h fitted (11.75 h total), 4.09 → 4.01 V | −6.7 mV/h overall | −0.79 %/h overall | held vs. free not resolved |
| H (2026-11-02/03) | B + idle pads held through every sleep | 10.5 h fitted (11.5 h total), 4.11 → 4.03 V | −6.2 ± 0.4 mV/h | −0.71 ± 0.02 %/h | **≈ 1.1 mA**; 1.2 mA over 1–4 h (≈ 2.8–2.9) |
| I (2026-11-03) | H + codec power-down of run C, 5 min samples | 2.9 h fitted (3.9 h total), 4.01 → 3.78 V | −68 ± 2 mV/h | −9.0 ± 0.1 %/h | **≈ 12 mA**, rough (≈ 30–36) |
| J (2026-11-03) | H + ES7210 0x06 = `0x07` only (pull-ups, TDMIN pull-down, DLL off) | 1.2 h fitted (1.5 h total), 3.85 → 3.84 V | −7.2 ± 0.4 mV/h without two dips | unusable (re-learning after the power cycle) | **floor level** |
| K (2026-11-03) | H + the four ES8311 writes only | 1.2 h fitted (1.5 h total), 3.87 → 3.80 V | −68 ± 5 mV/h | −5 %/h, still re-learning | **as run I** |
| L (2026-11-03) | H + ES8311 0x0D = `0xF8` only (PDN_VREF cleared) | 1.2 h fitted (1.5 h total), 3.81 → 3.73 V | −68 ± 5 mV/h | −10 %/h | **as run I** |
| M (2026-11-03/04) | H + every codec write except ES8311 0x0D | 10.75 h fitted (11.75 h total), 4.09 → 4.01 V | −6.7 ± 0.4 mV/h | −0.75 ± 0.01 %/h | **≈ 1.15 mA, as run H** (≈ 3) |
| N (2026-11-04) | H + panel QSPI lines held (CS high, SCLK and SIO0–3 low), 5 min samples | 2.9 h fitted (3.9 h total), 4.10 → 4.08 V | −7.0 ± 0.1 mV/h without dips (H over the same 1–4 h: −7.1 ± 0.2) | −0.76 %/h (H: −0.77) | **same as H** |
| O (2026-11-04) | H + AXP2101 ADCs (REG30 = 0) and fuel gauge (REG18 bit3) off in deep sleep, on again at each wake, 5 min samples | 3.9 h, 4.11 → 4.07 V | ≈ −7 mV/h between the steps of the stale readings (see below) | none (gauge off, 100 % throughout) | **same as H within ≈ 0.2 mA** (≈ 0.5) |
| P (2026-11-08) | H with the display FPC unplugged (panel, touch and panel supply removed), 5 min samples | 2.8 h fitted (3.8 h total), 4.11 → 4.06 V | −7.0 ± 0.2 mV/h without dips (H over the same hours: −7.1 ± 0.2, N: −7.0 ± 0.1) | 95 → 93 % in 2.75 h (H, N: 96 → 94 %) | **same as H: the floor is not in the panel module** |
| Q (2026-11-09) | H with DCDC1 (VCC3V3) at 3.0 V in deep sleep, 3.3 V again at each wake (`configs/dcdc1`), 5 min samples | 2.8 h fitted (3.9 h total), 4.11 → 4.08 V | −6.2 ± 0.1 mV/h without dips (H, N, P over the same hours: −7.0 to −7.1) | 96 → 95 % in 2.9 h | **≈ 11 % lower (≈ 0.14 mA): most of the floor is a load on VCC3V3** |
| R (2026-11-09/10) | H + calibration load: GPIO1, 2, 3, 17 (10k pull-ups to VCC3V3, no SD card) held low in deep sleep (`configs/sdlow`), 5 min samples | 2.8 h fitted (3.8 h total), 4.11 → 4.06 V | −14.0 ± 0.4 mV/h without dips (P over the same hours: −7.0 ± 0.2) | 96 → 92 % in 2.8 h | **+1.2 mA known load → 5.8 mV/h per mA; floor ≈ 1.2 mA** |
| S (2026-11-10) | H + USB pads GPIO19/20 isolated in deep sleep, given back to USB at each wake (`configs/usbiso`), 5 min samples | 2.8 h fitted (3.8 h total), 4.10 → 4.08 V | −6.9 ± 0.1 mV/h without dips (N, P over the same hours: −7.0, −7.1) | 96 → 93 % in 2.8 h | **same as H: floating USB pads are not the floor** |
| T (2026-11-10) | H + AXP2101 sleep mode (REG26 bit0) set before deep sleep, cleared at each wake (`configs/axpsleep`), 5 min samples | 2.8 h fitted (3.9 h total), 4.10 → 4.08 V | −6.9 ± 0.1 mV/h without dips (S, P over the same hours: −6.9, −7.1) | 96 → 94 % in 2.8 h | **same as H: the AXP2101 sleep mode does not lower the floor** |
| U (2026-11-11) | H after a full charge with the new charger setting (100 mA, termination 25 mA), 5 min samples | 2.8 h fitted (4.0 h total), 4.155 → 4.135 V | −7.6 ± 0.1 mV/h without dips | 100 → 99 % in 2.8 h | **new baseline, higher on the cell's curve: not comparable with runs A–T** |
| V (2026-11-12/13) | always-on face (`configs/aodlog`) changing every 90 min after a blank first hour: blank, Sparse, Light, twice (`configs/aodcycle`), 15 min samples | 9.0 h fitted (10.2 h total), 4.15 → 3.99 V | −18.4 ± 0.4 mV/h without four dips; per 90 min block: blank −19 and −20, Sparse −11 (the first block unusable), Light −19 and −17 | 100 → 84 % in 9 h (−1.9 %/h) | **≈ 3.2 mA, rough, as run F; the face content (lit share 0–5.5 %) makes no visible difference** |

- mA figures in the notes below that were written before run R assume a 400 mAh cell;
  multiply them by about 0.38 (run R).
- About 8.8 mV per gauge percent in the 80–98 % range.
- In both runs the slopes of the first and second half agree: the drain is steady, not a
  relaxation tail after charging.
- **The sleep preparation made no visible difference.** A − B = 0.04 ± 0.02 %/h (0.16 ± 0.09 mA)
  on the gauge and 0.0 ± 0.8 mV/h on VBAT, so the saving is below about 0.4 mA. The expected
  1.5 mA from the touch controller is not there; FocalTech controllers usually fall back to
  Monitor mode (30 µA [DS]) by themselves when idle, but the FT3168 datasheet does not state this
  default [?].
- So about 4 mA comes from something the preparation does not touch, or from the method itself.
  Candidates: the ES8311/ES7210 codecs (ALDO1 and DCDC1 stay on), the ESP32 sleep configuration,
  the AXP2101 itself, and the 400 mAh capacity assumption (a smaller cell scales every estimate
  down). The fitted cell is labelled 400 mAh.
- **Off run (2026-10-30/31):** the watch was switched off with the PWR key (6 s) for 11.25 h,
  between 2 h of logging before and 1 h after. The morning boot read PWROFF status (REG21) `0x01`
  (PWR key) and started its wake counters from zero, so the AXP had really cut every rail except
  RTCLDO. VBAT before and after, each projected to the switch moment with the −8.8 mV/h of runs
  A/B: 4072 → 4068 mV, **−0.3 ± 0.6 mV/h** (gauge 94 → 93 %). The AXP2101 datasheet gives about
  40 µA in the off state (≈ 0.1 mV/h).
- So the ~4 mA is not the cell or the method: at least about 90 % of it flows only while the
  rails are on and the ESP32 sleeps, which makes it a load software may be able to switch off.
  Candidates: the ES8311/ES7210 codecs at their power-on state, the AXP2101 in its on state (ADC
  enabled in REG30, sleep mode in REG26 unused), and the ESP32 sleep configuration. REG81 reads
  `0x00` (automatic PWM/PFM), so a forced-PWM DCDC1 is ruled out [HW].
- **Run C** added a codec power-down step and the AXP IRQ step (section 4): the drain rose about
  tenfold, steady over the whole run (first and second half −9.0 and −10.1 %/h).
- **Run D** kept the AXP IRQ step and skipped the codec step: back to the level of runs A/B.
  So the codec step caused the rise and was removed; the AXP IRQ step shows no visible effect
  either way. Run D started at about half charge right after a power cycle: the gauge then rose
  from 57 to 72 % on battery while it re-learned the state of charge, so only VBAT is usable.
  Two dips of 15–25 mV in single samples widen the VBAT fit; without them the slope is about
  −7.5 mV/h. At about 3.9 V the mV-to-mAh relation of runs A/B does not apply exactly.
- The remaining ~4 mA only matters while the watch sleeps with its rails on (always-on and a
  pending alarm), since the display-off state powers the board off. Runs G and H below lowered
  it to about 2.9 mA.
- **Run E** (always-on face drawn each minute, battery samples taken on every 15th minute wake):
  about four times the deep-sleep drain, so the face adds about 9–12 mA. The minute wakes
  account for only about 0.3 mA (0.37 s × ~50 mA per minute), so nearly all of it is the panel
  in normal display mode at 10 % with about 6 % of its pixels lit. At this rate a 400 mAh cell
  lasts about a day in always-on. The gauge fell 100 → 48 % in 11.8 h.
- **Run F**: idle mode (39h) lowers the always-on drain by about 40 % (5–6 mA), with no visible
  change to the white digits; the face adds about 5 mA over the deep-sleep floor. Both halves
  of the fit agree (−20.0 and −17.4 mV/h). Idle mode is now the default
  (`CONFIG_WATCH_AOD_IDLE_MODE`). A 400 mAh cell lasts about 45 h in always-on.
- Both runs woke once a minute without a miss: 710 timer wakes in about 708 min (E) and 1139 in
  about 1137 min (F). A failed or out-of-range RTC read would have computed a negative sleep;
  `AlwaysOn::update` now retries such a read a minute later, and a PWR wake logs the timer of
  the last sleep.
- **Run G** (idle pads): in deep sleep nothing drives the I2S lines to the codecs (GPIO16, 40,
  41, 45 out, 42 in), and the ESP32 digital pads GPIO38–42 come out of reset with the input
  buffer on and no pull [ESP32-S3 DS Table 2-1]; run C showed that switching the ES7210 pin
  pull-ups off raises the drain about tenfold, so floating I2S inputs are a plausible part of
  the floor. Run G held the I2S outputs low (GPIO45 low is its strap default), pulled GPIO42
  down, isolated GPIO13 and GPIO21 (`rtc_gpio_isolate`) and enabled `gpio_deep_sleep_hold_en`,
  which makes ESP-IDF isolate every other digital pad; this state alternated hourly with the
  plain one. Wakes and the following PWR wake were normal. The overall slope was about 20 %
  below runs A/B, but the hourly difference was not resolved (VBAT +3 ± 9 mV/h, or +7.7 ±
  4.4 mV/h without the single-sample dips; gauge +0.15 ± 0.31 %/h): four samples per hour do
  not beat the VBAT scatter, and the gauge smooths over hours.
- **Run H** held the idle pads through every sleep (`Peripherals::holdSleepLines`, now part of
  every sleep): the drain fell by about 1 mA against run B (gauge −0.25 ± 0.03 %/h, VBAT about
  −2.6 mV/h; both halves of the run agree). Run G's average lies between B and H, as expected
  for half the time held. Which of the held lines carries the saving is not tested. About
  2.5 mA of the floor remain unexplained besides R11 (~0.33 mA).
- **Run I** repeated the codec power-down of run C with the I2S lines held: the same tenfold
  drain. Floating I2S lines are therefore not the cause; one of the register writes is. Run I
  was the first short screening run (a sample every 5 min, `configs/quick`); an effect of
  this size shows within the first hour. The writes are now selected one group at a time
  (`CONFIG_WATCH_CODEC_WRITE_MASK`) to find the one responsible.
- **Run J** wrote only ES7210 0x06: the drain stayed at the floor, so the pin pull-ups are not
  the cause. A PWR wake read every codec register back unchanged (0x06 `0x07`, the rest at their
  reset values). The gauge rose 57 → 63 % on battery while it re-learned, as in run D.
- **Run K** wrote only the four ES8311 registers: the drain rose as in run I, so the ES8311
  causes it. Its 0x01 write is a no-op (the register reads `0x00` from reset), leaving 0x14
  (input selection off), 0x0E (LPVREFBUF) and 0x0D (PDN_VREF cleared). All four still read
  their written values after 1.5 h.
- **Run L** wrote only ES8311 0x0D = `0xF8`: the same rise. **Clearing PDN_VREF (0x0D bit2)
  raises the sleep drain by about 30 mA**, although the datasheet calls the cleared bit
  "disable internal reference circuits". The register must keep its reset value `0xFC`, which
  is also the value Espressif's `es8311_suspend()` ends with. This explains runs C and I.
- **Run M** applied every other write of the step (ES8311 0x14, 0x0E, 0x01; ES7210 0x40,
  0x01, 0x06), all read back unchanged after 11.75 h: no saving against run H (gauge +0.04 ±
  0.02 %/h, VBAT −0.5 ± 0.6 mV/h, i.e. at most a fraction of a milliamp either way). The codecs
  at their reset state are not the remaining floor, so they stay at reset (the test option
  remains for later checks).
- **Run N**: ESP-IDF isolates only the digital pads (GPIO26–48, `SOC_GPIO_VALID_DIGITAL_IO_PAD_MASK`)
  when a deep-sleep hold is enabled; the RTC pads (GPIO0–21) keep their state, so without a hold
  the panel QSPI lines are undriven at the CO5300 inputs, which stay powered from VCC3V3. Holding
  them as the always-on face does made no difference against run H over the same hours of the
  run (VBAT within 0.1 mV/h, i.e. within about 0.1 mA), so the hold was not kept for plain deep
  sleep. The SD lines (GPIO1–3, 17) are not a candidate: they have 10k pull-ups and the ESP32
  enables no pull on them at reset [ESP32-S3 DS Table 2-1].
- **Run O**: with the ADCs off in sleep, VBAT read at the timer wakes stays stale: a wake of
  about 0.15 s with the ADC switched on 0.1 s earlier rarely updates it, so the log is a
  staircase (4106, 4088, 4083, 4069 mV) and the usual fit does not apply. Between the step
  edges (about 0.8 h to 3.4 h) the drop is 19 mV in about 2.6 h, about −7 mV/h; the uncertainty
  from the 5 min step timing and the 1 mV steps is about ±1 mV/h (±0.5 mA). The measurement
  chain of the AXP2101 is therefore not the remaining floor and stays at its power-on state.
  The ADC conversion time is not in the datasheet; 100 ms after enabling REG30 the reading
  was still the stale value.
- **Run P**: with the display FPC unplugged the drain did not change (VBAT within 0.1 mV/h of
  runs H and N over the same hours), so the panel module as a whole (CO5300, FT3168, the panel
  supply and the lines to them) is not the remaining floor; it lies on the main board. A first
  attempt did not start: after the 6 s power-off the PWR press did not switch the watch on, and
  without the panel nothing showed it; the next USB insertion powered it on (REG20 `0x04`).
- **Run Q**: with DCDC1 lowered from 3.3 V to 3.0 V in deep sleep the VBAT slope fell by
  0.8 ± 0.25 mV/h (about 11 ± 4 %, about 0.14 mA with the factor of run R). The AXP2101's own current and the ALDO1 loads
  (fed from VSYS) do not depend on the DCDC1 voltage; a load on VCC3V3 draws 9 % less battery
  current if it is a constant current and 17 % less if it is resistive (DCDC1 efficiency taken
  as unchanged). So between about 60 % (resistive) and all (constant current) of the ~1.2 mA
  floor is drawn on VCC3V3: the ESP32 and the main-board parts on DCDC1, not the AXP2101 on
  state or the codecs' analog side on ALDO1. The voltage itself was not read back; the REG82
  write returned OK at each sleep entry and the 54 timer wakes ran normally at 3.0 V.
- **Run R** (calibration): the four SD lines, each with a 10k pull-up to VCC3V3 and no card in
  the slot, were driven low and held through deep sleep (the PWR wake next morning read them
  low, so the hold lasted). That adds 4 × 3.3 V / 10 kΩ = 1.32 mA on VCC3V3, about 1.2 ± 0.1 mA
  from the battery (DCDC1 efficiency taken as 85–92 %; the resistor tolerance is not known).
  VBAT fell 7.0 ± 0.45 mV/h faster than in run P over the same hours, so **1 mA ≈ 5.8 mV/h**
  (±12 %) near full charge. With 8.8 mV per gauge percent this is about 1.5 mAh per percent,
  i.e. the cell behaves like about 150 mAh, close to the ~100 mAh two users measured for the cell
  sold with this board (Waveshare issue #6); the gauge agrees (≈ 1.45 against ≈ 0.73 %/h, about
  170 mAh). The deep-sleep floor of runs H, N and P is therefore **about 1.2 mA**, of which
  about 0.3 mA is R11; the rest, about 0.9 mA, is still unexplained. The LilyGo T-Watch S3
  (ESP32-S3R8 and AXP2101) is specified at 0.46–0.53 mA in deep sleep. A full discharge would
  measure the real capacity; it is not needed for comparing runs.
- **Run S**: the USB pads GPIO19/20 have no pull on the board and are RTC pads, which ESP-IDF
  leaves alone in deep sleep, so with USB unplugged they float at the USB PHY inputs. Isolating
  them (`rtc_gpio_isolate`) before deep sleep made no difference against runs N and P (within
  about 0.2 mV/h, about 0.03 mA). Giving them back at the start of each wake (`rtc_gpio_deinit`)
  restored the USB console on the next PWR wake; the log lines printed after the isolation
  ("Entering deep sleep") are lost.
- **Run T**: LilyGo enables the AXP2101 sleep mode (REG26 bit0) before deep sleep on the watches
  whose deep-sleep currents are the comparison (section 6). Set before every deep sleep and
  cleared at every wake, read back each time (`0x08 → 0x09`, and `0x09` again at the next wake),
  it made no difference against runs S and P over the same hours. The wakeup bit was never
  written; all 50 timer wakes and the PWR wake were normal. This was the last run with the old
  charger setting; later runs start from a fuller cell, so their slopes are not comparable with
  runs A–T (run R calibrates 4.05–4.11 V).
- **Run U**: the first run after a full charge with the new charger setting (AXP2101 section).
  At the flashing boot the charger reported "charger done" at 4159 mV with USB in. On battery,
  VBAT read 4161 mV after 5 min, 4154 mV after 55 min and 4135 mV after 3.4 h: the rest voltage
  one hour after unplugging is about 45 mV higher than with the old setting (4.10–4.11 V). The
  gauge stayed at 100 % for 1.9 h. The slope over 1–3.8 h is −7.6 ± 0.1 mV/h, steeper than runs
  S and T (−6.9) at 4.08–4.10 V. The firmware is the same as in H, so the difference is most
  likely the steeper open-circuit curve of the cell above 4.11 V, not a higher drain: if the
  floor is still about 1.2 mA, this range has about 6.3 mV per mAh against 5.8 in run R. On that
  assumption the 45 mV are roughly 7 mAh, a few percent of the cell; an estimate, not a
  capacity measurement. Runs from now on are compared with run U.
- Screening resolution: with 5 min samples and the dips removed (readings more than 3 mV below
  the fit, refitted until none is left), a 3 h window fits VBAT to about ±0.1–0.2 mV/h (about
  ±0.03 mA), provided the run starts near full charge and runs are compared over the same hours.
  Run S had several dips of 5–8 mV; the earlier 10 mV cut-off kept them and gave −6.1 ±
  0.4 mV/h, while runs N, P, Q and R give the same slopes with either cut-off.
- VBAT readings scatter by up to ~20 mV between neighbouring samples (single reading right after
  boot); use fits over many samples, not single values.

### Battery current measured with a meter [HW] (2026-11-19, v0.0.4 release build)

Method: a Mastech MY64 on its 20 mA DC range in series with the battery's positive lead (an
extension cable between the cell's MX1.25 plug and the board, the red wire cut), USB unplugged.
A clip lead bridges the meter while the watch boots or wakes (the meter's shunt would drop volts
at tens of milliamps); it is taken off only while the watch sleeps, read, and put back. Readings
with the bridge on are meaningless (the meter then carries only part of the current).

| State | Battery current |
|---|---|
| Off (AXP2101 off, PCF85063 on VCC-RTC) | **0.05 mA** (the 20 mA range resolves 0.01 mA) |
| Always-on, between minute wakes, the owner's brightness | **3.76 mA** |
| Always-on at 1 % brightness | **4.00 mA** |
| Always-on at 50 % brightness | **4.19 mA** |

- The off state matches the estimate of about 40 µA from the datasheets.
- **Brightness hardly matters in always-on**: 1 % to 50 % adds about 0.2 mA, within the spread of
  single readings (3.76 and 4.00 mA at low levels). Run V had found no visible cost of lit
  pixels either. The ~4 mA is the panel being on (controller and AMOLED supplies) on top of the
  board's sleep floor (about 1.1 mA from runs H/U, an estimate): about 3 mA for the panel, not
  separately measured.
- The minute wakes (about 0.25 s at tens of mA) add roughly 0.2–0.3 mA on average (estimate), so
  always-on averages about 4 mA; the slope estimate of runs F and V (about 3.2 mA) was about 20 %
  low. With the cell behaving like about 150 mAh (run R), always-on alone lasts about 35–40 h.
- **2026-12-20, always-on with Raise off: 4.3 mA** between minute wakes (the owner's reading; a Mastech MY68 on its mA
  position, an MTS102 switch as the bridge, the new HB532729ECW cell; brightness not noted). It is the base for the
  reading with Raise on, taken with the same rig. With the bridge closed the meter shows 0.01 mA: not a current of
  the watch.
- 2026-12-20, same rig, always-on off and Raise on (dark mode): **1.4 mA** with the panel off, the watch not moved;
  about **4 mA** while a look shows the face. Worn, the motion and still wakes (about one a second) come on top; their
  average is not measured.
- 2026-12-20, same rig, active mode with the display on: **36-40 mA**, fluctuating.
- 2026-12-20, same rig, µA position, off: **about 150 µA** after holding PWR for 6 s and **150-160 µA** after the
  firmware's own power-off, against 0.05 mA on 2026-11-19 with another meter, cell and build. The way of switching
  off makes no difference, so a long-press IRQ left latched by the hold is not the cause. The mA position reads
  the same, about 0.15 mA. Open: why it is more than the 0.05 mA of 2026-11-19.
- 2026-12-20, same rig, µA position, alarm sleep (an alarm was set, so the watch did not power off): **about
  1600 µA**. The meter's voltage drop on this position is large at such a current, so it is not comparable with the
  1.4 mA of the dark mode, read on the mA position.
- 2026-12-20, same rig, mA position, alarm sleep: **1.38 mA** before and **0.9 mA after a countdown had rung** (stopped
  by a tap, the same alarm still pending): about 0.5 mA less. Repeated after a 6 s power-off: about 1.4 mA,
  about 1.4 mA again after another wake without sound, about 0.9 mA after the countdown had rung. So the sound makes the
  difference, not the wake. Suspect (the register is not isolated): the ES8311 draws this at its power-on state, and the driver's start and suspend
  (`Sound::start`, `Sound::stop`) leave it in a lower one that lasts through deep sleep. `es8311_suspend()` writes more
  registers than run M did (among them 0x00, 0x12, 0x0E `0xFF`), and `es8311_open()` others (0x10, 0x11, 0x44).
  `Peripherals::quiesceOnce` therefore starts and suspends the codec once after each power-on, the amplifier off.
  **With it the alarm sleep reads 0.9 mA without any sound played**, and 0.9 mA again after a countdown had rung; the
  alarm still sounds (release build, 2026-12-20). All readings above this one were taken without it.
- 2026-12-20, same rig, the alarm sound playing: **60-80 mA**, fluctuating.
- 2026-12-20, the event log: with always-on and Raise off and no alarm pending, holding PWR for 6 s did not leave the
  watch off. Each press ended active mode with the firmware's power-off (REG21 software), and the next boot was by the
  PWR key: most likely the key, still held for the 512 ms of ONLEVEL, switched the AXP2101 on again. With an alarm pending the
  watch goes to sleep instead, and the 6 s hold works (REG21 PWR key hold). A short press switches it off.
- The same log shows boots by "battery insert" during the meter session, one at 22:11 and two later with the RTC's time
  lost: the rig interrupted the battery. Without the time no alarm is pending, so the watch powers off instead of sleeping.
- Not yet measured: always-on with Raise on, and the dark mode's average while worn.

## 5. Open Questions

1. Battery thermistor: the schematic has RP2 on TS, but the official AXP example disables TS
   ("no thermistor"). The eFuse value REG50 `0x12` already makes TS a fixed input that does not
   affect the charger, with its current source off [HW]; whether RP2 is fitted is unchecked.
2. QMI8658A CTRL9 handshake: does CTRL8.bit7 = 1 keep CmdDone off INT1 on this chip, as the A
   datasheet states?
3. Answered 2026-11-12 (QMI8658A section, motion check): at most 3 mg on a desk and at least
   21 mg on the wrist between readings 10 min apart; the first new sample comes 11 ms after the
   accelerometer is enabled. Longer wrist runs (sleep included) may still show rarer still phases.
4. Which other CO5300 settings lower the always-on panel current further (frame rate, partial
   mode)? With idle mode it was about 3.2 mA, of which about 1.5 mA was the deep-sleep floor
   (runs E and F, question 7, scaled with run R); with the idle pads held the floor is about
   1.2 mA (run H). Run V (≈ 3.2 mA, rough) showed no difference between a blank face and the
   faces with 1–5.5 % lit pixels, so the remaining cost does not come from the lit pixels.
5. Does Offset `0x76` (−10, MODE 0) bring the RTC drift near 0 ppm? Check with the guided test
   `clock` over several hours and days, and on the wrist (temperature).
6. Why does ES8311 0x0D = `0xF8` (PDN_VREF cleared) raise the sleep drain by about 30 mA
   (runs I to L), against the datasheet wording?
7. Which on-state load draws the remaining ~1.2 mA in deep sleep (runs H and R; about 0.4 mA
   of the ~1.5 mA of runs A, B and D came from idle pads; R11 takes about 0.3 mA)? It is on the main board (run P), and most or
   all of it is drawn on VCC3V3 (run Q). The pull-up lines are not held low in sleep: right
   after a PWR wake, before any driver touches them, GPIO0, 1, 2, 3, 14, 15 (I2C), 17, 38
   (touch INT) and 39 (RTC INT) read high, GPIO18 and 46 low [HW, 2026-11-09]. ESP-IDF v6.1
   powers down XTAL, RC_FAST, VDD_SPI, RTC_PERIPH and the digital domain in this configuration
   (EXT1 does not keep RTC_PERIPH on) and leaves only the RTC pads (GPIO0–21) unmanaged
   [ESP-IDF `sleep_modes.c`, `rtc_sleep.c`]. Candidates: the AXP2101 on-state current (not specified), the ESP32 sleep state (domains,
   clocks or the USB PHY kept on), the ES8311 digital supply, the QMI8658 and the KEYS pull-up R11
   (about 0.33 mA, section 1). Unlikely as the main part: the AXP2101 on state and the parts on
   ALDO1 (run Q). Ruled out: the panel module (run P), a card in the SD
   slot (none is fitted), the panel QSPI lines (run N), the panel's high-voltage supply running
   with ALDO2 off (REG10 off-discharge on, so DSI_PWR_EN is low), the AXP2101 ADCs and gauge
   (run O), the TS current source (off at power-on, REG50), the floating USB pads (run S), the
   AXP2101 backup charger (off, REG18 = 0x0A), the AXP2101 sleep mode (run T).
   Answered in part 2026-12-20: about 0.5 mA of it was the ES8311 in its power-on state (section 4, meter readings).
8. What is the real capacity of the cell (about 100–150 mAh in use against the 400 mAh label;
   issue #6)? The early charge termination (125 mA at power-on, now 25 mA; AXP2101 section)
   explains only a few percent: the rest voltage rose from about 4.10–4.11 V to about 4.155 V
   (run U). Measure the capacity with a full discharge at a known load.
9. Why does the touch controller raise no interrupt when LVGL is added with `buff_dma = true`
   and `sw_rotate = false` (Display section, M8)? Not needed while the BSP's flags are used.
10. Answered 2026-11-23 (section QMI8658): INT1 only toggles at each WoM event on this chip; a
    STATUS1 read does not reset it.

## 6. Sources

- Schematic: Waveshare repository, `hardware/schematic/ESP32-S3-Touch-AMOLED-2.06-Schematic-V1.0.pdf`
  (moved from `Schematic/` in October 2026, same file;
  https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06). As of 2026-11-10 neither the
  repository (examples, factory firmware source in `examples/factory`) nor the BSP
  (`waveshare/esp32_s3_touch_amoled_2_06` 2.0.0, the version used here) has deep-sleep or
  low-power code.
- Waveshare wiki: https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06
- QMI8658A datasheet Rev A: https://files.waveshare.com/upload/5/5f/QMI8658A_Datasheet_Rev_A.pdf
- QMI8658C datasheet Rev 0.6: Waveshare wiki, Resources section
- PCF85063A datasheet: https://www.nxp.com/docs/en/data-sheet/PCF85063A.pdf
- AXP2101 datasheet: https://files.waveshare.com/wiki/common/X-power-AXP2101_SWcharge_V1.0.pdf
- CO5300 datasheet: https://files.waveshare.com/wiki/common/Co5300_Datasheet.pdf
- FT3168 datasheet: https://files.waveshare.com/wiki/common/FT3168.pdf
- ES8311 datasheet rev 10.0: https://files.waveshare.com/wiki/common/ES8311.DS.pdf (user guide:
  https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf)
- ES8311 product brief rev 11.0 (DC characteristics, full-scale output): Everest Semiconductor
  "ES8311_PB.pdf"; local copies of all audio datasheets in the reference directory.
- NS4150B datasheet V1.1 (Nsiway, March 2021, Chinese): a copy in M5Stack's documentation files
  (LCSC's link returned a web page, not the PDF)
- ES7210 datasheet rev 21.0: https://files.waveshare.com/wiki/common/ES7210_DS.pdf
- ESP32-S3 sleep modes: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/sleep_modes.html
- SensorLib (QMI8658, PCF85063): https://github.com/lewisxhe/SensorLib
- XPowersLib (AXP2101): https://github.com/lewisxhe/XPowersLib
- Rust watch firmwares for this board (reference only): waveshare-watch-rs (infinition) and its
  fork by bourumir-wyngs
- Board issue #6 (deep sleep about 2.1 mA measured by a user with an INA228, firmware state not
  given; cell measured at about 100 mAh by two users from the charge energy, under 400 mWh):
  https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/issues/6. A Waveshare collaborator
  promised a low-power example in March 2026 without a date. One user claims that a charge
  termination current of 25–50 mA lets the cell charge fully; with 25 mA the rest voltage rose
  by about 45 mV, a gain of a few percent (run U), so the termination does not explain the small
  capacity. The
  thread also corrects GPIO13 to the panel TE line (not a panel enable) and names ALDO2 as the
  panel supply switch, as in section 1.
- Board issues #7 (PCF85063 INT reaches only GPIO39), #9 (touch cannot wake from deep sleep) and
  #30 (AXP2101 IRQ not connected) agree with the schematic reading in this file; #17 (AXP2101
  IRQ on GPIO35) is disputed by Waveshare and contradicts the schematic.
- Community firmwares for this board (S3Watch and OLEDS3Watch by joaquimorg, bind by xunicatt,
  waveshare-watch-rs) publish no sleep current (checked 2026-11-10).
- LilyGo T-Watch S3 (ESP32-S3R8 + AXP2101), deep sleep 0.46–0.53 mA, `LilyGoWatch2022::sleep()`:
  https://github.com/Xinyuan-LilyGO/LilyGoLib (`src/LilyGoWatchS3.cpp`)
- LVGL click and scroll: https://github.com/lvgl/lvgl/issues/2600 (a scroll cancels CLICKED),
  https://github.com/lvgl/lvgl/issues/9005 (PRESSED/RELEASED during a scroll).
- Wear OS touch targets (48 × 48 dp): https://developer.android.com/training/wearables/accessibility
