# Build options

The 5 W board is built with every band fitted. This page lists what is left to choose: the accessory port, the
loudspeaker, the internal microphone, two fallbacks, the solder jumpers, and the display modules that fit. The
development board v0.1 had many more options (two bands to add, the hybrid transmitter, a second TCXO footprint, supply
options, capacitive touch); its version of this page is in the tag `devboard-v0.1`.

<p>
  <a href="#as-it-comes"><b>As it comes</b></a> &nbsp;·&nbsp;
  <a href="#solder-jumpers"><b>Solder jumpers</b></a> &nbsp;·&nbsp;
  <a href="#options"><b>Options</b></a> &nbsp;·&nbsp;
  <a href="#display-modules"><b>Display modules</b></a> &nbsp;·&nbsp;
  <a href="#never-together"><b>Never together</b></a>
</p>

In the tables, **fit** means: solder the part in. **Leave out** means: do not fit it, or take it off a board that
has it.

## As it comes

| Area | Fitted |
|---|---|
| Bands | 80, 40, 20 and 10 m, each with its PA network, low-pass and band-pass; 11 m receive only (JP203 bridged) |
| 5 V supply | the linear regulator U101 |
| Pico supply | the Pico's own converter, which the firmware runs in PWM mode; U202, C201 and C202 not fitted, JP201 and JP202 open |
| Front rails | the synchronized buck U107 makes +5VF, U106 makes +3V3F; the linear fallback U105 with C118 is not fitted |
| Display | a 4″ SPI TFT module with resistive touch (ST7796S, MSP4021) in the socket J1005 |
| Audio | headphones on J1004, fed by the codec DAC over the buffer U1001; a microphone at J1002. Not fitted: the loudspeaker amplifier U1002 with its terminal J1006, and the internal electret MK1001 with C1016 ([options](#options)) |
| Reference | the TCXO X301, 3.2 × 2.5 mm |
| Accessory port | not fitted: the box header J903 on the bottom, at the front right, with U901 and its protection; fit it for an accessory such as the antenna tuner or an external PA ([options](#options)) |

313 of the 345 parts in the [BOM](osw-bom.csv) are fitted in the first build; the other 32 are marked DNP: the
accessory port (15), the loudspeaker amplifier (10), the internal microphone (2) and the fallbacks (5).

## Solder jumpers

| Jumper | As it comes | Connects | Change it |
|---|---|---|---|
| JP201 | open | 3V3_EN of the Pico to GND: its converter off | close together with JP202, when U202 feeds the Pico |
| JP202 | open | the output of U202 (3V3_EXT) to +3V3 | close together with JP201 |
| JP203 | bridged | TX11_EN to GND: transmitting on 11 m locked | cut only where transmitting on 11 m is allowed, or for tests into a dummy load |

- **Open jumpers** (JP201, JP202) are two pads with a gap. A blob of solder closes them, solder wick opens them
  again.
- **Bridged jumpers** (JP203) have a thin copper strip between the pads. Cut it with a sharp knife and check with
  an ohmmeter that the jumper is open. A blob of solder closes it again.

## Options

| Use case | Fit | Leave out | Jumpers |
|---|---|---|---|
| Accessory port, for the antenna tuner or an external PA | J903 (on the bottom), U901, F901, D904, R912–R917, C912–C916 | – | – |
| Loudspeaker of 8 Ω, in use while no headphones are plugged into J1004 | U1002, J1006, R1018–R1021, C1017–C1020 | – | – |
| Internal microphone, in use while none is plugged into J1002 | MK1001, C1016 | – | – |
| Linear front supply, if the buck shows up in the receiver | U105, C118 | U107, L102 | – |
| Pico on the LDO U202, its own converter off | U202, C201, C202 | – | JP201 and JP202 closed |
| 10 m, when the drain node measures up to 10 pF instead of the 7 pF assumed | – | C1131 (3.3 pF) | – |
| Transmitting on 11 m | – | – | JP203 cut, and 11 m enabled in the firmware settings |

- **Accessory port:** fit its 15 parts together. J903 goes on the bottom and is soldered from the top; with the plug
  on it the ribbon reaches about 15 mm below the board, so the columns under the board need about 20 mm. Nothing
  else on the board needs these parts ([front and accessory port](README.md#front-and-accessory-port)).
- **Loudspeaker:** fit its ten parts together, once the first board has shown that it works (28 December 2026). The
  headphones do not need them: their buffer is the second half of U1001, whose first half is the microphone amplifier.
  Both terminals of J1006 carry audio, so neither speaker wire may touch ground or the case. The lid of the
  [printed case](../CASE.md) has the place for a Visaton K 50 WP, 8 Ω.
- **Internal microphone:** without MK1001 and C1016 the radio needs a microphone at J1002. The rest of the microphone
  amplifier stays, as the jack uses it. Fitted, the electret needs a sound hole in the front of the case, at x ≈ 28.5 mm,
  just above the board; the [printed case](../CASE.md) has seven small ones there.
- **Linear front supply:** U105 (L78M05) turns ≈ 9 V times the front current into heat, in its own package, so
  U101 stays as cool as with the buck. Take U107 and L102 off: never both on +5VF.
- **LDO for the Pico:** fit it only if the Pico's converter still shows up in the receiver in PWM mode.
- **11 m:** the 10 m network gives 5.6–6.0 W there. Only where 27 MHz is allowed, or into a dummy load.
- **Pico 2 W:** it fits the same socket, as an experiment: WLAN in the radio, next to the receiver. Remote
  operation goes over USB and a computer at the radio ([architecture](../../docs/01-architecture.md#49-usb)). On the
  W, GPIO23 switches the radio chip, not the converter: the firmware sets the converter's mode through the radio
  chip (WL_GPIO1). The board keeps copper away from its antenna ([layout](LAYOUT.md#general-rules)). Test: listen
  on every band with WLAN on and off.

## Display modules

The socket J1005 takes the common red SPI TFT modules with 14 pins in this order: 1 VCC, 2 GND, 3 CS, 4 RESET,
5 D/C, 6 MOSI, 7 SCK, 8 LED, 9 MISO, 10 T_CLK, 11 T_CS, 12 T_DIN, 13 T_DO, 14 T_IRQ.

| Module | Fits | Notes |
|---|---|---|
| 4.0″ ST7796S, 480 × 320, resistive touch (MSP4021) | yes, planned | the front plate, the standoffs and the holes are drawn for it |
| 3.5″ ILI9488, 480 × 320, resistive touch (MSP3520) | electrically | another outline and other holes: it needs its own front plate |
| 2.4–3.2″ ILI9341 or ST7789, resistive touch | electrically | the same |
| Any of them without touch | electrically | pins 10–14 stay unused |
| Capacitive touch (FT6336 on I²C) | no | pins 10–14 carry no I²C since v0.2; v0.1 had it |

Before buying a module, check its pins 10–14 and that it runs on 3.3 V at pin 1: many of these modules carry a
regulator for a 5 V supply and a jumper (J1) that bypasses it.

## Never together

- **U105 with U107:** two sources on +5VF.
- **JP201 without JP202 and U202:** the Pico gets no 3.3 V. **JP202 without JP201:** U202 and the Pico's converter
  both drive +3V3.
