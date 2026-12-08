# Build options

Dev board v0.1 carries more than its first build needs: two more bands, the hybrid transmitter path, a second
footprint for the reference oscillator, supply options, a display with touch, a loudspeaker and an accessory port for
an external PA. This page says, for each use case, which parts
to fit or leave out and which solder jumper to close or open. The sheets of the
[schematic](osw-devboard/osw-devboard.pdf) carry the same notes, and the [BOM](osw-devboard/osw-devboard-bom.csv)
marks every part that the first build leaves out as DNP.

<p>
  <a href="#first-build"><b>First build</b></a> &nbsp;·&nbsp;
  <a href="#solder-jumpers"><b>Solder jumpers</b></a> &nbsp;·&nbsp;
  <a href="#use-cases"><b>Use cases</b></a> &nbsp;·&nbsp;
  <a href="#display-and-touch"><b>Display and touch</b></a> &nbsp;·&nbsp;
  <a href="#never-together"><b>Never together</b></a> &nbsp;·&nbsp;
  <a href="#a-sensible-order"><b>Order</b></a>
</p>

In the tables, **fit** means: solder the part in. **Leave out** means: do not fit it, or take it off a board that
has it. The jumper states are the ones after the change.

## First build

Fit every part that the BOM lists without DNP and none of the DNP parts, and leave the solder jumpers as the board
comes:

| Area | First build |
|---|---|
| 5 V supply | Linear regulator U101. The buck converter U102 is not fitted, JP101 open |
| Pico supply | The Pico's own converter, which the firmware runs in PWM mode. U202 not fitted, JP201 and JP202 open |
| Front rails | U105, U106 and the capacitors and test points of both rails not fitted, JP102 open: +5VF and +3V3F are off, so there is no TFT display and no loudspeaker |
| Display | An OLED (SSD1306, I²C) on J1001, which runs from +3V3. The [display parts](#display-and-touch) are not fitted, nothing on J1005 |
| Touch | Nothing fitted, JP1001 bridged 1–2 |
| Audio | Headphones on J1004 work from the start: their buffer runs from +3.3VA. The loudspeaker amplifier U1002 with its parts, the terminal J1006 and the internal electret MK1001 are not fitted |
| Reference | TCXO X301 (2.0 × 1.6 mm) |
| Bands | 20 m and 10 m. 80 m and 40 m are not fitted |
| 11 m | JP203 bridged: receive only |
| Hybrid | Not fitted: the whole sheet, and R302 and TP302 at the Si5351. The PA takes its phase from Si5351 CLK2 (TX_SRC low) |
| Accessory port | Not fitted |

The first board receives and transmits on 20 and 10 m, with headphones, the OLED, the encoder and the buttons,
microphone and key: 248 of the 392 parts in the BOM. Every extension below starts from it.

## Solder jumpers

| Jumper | Where | First build | Connects | Change it |
|---|---|---|---|---|
| JP101 | Rear left, next to U102 | open | the output of the buck converter (5V_BUCK) to +5V | close for the buck converter, with U101 left out |
| JP102 | Front right, at U105 and U106 | open | +5V to the front rail +5VF | close for the display and the loudspeaker without U105 |
| JP201 | Front left, next to U202 | open | 3V3_EN of the Pico to GND: its converter off | close together with JP202, when U202 feeds the Pico |
| JP202 | Next to JP201 | open | the output of U202 (3V3_EXT) to +3V3 | close together with JP201 |
| JP203 | Front edge, left of the microphone jack J1002 | bridged | TX11_EN to GND: transmitting on 11 m locked | cut only where transmitting on 11 m is allowed, or for tests into a dummy load |
| JP1001 | Right edge, next to the end of the display header | 1–2 bridged | pin 11 of J1005 to LCD_RST (1–2) or to the chip select of U1003 (2–3) | resistive touch: cut 1–2, close 2–3 |

- **Open jumpers** (JP101, JP102, JP201, JP202) are two pads with a gap. A blob of solder closes them, solder wick
  opens them again.
- **Bridged jumpers** (JP203, and 1–2 of JP1001) have a thin copper strip between the pads. Cut it with a sharp
  knife and check with an ohmmeter that the jumper is open. A blob of solder closes it again.

## Use cases

### Supply

| Use case | Fit | Leave out | Jumpers |
|---|---|---|---|
| 5 V from the linear regulator (first build) | U101 | U102, L101, FB101, C108–C111 | JP101 open |
| 5 V from the buck converter, for efficiency tests | U102, L101, FB101, C108–C111 | U101 | JP101 closed |
| Pico on its own converter (first build) | – | U202, C201, C202 | JP201 and JP202 open |
| Pico on the LDO U202, its own converter off | U202, C201, C202 | – | JP201 and JP202 closed |

- The buck converter switches at 1.1 MHz with spread spectrum, and its harmonics cover the whole 20 m band. It is
  there for efficiency tests; with it fitted, measure its harmonics on 20 and 10 m.
- Fit the LDO for the Pico only if the Pico's converter still shows up in the receiver in PWM mode.
- A Pico 2 W fits the same socket, as an experiment: WLAN in the radio, next to the receiver. Remote operation goes
  over USB and a computer at the radio ([architecture](../docs/01-architecture.md#49-usb)). On the W, GPIO23
  switches the radio chip, not the converter: the firmware sets the converter's mode through the radio chip
  (WL_GPIO1). The board keeps copper away from its antenna ([layout](LAYOUT.md#general-rules)). Test: listen on
  every band with WLAN on and off.

### Front supply

The TFT display runs from +3V3F, the loudspeaker amplifier from +5VF. U106 makes +3V3F from +5VF. +5VF comes
either from +5V through JP102 or from its own regulator U105. The capacitors and test points of a rail come with
its source: C118 with U105; C119–C121 and TP106 with U105 or JP102; C122, C123 and TP107 with U106.

| Use case | Fit | Leave out | Jumpers |
|---|---|---|---|
| No display, no loudspeaker (first build) | – | U105, U106, C118–C123, TP106, TP107 | JP102 open |
| Display and loudspeaker, +5VF from +5V | U106, C119–C123, TP106, TP107 | U105, C118 | JP102 closed |
| Loudspeaker only, +5VF from +5V | C119–C121, TP106 | U105, U106, C118, C122, C123, TP107 | JP102 closed |
| +5VF from its own regulator, when U101 runs too hot | U105, C118–C121, TP106; for the display also U106, C122, C123, TP107 | – | JP102 open |

With JP102 closed, U101 carries the front on top of its own ≈ 1.3 W (at 13.8 V, receiving):

- ≈ 2.0 W with the display dimmed, at room volume.
- ≈ 2.8 W with a bright display and loud speech: the limit for 4 cm² of copper. The layout gives U101 at least
  6 cm².
- ≈ 4.6 W with a steady tone at full volume. That trips its thermal protection, +5V drops, and the radio
  restarts.

While transmitting, U101's own share rises to ≈ 2.0 W (20 m) and ≈ 2.3 W (10 m): two more relays and the PA driver.
On 10 m a bright display then brings it to ≈ 2.8 W even with the loudspeaker muted.

If the case of U101 gets hotter than ≈ 100 °C, fit U105 and open JP102 again. U105 makes the same heat, but in its
own package: if it gets too hot, only the display and the loudspeaker go dark.

### Display and touch

J1005 takes the common red SPI TFT modules with a 14-pin header (ILI9341 or ST7789, 2.4–4″). Pins 1–9 are the
display, pins 10–14 the touch. Every TFT needs the [front supply](#front-supply) (U106, and JP102 closed or U105
fitted, with their capacitors) and the display parts: J1005, Q1001, R1022–R1024, R1027, C1021–C1023, and R209–R211
at the Pico. On the first build none of them is fitted, and nothing in this table.

| Module on J1005 | Fit | Leave out | JP1001 |
|---|---|---|---|
| TFT without touch, any size | front supply, display parts | R1025, R1026, R1028, R1029, U1003 | 1–2 |
| TFT with touch, touch not used | front supply, display parts | R1025, R1026, R1028, R1029, U1003 | 1–2 |
| TFT with resistive touch (XPT2046) | front supply, display parts, U1003, C1024, R1028, R1029, R1030 | R1025, R1026 | cut 1–2, close 2–3 |
| TFT with capacitive touch (FT6336) | front supply, display parts, R1025, R1026 | R1028, R1029, U1003 | 1–2 |

Pins 10–14 of the two kinds of module:

| Pin | Capacitive module | Resistive module | On the board |
|---|---|---|---|
| 10 | CTP_SCL | T_CLK | R1025 to I2C_SCL, or R1028 to the SPI clock of U1003 |
| 11 | CTP_RST | T_CS | JP1001: LCD_RST (1–2), or the chip select CS0 of U1003 (2–3) |
| 12 | CTP_SDA | T_DIN | R1026 to I2C_SDA, or R1029 to MOSI of U1003 |
| 13 | CTP_INT | T_DO | MISO of U1003. Unused with a capacitive module: the firmware polls its controller |
| 14 | SD_CS | T_IRQ | R1027 (one of the display parts) pulls it to +3V3F: it keeps the SD card of a capacitive module off. T_IRQ is not needed |

How it works:

- **Capacitive touch:** the touch controller FT6336 talks I²C, at 0x38. R1025/R1026 put it on I2C1, the bus of the
  port expander, and the firmware polls it.
- **Resistive touch:** the XPT2046 talks SPI. U1003 (NXP SC18IS606) is an I²C-to-SPI bridge on I2C1, at 0x28. The
  firmware hands it the SPI bytes over I²C, and it clocks them out on an SPI of its own at 455 kHz. The display SPI
  and the pins of the Pico stay as they are. The firmware polls the touch, so T_IRQ is not needed.
- **JP1001:** as the board comes, pin 11 sits on LCD_RST. That is the reset of a capacitive touch controller, and on
  a resistive module it holds T_CS high, so its touch stays off. For resistive touch, JP1001 moves pin 11 to the
  chip select of U1003.
- **Telling them apart:** the firmware can tell which kind is fitted from the address that answers on I2C1.
- **Before buying a module:** check that its pins 10–14 match one of the two columns above and that it runs on
  3.3 V at pin 1. Its MISO (pin 9) is not connected.

### Reference oscillator

Fit one oscillator only. X301 and X302 share their nets.

| Use case | Fit | Leave out | Output |
|---|---|---|---|
| X301, 2.0 × 1.6 mm (first build): Würth 830410004801 (IQD IQXT-602) or Epson TG2016SMN 25.0000M-MCGNNM0 | X301 | X302, Y301, R306, R308, R309 | R307 = 0 Ω |
| X302, 3.2 × 2.5 mm: Würth 830410011101 (IQD IQXT-604) or CTS 525L25010ITR (±1 ppm); pin 1 stays open | X302 | X301, Y301, R306, R308, R309 | R307 = 0 Ω |
| X302: TAITIEN TXEAADSANF-25.000000, a VCTCXO | X302; R306 = 10 kΩ and R309 = 8.2 kΩ, which hold its control input (pin 1) at 1.5 V | X301, Y301, R308 | R307 = 0 Ω |
| Another TCXO with a CMOS output | X301 or X302 | the other one, Y301 | R307 = 680 Ω, R308 = 330 Ω: ≈ 1.1 Vpp at XA |
| A TCXO whose pin 1 is an enable input without a pull-up | R306 | R309 | – |
| A crystal instead of a TCXO | Y301 | X301, X302, C304 | – |

- The five TCXOs named here have a clipped-sine output (≈ 1 Vpp): R307 = 0 Ω, and R308 stays out. C304
  (100 nF) couples the TCXO to XA, as in Figure 14 of the Si5351 datasheet.
- With the crystal, C304 stays out, so the tracks of the TCXO do not load XA, and the firmware sets the load
  capacitance of the Si5351 to the crystal's.

### Bands

| Use case | Fit | Then |
|---|---|---|
| 20 m and 10 m (first build) | K1121, K1221, K1321 and K1131, K1231, K1331 with their networks, low-passes and band-passes | tune L1121 and L1131 |
| Add 40 m | PA network K1111, C1111, C1112, L1111, C1113; low-pass K1211, C1211–C1214, L1211–L1213; band-pass K1311, L1311, C1311, L1312, C1312 | tune L1111 |
| Add 80 m | PA network K1101, C1101, C1102, L1101, C1103; low-pass K1201, C1201–C1204, L1201–L1203; band-pass K1301, L1301, C1301, L1302, C1302 | tune L1101 |
| 10 m, when the drain node measures up to 10 pF instead of the 7 pF assumed | – | leave out C1131 (3.3 pF) |

- **Tuning:** spread or compress the turns of the network inductor until the band gives 5 W at V_ENV = 11 V from
  one end to the other. The Value field of each toroid names its core and turns, for example "1.36µ T68-6 17t".
- 11 m is received through the 10 m filters. For transmitting there see [RF options](#rf-options).

### Audio

| Use case | Fit | Needs |
|---|---|---|
| Headphones (first build) | – | nothing: J1004 works from the start |
| Loudspeaker, 8 Ω | U1002, R1018–R1021, C1017–C1020, J1006 | +5VF ([front supply](#front-supply)). Both wires carry audio, neither may touch ground. A plug in J1004 turns the loudspeaker off |
| Internal electret microphone | MK1001, C1016 | nothing. It is in use while no microphone is plugged into J1002 |

### RF options

| Use case | Fit or set | Notes |
|---|---|---|
| Hybrid transmitter | the sheet Hybrid: U601–U605, R601–R611, C601–C612, TP601, TP602; and R302, TP302 at the Si5351 | when the Si5351 cannot carry the phase well enough (Si5351 quick test, first board), or to compare both paths. The firmware selects the limiter with TX_SRC high |
| Linear PA on the hybrid path | J601 (SMA), C613, with the hybrid | the QSE signal after its low-pass, for an external linear PA |
| External PA on the accessory port | keying: J902, Q902, C911, D905; I²C and +5 V: J903, U901, R912–R916, C912–C915, D904, F901 | keying up to 24 V and 0.2 A; draw at most 50 mA from J903 |
| Shield can over the limiter | SH601 (Würth 36103205 + 36003200) | when the limiter input has less than 63 dB of isolation from the PA output ([LAYOUT.md](LAYOUT.md#1-limiter-input-isolation-from-the-pa)) |
| Transmitting on 11 m | cut JP203, and enable 11 m in the firmware settings | only where 27 MHz is allowed, or into a dummy load. The 10 m network gives 5.8 W there |

## Never together

- **U105 with JP102 closed:** two sources on +5VF.
- **U101 with JP101 closed:** the linear regulator and the buck converter on +5V.
- **JP201 without JP202 and U202:** the Pico gets no 3.3 V. **JP202 without JP201:** U202 and the Pico's converter
  both drive +3V3.
- **R1025/R1026 with R1028/R1029:** the SPI of U1003 would drive I2C1.
- **JP1001 on 2–3 without U1003:** pin 11 floats, and with a capacitive module that is its reset. Set it back to 1–2.
- **X301 with X302, or a TCXO with Y301:** one oscillator only.

## A sensible order

1. **First build:** receive and transmit on 20 and 10 m, with headphones and the OLED.
2. **Display:** fit U106 with C119–C123, TP106 and TP107, the display parts and R209–R211, close JP102, plug in a
   TFT. Listen for its SPI clock in the receiver on every band; if it shows up, raise R209–R211 at the Pico to
   ≈ 100 Ω.
3. **Loudspeaker:** fit the amplifier U1002 with its parts and J1006. Watch U101: above ≈ 100 °C fit U105 and open
   JP102 again.
4. **Touch:** resistive or capacitive, as in [Display and touch](#display-and-touch).
5. **40 and 80 m:** once 20 and 10 m work.
6. **Hybrid:** if the Si5351 quick test or the first board shows that the Si5351 cannot carry the phase well
   enough, or to compare both transmitters.
7. **External PA:** the accessory port, once there is a PA to drive.
8. **As needed:** the internal electret, the linear PA output, the shield can, the buck converter, the LDO for the
   Pico, a crystal, 11 m.
