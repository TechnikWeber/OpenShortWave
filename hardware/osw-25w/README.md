# Hardware

**OSW v0.3: schematic of 21 December 2026, PCB placed on 22 December 2026 and routed on 23 December 2026, last changes
on 27 December 2026.** v0.3 makes the radio a 25 W transceiver: the polar transmitter stays inside the board, with one
EPC2052 GaN transistor and one LMG1020 driver per band under one heat sink, the class E networks behind it with a relay
at each output, and an envelope converter for 3 A.
The clocks, the MCU, the display and the front stay as on v0.2, and so does the receiver except for ten values
([what changed](#what-changed-from-v02)).
The first build receives on every band and transmits on 20 m and on 11+10 m; the stages of 80 and 40 m are drawn and
placed but not fitted ([build options](BUILD-OPTIONS.md)). The electrical rules check passes, the netlist matches the
design description, and the DRC finds no errors on the routed board. Stages, networks, filters, coupler, converter, heat
path and firmware limits are computed at 25 W with their component values
([sim/pa](../../sim/pa/README.md#25-w-for-board-v03), [sim/filters](../../sim/filters/README.md#board-v03-at-25-w)). The owner
decided on 21 December 2026 to order v0.3 directly, without v0.2. v0.2 (5 W, routed, Gerbers ready, never built) is
archived: the release [OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) has its schematic,
BOM, Gerbers, assembly drawing and 3D model, the branch `osw-5w` and the tag `osw-v0.2` its sources. The values of
v0.3 are first cuts, an expert review of the schematic is still to come, and nothing is built or measured yet.

<p>
  <a href="osw.pdf"><b>Schematic (PDF)</b></a> &nbsp;·&nbsp;
  <a href="LAYOUT.md"><b>Layout guide</b></a> &nbsp;·&nbsp;
  <a href="BUILD-OPTIONS.md"><b>Build options</b></a> &nbsp;·&nbsp;
  <a href="#bands"><b>Bands</b></a> &nbsp;·&nbsp;
  <a href="#front-and-accessory-port"><b>Front and accessory port</b></a> &nbsp;·&nbsp;
  <a href="#bill-of-materials"><b>BOM</b></a> &nbsp;·&nbsp;
  <a href="#libraries"><b>Libraries</b></a> &nbsp;·&nbsp;
  <a href="#open-points"><b>Open points</b></a>
</p>

![3D view of OSW v0.3 from above with every part, the display left out](images/osw-3d-allbands.png)

OSW v0.3 with every part, the stages of 80 and 40 m and the parts of the accessory port included, which the first
build leaves out ([osw-3d.png](images/osw-3d.png) shows the first build); the box header of the port sits on the
bottom. At the front right the heat sink lies on the four transistors, its fins up; behind it the four networks with
their lying T106 inductors and standing T68 chokes, at the rear right the low-pass bank. The 4″ display is left out
here so that the parts below it show; its four standoffs stand at H3, H5, H7 and H8. With the display on them, showing
the planned receive screen (a mockup, [firmware](../../firmware/osw/README.md#the-display)):
[osw-3d-display.png](images/osw-3d-display.png); straight from the front: [osw-3d-front.png](images/osw-3d-front.png)
([Front and accessory port](#front-and-accessory-port)). Every 3D model is in the repository, so the 3D viewer shows
the whole board, the display included, from a fresh clone ([Libraries](#libraries)). To turn in the browser, without
KiCad: the [3D model](https://technikweber.github.io/OpenShortWave/3d/) on the web page, with switches for the
bare board, its parts, the display, the heat sink (to see the four stages under it), the parts the first build leaves
out and the accessory port (hidden at the start), and buttons that put one of the six planned screens on the display.
It is published
from `main`; to see a change before it is merged, run `export3d.py` and `python3 -m http.server -d web`, then open
http://localhost:8000/3d/.

## What changed from v0.2

v0.2 (5 W, 10 December 2026) is archived
([release](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2), tag `osw-v0.2`). v0.3 (21 and
22 December 2026, decided by the owner in 36 numbered points, [NEXT.md](../../NEXT.md)) changes the transmitter and what it
needs:

- **25 W in polar:** four class E stages instead of one: 80 m, 40 m, 20 m and 11+10 m each have an EPC2052 (EPC,
  GaN, 100 V) with its own LMG1020 driver, whose return runs on its own track to the source bump next to the gate
  (Kelvin source). The three BS170 with the shunt capacitor C805 shared by all bands and the 74ACT244 are gone. The
  74AHCT08 U802 passes the clock CLK_TX only to the stage whose network relay is on; U805 makes +5VP for the drivers.
- **Drive that outlasts a reset:** U804 (74LVC1G17 with R805/C806) delays the drive's disable by 0.38–1.9 ms, so at
  a reset the drive runs on until V_ENV has fallen below 0.5 V. A drive that stops while V_ENV is up would drive the
  current of the chokes into the drain: 119–203 V from a 25 W carrier, against the 100 V of the EPC2052. R806 (1 kΩ
  since 22 December 2026) keeps the current into the inputs of the drivers below 2.7 mA while USB alone supplies the
  Pico and +5VP is off.
- **Heat sink:** a Fischer SK 04, 37.5 mm long, lies on the four dies over pieces of Würth WE-TGF gap pad, on five
  Würth WA-SMST spacers of 1 mm; only parts lower than 0.9 mm sit under it. U803 sits 2 mm in front of it, and the
  firmware estimates the junction from it ([heat path](../../sim/pa/README.md#heat-path-at-25-w)).
- **Networks:** every band has its own network at its drain, and the relay K11x1 sits at the network's output
  (both contacts in parallel) and joins it to PA_OUT, instead of at the drain. Series inductors on T106 cores lying
  flat, RF chokes on T68-2 with 23 turns, every capacitor C0G 200 V.
- **Low-pass:** T68 cores instead of T37 and T50, C0G 200 V: at 25 W the inductors lose 0.4–0.5 W, and up to 150 V
  stand on the capacitors into SWR 3.
- **Coupler and measurement tap:** R901/R902 24 Ω in 2512, C906 200 pF, R904/R906 10 kΩ with R918/R919 10 kΩ to
  ground (FWD 2.0 V at 25 W, full scale at 63–65 W); R908 4.7 kΩ in 2512 with R909 120 Ω, R911 1.2 Ω.
- **Envelope converter:** a half bridge of two N-channel PSMN7R5-30YLD with the UCC27282 (instead of the TC4428
  with a pair of SOT-23 transistors), Würth WE-HCI 22 and 15 µH, film capacitors of 1.5 µF and 330 nF, R703 20 mΩ
  (0.4 V/A, full scale 8.25 A), four 10 µF 1210 at the half bridge. It left the room under the display for a place
  next to the networks: the WE-HCI is about 12 mm high.
- **Input:** F101 holds 5 A (2920), the P-channel MOSFET Q101 replaces the diode D101 (0.1 W instead of 1.5 W at
  3 A); a supply of 13.8 V for 5 A.
- **Receiver (27 December 2026):** 470 Ω and 47 kΩ at the I/Q amplifiers (R403–R410) instead of 4.7 kΩ and 470 kΩ,
  and 150 pF (C413, C414) instead of 15 pF for the same bandwidth: the noise figure at the antenna falls from
  24–27 dB to 14–17 dB ([sim/qsd](../../sim/qsd/README.md)). KL7NA had pointed it out. The next revision of the 5 W board
  gets the same values.
- **Board ID (27 December 2026):** P00 of the port expander U203 lies on ground; on v0.2 all its free pins are open and
  read high. The firmware tells the two boards apart by it and transmits only with the table of the board it finds.
  P01 and P15 stay free for further boards.
- **Board:** 275 × 150 mm instead of 225 × 120 mm; the heat sink takes the front right corner, so H4 moves to the
  right edge, and the front spacers MP804 and MP805 of the heat sink are columns of the stack as well. Three more
  holes hold the rear (27 December 2026): H9 beside the antenna jack, H10 on the rear edge and H11 between the
  low-pass bank and the networks; a cable that pulls at the jack bent the board by 3–5 mm before, now by 0.05–0.16 mm
  ([sim/mech](../../sim/mech/README.md)). The accessory
  header J903 sits behind the controls, on the bottom: its ribbon goes straight down to the tuner under the radio.
  The first build leaves the port out (22 December 2026).
- **Firmware rules** that the hardware relies on: the drive stops only below 0.5 V of V_ENV, relays switch only at
  V_ENV = 0, no transmission below 10.5 V or above 16 V, a trip sets the converter to D = 0, tuning at 1 W
  ([firmware limits](../../sim/pa/README.md#firmware-limits-at-25-w)).

## What changed from v0.1

v0.1 was a development board: fitted for 20 and 10 m first, with assembly options to compare. v0.2 (10 December
2026) was the radio itself; v0.3 keeps these changes, except where the list above says otherwise:

- **Everything fitted:** all four bands, the display with resistive touch, the loudspeaker amplifier, the internal
  microphone and the accessory port. Not fitted are only two fallbacks, the linear front supply U105 and the 3.3 V
  regulator U202 for the Pico ([build options](BUILD-OPTIONS.md)).
- **No hybrid path:** the Si5351 is the phase source. The DAC buffers, the QSE, the limiter, the drive selector and
  the shield can are gone, and the DAC of the codec is free for the audio. Should the Si5351 not carry the phase
  after all, the tag `devboard-v0.1` has the hybrid.
- **Audio from the codec DAC** instead of PWM from GP20: R1015/R1016 halve its 4 Vpp, C1009 filters it, and the
  loudspeaker amplifier gets a gain of 3.
- **Front supply:** the synchronous buck U107 (TI LM63610-Q1) makes +5VF for the loudspeaker and the display. The
  Pico clocks it from GP4, so that its harmonics fall between the bands; the linear U105 stays as an unfitted
  fallback. The buck option of the main 5 V (U102) and the jumper JP102 are gone.
- **Display:** a 14-pin socket for the 4″ module with resistive touch, which stands on standoffs. Capacitive touch
  and the OLED header J1001 are gone. Since 11 December 2026 the socket is an elevated one (Samtec ESW-114-23,
  13.59 mm) and the standoffs are 17 mm long: the glass lies 22.65 mm above the board, 3.9 mm above the T68
  toroids, so that the front plate can be flat.
- **Low terminals:** J102 and J1006 are WR-TBL series 2141 (3.50 mm), 8.5 mm high instead of up to 18 mm
  (11 December 2026).
- **Accessory port at the front right (14 December 2026):** a 2 × 5 box header for a ribbon cable to an external
  PA, in the reserve at the front right. The RCA jack for keying and the terminal at the rear edge are gone
  ([front and accessory port](#front-and-accessory-port)).
- **TCXO:** one footprint, 3.2 × 2.5 mm, for the Würth 830410011101 or the CTS 525L25010ITR.
- **Test points** are bare SMD pads instead of Keystone loops, and no longer in the BOM.
- The KiCad project is called `osw` (`hardware/osw-25w/osw.kicad_pro`), no longer `osw-devboard`.

## Open it

1. Install KiCad 10 or newer.
2. Clone the repository.
3. Open `hardware/osw-25w/osw.kicad_pro`.

No library setup is needed. Every part comes from KiCad's standard libraries or from the project library in
[`lib/`](../lib/), which the project registers itself. The 3D models are in `lib/` as well.

If you don't have KiCad, read the [PDF](osw.pdf). After a change, export it again with
`python3 fab.py --docs` in `tools/schgen` ([BOM](#bill-of-materials)), or with File → Plot in the schematic editor.

## Sheets

| Sheet | Content |
|---|---|
| Power | Input 9–16 V (13.8 V, 5 A) with a 5 A polyfuse, a P-channel MOSFET against reverse polarity and a TVS. 5 V linear regulator for the Pico, the relays and the logic. Analog LDOs for +5VA and +3.3VA. Front rails for the loudspeaker and the display: +5VF from the synchronous buck U107, clocked by the Pico between the bands, with the linear U105 as an unfitted fallback; +3V3F from U106 |
| MCU | Raspberry Pi Pico 2, I²C port expander (TCA9555), housekeeping ADC (ADS1115) for PA current, input voltage, PA temperature and envelope voltage. Relay driver TBD62083A for the band relays, with pull-downs at its inputs, 11 m transmit lock JP203, series resistors of the display lines and of the front buck clock. Option: the 3.3 V regulator U202 for the Pico (not fitted) |
| Synthesizer | Si5351A with the 25 MHz TCXO X301 (3.2 × 2.5 mm) |
| Receiver | Diode clamp behind the band-pass bank, Tayloe detector with a Johnson-counter divider, I/Q difference amplifiers |
| Codec | PCM3060: 24-bit ADC for receive I/Q, DAC for the audio |
| Envelope | Envelope modulator: half bridge of two N-channel MOSFETs with the UCC27282 at 384 kHz, 4th-order LC filter with film capacitors, current sense (0.4 V/A) |
| PA | Clock gating 74AHCT08, the delay of the drive (U804), the gate driver rail +5VP (U805); one class E stage per band: EPC2052 with an LMG1020, RF choke on a T68-2; temperature sensor U803; the heat sink HS801 on five spacers |
| RF out | T/R relay, Bruene coupler for 25 W, measurement tap for the self-calibration. Accessory port for an accessory such as the antenna tuner or an external PA: a 2 × 5 box header with I²C behind a TCA4307, +5 V and TR |
| Front | Encoder, two buttons, microphone with PTT and an internal electret, key jack, headphones, the socket for a 4″ SPI TFT with resistive touch (through the I²C-SPI bridge U1003), loudspeaker amplifier |
| PA networks | Class E network of each band at its drain: shunt C, series C, series L on a T106 lying flat, output C; the relay K11x1 at its output joins it to PA_OUT |
| Low-pass | 7th-order Chebyshev low-pass of each band behind its relay K12x1, in the transmit and the receive path; T68 cores, C0G 200 V |
| Band-pass | Receive band-pass of each band behind its relay K13x1; the 10 m filter also covers 11 m |

How to read it:

- **Signals between sheets** run through sheet pins. The net label next to each pin on the overview names the
  signal.
- **Power rails are global**:
  - `+VIN`: protected input;
  - `+5V`: linear regulator U101;
  - `+5VA` and `+3.3VA`: analog LDOs;
  - `+3V3`: the Pico's own regulator;
  - `+5VF` and `+3V3F`: front rails for the loudspeaker amplifier and the display, from U107 and U106;
  - `+5VP`: the rail of the gate drivers and U802, from U805 (sheet PA).
- **Names ending in `_N`** are active low.
- **Parts that are not fitted** are marked DNP: on v0.3 the stages of 80 and 40 m and the accessory port in the
  first build, the snubber of the converter and two fallbacks. The BOM lists them in rows of their own, marked DNP.
  [Build options](BUILD-OPTIONS.md) says when to fit them.
- **Notes on each sheet** explain the choices. The [architecture](../../docs/01-architecture.md) and the
  [simulation report](../../docs/02-polar-simulation.md) give the reasons behind them.

## Bands

| Band | Relays | Class E network at 25 W: shunt C, series C, series L, output C | Low-pass cut-off |
|---|---|---|---|
| 80 m (3.5–3.8 MHz) | K1101, K1201, K1301 | 2.7 nF, 30 nF, 0.68 µH (L1101, 7 turns on T106-2), 3.3 nF; not fitted in the first build | 4.45 MHz, T68-2 |
| 40 m (7.0–7.2 MHz) | K1111, K1211, K1311 | 810 pF, 20 nF, 0.39 µH (L1111, 6 turns on T106-6), 1.5 nF; not fitted in the first build | 8.1 MHz, T68-6 |
| 20 m (14.0–14.35 MHz) | K1121, K1221, K1321 | 330 pF, 9.4 nF, 0.19 µH (L1121, 4 turns on T106-6), 830 pF | 17 MHz, T68-6 |
| 10 m (28.0–29.7 MHz) | K1131, K1231, K1331 | 4.7 pF, 4.4 nF, 0.095 µH (L1131, 4 turns on T106-17), 390 pF | 33 MHz, T68-6 |
| 11 m (26.965–27.405 MHz) | those of 10 m | the 10 m network; transmit locked (JP203), only into a dummy load | 10 m filters |

The networks are weighted to the segments used most: the bottom of 80 m, 11 m and 28.0–28.5 MHz. At V_ENV = 11 V
they give at least 25.2 W on 80, 40 and 20 m, 25–30 W from 26.965 to 29.0 MHz and 19.5 W at 29.7 MHz
([sim/pa](../../sim/pa/README.md#where-the-bands-are-used)).

- **Switching:** the TCA9555 drives a TBD62083A (U205, eight DMOS low-side switches), which switches monostable
  G6K-2 relays. BAND80…BAND10 select the low-pass and the band-pass of a band, in transmit and receive. PAN80…PAN10
  join the output of a band's network to PA_OUT, and through U802 they let the clock reach only that band's stage;
  they are energised only while transmitting. R212–R219
  (10 kΩ) hold the inputs of U205 at 0.3 V while the TCA9555 pins are still inputs with their 100 kΩ pull-ups
  (reset, BOOTSEL, before the firmware runs): every relay stays off.
- **Coil voltage:** the G6K-2 with a 5 V coil needs 4.0 V to operate at 23 °C, a little more with a warm coil.
  The DMOS driver drops about 0.2 V at the 42 mA of a BAND output (two coils; Toshiba gives the on-resistance only
  for 5 V at the input, 2 Ω typical and 3.25 Ω at most), so the coils get ≈ 4.6 V or more from the 4.8–5.2 V of
  U101. A Darlington ULN2803A drops 0.8–1 V: ≈ 4.2 V typical, 3.8 V at worst. Measure it on
  the first board (Open points).
- **No hot switching:** the firmware switches relays only with V_ENV at 0 and the drive off (PA_EN_N high). R205
  holds PA_EN_N high from reset until the firmware runs. For transmit: band relays set, K901 and PAN of the band on,
  wait for the contacts to settle (G6K-2: 3 ms, so 5 ms), then PA_EN_N low (the drive starts 0.4–0.8 ms later,
  through U804), and V_ENV only 1.5 ms after PA_EN_N. Back to receive: V_ENV to 0, PA_EN_N high once V_ENV is below
  0.5 V, the relays 2 ms after that. At a reset, the watchdog or flashing, R205 pulls PA_EN_N high and R701/R702 stop
  the converter at once; U804 keeps the drive running for at least 0.38 ms while V_ENV falls below 0.5 V in 0.12 ms,
  so the chokes never drive their current into a drain that has stopped switching.
- **11 m transmit lock:** JP203 ties TX11_EN to ground, and the firmware refuses to transmit on 11 m. Where 27 MHz
  is allowed, or for tests into a dummy load: cut JP203 (it can be soldered closed again), and enable 11 m in the
  firmware settings as well. The 10 m network gives 25–30 W there ([sim/pa](../../sim/pa/README.md)); the owner
  transmits on 11 m only into a dummy load.
- **SWR and heat:** up to SWR 3 the heat sets the limit, not the drain: at V_ENV = 11 V the drain stays at 89 V or
  below, against the 100 V of the EPC2052. The firmware estimates the junction as T(U803) + 19 K/W × the loss of the
  transistor and holds it at 125 °C in a long carrier: at the lower edges of 80 m and 11 m that leaves at least 13–15 W
  at SWR 1.2, 7–8 W at SWR 1.5 and 4 W at SWR 2, in the middle of the bands 19–22 W at SWR 1.5. SSB never reaches it. A
  trip sets the converter to D = 0 (within about 35 µs) and keeps the drive running until V_ENV is below 0.5 V; FWD
  below half of what V_ENV gives into 50 Ω trips as well (a failed transistor or a lost drive). No transmission below
  10.5 V or above 16 V ([firmware limits](../../sim/pa/README.md#firmware-limits-at-25-w)).
- **Tuning:** tune the series inductor of each band (L1121 and L1131 in the first build) to 25 W at V_ENV = 11 V
  across the band by spreading the turns; tune with 1 W into any load, with 5 W only below SWR 3.

## Front and accessory port

Added on 5 December 2026, fitted since v0.2.

![The board straight from the front, the display glass above the tallest toroid](images/osw-3d-front.png)

Straight from the front, without perspective: the lines mark the top of the display glass and of the tallest toroid,
and the top of the heat sink, which the view leaves out so that the parts behind it show
([`render3d.py`](../tools/schgen/render3d.py) takes their heights from the 3D models and checks them against the view).
The heat sink stands 26 mm high, 3.4 mm above the plate: its fins go up through a cutout of about 99 × 40 mm in the
plate, without a cover, and vent slots in the front wall of the case right in front of it let room air into the fins
(decided on 22 December 2026, [layout guide](LAYOUT.md#placement-of-v03-22-december-2026)).

- **No front panel board.** The display module plugs into the elevated socket J1005 (Samtec ESW-114-23-G-S, body
  13.59 mm) and stands on four 17 mm standoffs (Würth 970170321, M3, female at both ends) above the main board. Its
  glass lies 22.65 mm above the board: 3.9 mm above the tallest parts under the plate, the standing T68 toroids of
  the low-pass bank and of the RF chokes (≈ 18.8 mm with their winding), so that the top of the case is one flat
  plate; only the heat sink goes through it. The plate lies on the display and
  has a window for it; a 2 mm plate that holds the display flush in its window still leaves 1.9 mm over the
  toroids. The encoder and the two buttons sit lower and reach through it: the encoder with a shaft extension and a
  knob (its shaft ends 26.6 mm above the board), the buttons with a plunger and a cap each. The jacks stay at the
  front edge. The mechanics are planned from the module's drawing and get checked on the first module.
  `layoutcheck.py` checks the heights against the plate: every part outside the display and the heat sink stays
  1 mm below its underside, 19.65 mm under a 2 mm plate; the tallest are the T68 toroids at 18.8 mm. The film
  capacitors C704 and C705 stand 16.5 and 11 mm high, as Würth's parts do; `board.py` scales the KiCad models of
  their footprints, 21 and 15 mm high, to that.
- **Socket and standoffs:** the module board lies on the standoffs at 17 mm. The plastic of its header (2.5 mm)
  then ends 0.91 mm above the socket, and the pins, 5.84 mm below the plastic, go 4.9 mm deep into it; Samtec allows
  3.68 to 6.35 mm for the ESW. The socket's tails stick out 3.2 mm under the board.
- **Display socket J1005:** 1 × 14 pins in the order of the common red SPI TFT boards: 1 VCC (+3V3F), 2 GND, 3 CS
  (tied to GND), 4 RESET (from R1022/C1021, and from GPIO1 of U1003, next item), 5 D/C, 6 MOSI, 7 SCK, 8 backlight,
  9 MISO (not connected), 10–14 the touch (next item). Planned is the 4″ module with the ST7796S (480 × 320, MSP4021); the 3.5″ module with the
  ILI9488 (MSP3520) fits the same socket. SPI0 on GP2/GP3, D/C on GP5, the backlight on GP1 through the P-MOSFET
  Q1001 (low = on, PWM for dimming). R209–R211 (33 Ω) at the Pico damp the edges on the ≈ 33 mm to the socket; if
  the display clock shows up in the receiver, raise them to ≈ 100 Ω. Before buying a module, check its pins 10–14
  and that it runs on 3.3 V at pin 1.
- **Touch, resistive:** the XPT2046 on the module talks SPI on pins 10–14. The I²C-to-SPI bridge U1003 (NXP
  SC18IS606, at 0x28 on I2C1) makes an SPI of its own at 455 kHz: 10 T_CLK comes through R1028, 12 T_DIN through
  R1029, 13 T_DO goes to its MISO and 11 T_CS comes from its chip select SS0 through R1031 (1 kΩ, since
  22 December 2026: SS0 is high from the reset of U1003 on, also while USB alone supplies the Pico and the module
  has no supply). GPIO1 of U1003 (its SS1) resets the display through R1032 (1 kΩ, since 23 December 2026): the
  controller has no CS, so after a transfer cut short (a reset of the Pico in the middle of one) only a reset brings
  it back in step. The firmware sets GPIO1 to open drain and pulls it low for 10 ms at every start (0.3 V on RESET
  against R1022); until then it is high like SS0, and R1032 limits that current as R1031 does. The firmware polls
  the touch, so
  14 T_IRQ is not needed; R1027 pulls it up. R1030 is the pull-up the data sheet asks for on INT. The display SPI
  and the Pico pins stay as they are. Modules with capacitive touch (on I²C) are no longer provided for; modules
  without touch work.
- **Pins:** TR and the encoder push sit on P16 and P17 of the port expander U203, which leaves the Pico's pins to
  the display. R207 (10 kΩ) holds TR low against the internal 100 kΩ pull-up until the firmware runs, so neither
  the T/R relay nor an external PA switches at power-up. The Pico has no GPIO left for the interrupt output of
  U203: the firmware polls it. GP4 clocks the front supply (below).
- **Audio:** the left output of the codec DAC (VOUTL+, 4 Vpp full scale around 2.5 V) feeds the headphone buffer
  U1001. R1015/R1016 halve it to the 2 Vpp the buffer swings on 3.3 V, C1009 takes out the DAC noise above
  ≈ 32 kHz, and C1010 moves it from the codec's VCOM to VMID. Without a plug in the headphone jack J1004 its break
  contact passes the audio on to the loudspeaker amplifier.
- **Loudspeaker:** LM4871 (U1002), class AB with bridged outputs, gain 3 (2 × R1020/R1019): ≈ 0.56 W into 8 Ω at
  full volume, from +5VF. A class D amplifier would put its switching edges next to the receiver. Both terminals of
  J1006 carry audio: neither speaker wire may touch ground.
- **Internal microphone:** an electret MK1001 on the break contact of the microphone jack J1002, used while no
  microphone is plugged in; fitted since 10 December 2026. It sits at the front edge under the display: the front
  panel needs a sound hole in front of it, at x ≈ 28.5 mm, just above the board.
- **Front supply:** the synchronous buck U107 (TI LM63610-Q1, fixed 5 V, 1 A) makes +5VF from +VIN, so the
  loudspeaker and the backlight neither load the linear 5 V nor heat U101. U106 (AP7361C) makes +3V3F for the
  display from +5VF. FB103 with C124/C125 keeps the input current of the buck off +VIN.
  - **Clocked between the bands:** the Pico drives SYNC/MODE from GP4 with 150 MHz ÷ 70 = 2.1429 MHz (the
    datasheet allows 250–2200 kHz). With the clock the buck runs in forced PWM at exactly that frequency, so its
    harmonics n × 2.1429 MHz fall between the bands: 80 m lies between 2.143 and 4.286 MHz, 40 m between 6.429 and
    8.571, 20 m between 12.857 and 15.000, 11 m between 25.714 and 27.857, and 10 m between 27.857 and
    30.000 MHz. 10 m has the least room: 143 kHz below the band and 300 kHz above it.
  - **Without the clock,** while the Pico boots, it runs in auto mode at its own 2.1 MHz (RT on AGND), with fewer
    pulses at light load; an internal 100 kΩ holds SYNC/MODE low.
  - **Fallback, not fitted:** the linear U105 (L78M05) with C118 on the same rail, instead of U107 and L102; never
    both. It turns ≈ 9 V times the front current into heat, in its own package.
- **Accessory port behind the controls, on the bottom:** the box header J903 (2 × 5, 2.54 mm, Würth WR-BHD
  61201021621) takes a ribbon cable to an accessory such as the antenna tuner or an external PA; the RF goes on its
  own BNC cable. It sits on the bottom of the board (22 December 2026): in the stack the tuner sits under the radio
  and nothing goes on top of it, so the ribbon goes straight down. With the plug on it the ribbon reaches about 15 mm
  below the board, so the columns under the board need about 20 mm. On v0.2 the port sat at the front right
  (14 December 2026), where v0.3 has the heat sink.
  - **Not fitted in the first build:** the port is optional, so J903, U901, F901, D904, R912–R917 and C912–C916 are
    DNP. Nothing else on the board needs them (checked against the netlist); fit them all together when an
    accessory comes ([build options](BUILD-OPTIONS.md#options)).
  - **Pins:** 1 +5 V, 3 SDA, 5 SCL, 7 TR, 9 free, the even pins ground: every signal wire of the ribbon lies
    between two ground wires. The key of the box header lets the plug in one way only.
  - **I²C:** the TCA4307 (U901) separates the cable from the internal I²C bus: a shorted or stuck cable cannot
    block the radio, and the buffer frees a stuck bus with clock pulses. R915/R916 (100 Ω) and the TVS array D904
    protect the lines.
  - **+5 V** through the polyfuse F901 (0.1 A hold). Draw at most 50 mA there: U101 already runs warm.
  - **TR** is the logic level of U203 (P16), 3.3 V while transmitting, through R917 (1 kΩ) with C916 (1 nF C0G)
    to ground against RF: the PA keys itself from it. The firmware raises TR before it drives the PA and drops it
    after.
  - **Other PAs:** most amplifiers expect a contact to ground for keying; they need a small adapter on the ribbon
    (a transistor or a relay on TR, with their own supply). The band data on I²C is our own: other amplifiers
    switch their filters by RF sensing or by hand, or need an adapter for Yaesu BCD, Icom band voltage or
    Elecraft's serial data.
  - **Until 14 December 2026** the port sat at the rear edge: keying on an RCA jack (open drain, up to 24 V) and
    I²C and +5 V on a 4-pin terminal. The owner chose the minimal way: one ribbon cable to the PA.

## Libraries

What this project does:

- **KiCad's standard libraries come first.** Almost every part uses a symbol and footprint that ship with KiCad.
- **The project library [`lib/`](../lib/) holds the rest:**
  - `osw.kicad_sym` has twelve symbols:
    - `RaspberryPi_Pico_2`, a copy of the Pico symbol (the Pico 2 has the same pinout);
    - `LT6231`, with the standard dual op-amp pinout;
    - `TCXO_4pin`, a four-pad TCXO whose pin 1 is N/C or VC;
    - `LM4871`, `LM63610`, `TCA4307`, `TBD62083A`, `UCC27282` and `EPC2052`, which KiCad's libraries do not have;
      the TBD62083A is a copy of the ULN2803A, whose pins it shares; the EPC2052 has a pin SK of its own for the
      source bump next to the gate, the Kelvin source of the driver
      ([`tools/schgen/symbols.py`](../tools/schgen/symbols.py));
    - the power symbols `+VIN`, `+5VF` and `+3V3F`.
  - `osw.pretty` has 15 footprints:
    - `L_Toroid_T68_Vertical` and `T_Toroid_FT37_Coupler_Vertical` for the toroids that stand on the board, and
      `L_Toroid_T106_Horizontal` for the series inductors of the networks, which lie flat with both winding ends side
      by side at the gap of the winding (the standing T37 and T50 of v0.2 stay in its archive, tag `osw-v0.2`);
    - `EPC2052`, the land pattern of the die after EPC's data sheet; `Heatsink_Fischer_SK04_37.5mm`, the outline of
      the heat sink on the silkscreen and the fabrication layer, without copper or courtyard, so that the flat parts
      under it pass the DRC; `Mounting_Wuerth_WA-SMST-3.3mm_H1mm_GND`,
      KiCad's footprint of the WA-SMST spacer with its pad on GND;
    - `Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm`, KiCad's footprint of the G6K-2P-Y with 1.6 mm contact pads (K901);
    - `BNC_Wurth_60711002241501_Horizontal`, `RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm`,
      `TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal`, drawn from the Würth datasheets (the RCA jack and
      the 4-pin terminal of the former accessory port went on 14 December 2026);
    - `Samtec_ESW-114-23-x-S_1x14_P2.54mm_Vertical`, the elevated display socket, drawn from the Samtec drawing and
      its recommended PCB layout;
    - `Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm`, the 2.0 × 1.6 mm TCXO of v0.1, drawn from the
      [IQD datasheet](../datasheets/830410004801_IQXT-602.pdf); v0.2 does not use it;
    - `Jack_3.5mm_CUI_SJ1-3523N_Horizontal`, `Jack_3.5mm_CUI_SJ1-3524N_Horizontal` and
      `BarrelJack_Wuerth_6941xx301002`, copies of the KiCad footprints of the jacks that reach over the board edge.
      Their silkscreen ends 0.25 mm inside the edge and beside the notch of the 3.5 mm jacks; the body beyond the
      edge stays on F.Fab (15 December 2026, [`tools/schgen/footprints.py`](../tools/schgen/footprints.py)).
  - `osw.3dshapes` has the 3D models of these footprints (the toroids with their windings, Würth STEP models,
    simple models of the WR-TBL terminal, the display socket and the 2.0 × 1.6 mm TCXO), of the three library
    footprints that KiCad has no model for, and of the display module and its standoffs, which stand on J1005 and on
    the four holes of the display ([README](../lib/osw.3dshapes/README.md)).
  - `kicad-3dmodels` holds copies of the KiCad 3D models the board uses ([README](../lib/kicad-3dmodels/README.md)),
    so the 3D view needs no KiCad 3D library.
  - The project registers both in its own `sym-lib-table` and `fp-lib-table`, as `${KIPRJMOD}/../lib/...`. That
    path works wherever the repository is cloned. Nothing has to go into the global library tables.
- **The project files keep copies.** The schematic stores a copy of every symbol it uses, and the board stores
  every footprint. The project therefore opens complete even if a library changes or is missing. Taking a library
  change into the project is a deliberate step: Tools → Update Symbols from Library, or Update Footprints from
  Library.

When you add a part:

- **Not in KiCad's libraries?** Put it into `lib/` with Save As in the Symbol Editor or the Footprint Editor, and
  choose the library `osw`. Never point the project at a personal or global library: nobody else has it.
- **3D models** go into `lib/osw.3dshapes/` (own parts) or `lib/kicad-3dmodels/` (a copy of the KiCad model) and
  are referenced as `${KIPRJMOD}/../lib/...`.
- **Name parts after what they are** (package, size, pin count), like KiCad's own libraries.

## Bill of materials

[`osw-bom.csv`](osw-bom.csv) lists every part, grouped by value and
part number. What is already on hand or on its way for the first board: [PROCUREMENT.md](PROCUREMENT.md). The
fields of the symbols:

- **Manufacturer, MPN:** the first source. Würth Elektronik wherever they make the part: resistors and ceramic
  capacitors of the common values, electrolytic capacitors, inductors and ferrite beads, connectors, switches and
  the TVS diodes. Every other part names a standard part: the ICs, transistors, diodes and relays
  from their makers, Same Sky jacks.
- **Manufacturer 2, MPN 2:** next to a Würth part the standard part it stands for (for example the Yageo resistor),
  elsewhere a second source where the part is specific, such as the Amidon name of a core.
- **Generic, no MPN:** resistors and capacitors without a Würth part, 95 parts: 63 capacitors (57 of them C0G,
  above all the 200 V parts of the PA networks and the low-passes) and 32 resistors of thirteen values. R703 (20 mΩ,
  2512, 1 W) has no Würth part; Vishay's WSL2512R0200FEA is one that fits.
  - The Value field and the footprint say what they are.
  - Resistors: thick film, 1 %.
  - C0G capacitors: 5 % (3.3 pF ±0.25 pF, 6.8 pF ±0.5 pF), 50 V where the Value field names no voltage.
  - They are chosen when ordering, for example as LCSC parts for an assembly at JLCPCB, or taken from stock.
- **TCXO:** X301 (3.2 × 2.5 mm) is Würth 830410011101 (IQD IQXT-604), second source CTS 525L25010ITR. IQD's
  datasheets of the Würth parts are in [datasheets/](../datasheets/).
- Mounting holes, solder jumpers and test points (bare pads) are not parts.

Check before ordering: a few second sources of Würth capacitors follow the makers' ordering codes but were not
looked up one by one: CL21B334KBFNNNE, GRM3195C2A221JA01D and GRM3195C2A331JA01D. Make sure they exist before
ordering by them.

**Ordering notes (7 December 2026),** from checking the part numbers while ordering the first parts. Stock changes
daily: upload the CSV to the BOM tool of a distributor (Mouser, DigiKey) to see the stock of every line.

- **U205 TBD62083AFWG,EL** (Toshiba) instead of the ULN2803ADWR: TI discontinued the ULN2803A in SOIC-18 without a
  last-time buy (PDN 20220914000). Its successor ULN2803CDWR needs a SOIC-20 footprint and keeps the Darlington
  drop; the TBD62083AFWG has the pins and the package of the ULN2803A ([coil voltage](#bands)).
- **U402, U604 SN74CBT3253CDR** instead of the SN74CBT3253DR, which TI lists as obsolete: the same pins, 3 Ω
  instead of 5 Ω on-resistance, and 14 instead of 10 pF on the A port (switch off, typical). The 4 pF more at
  QSD_IN cost 0.02 dB at 29.7 MHz, the top of the 10 m band-pass (sim/filters model, detector as 50 Ω); 20 m and
  below see no difference.
- **U301 Si5351A-B-GTR,** exactly this part, from an authorised distributor (LCSC, DigiKey, Mouser), two or three.
  The Si5351A-B-GT in tubes is discontinued, the -GM is QFN, other suffixes come programmed. The MS5351M clone has
  the same pins and stands in only if no Si5351 can be had. Si5351 modules for the quick test may carry it as
  well: check the marking.
- **X301:** samples of Würth 830410011101 (and of the 830410004801 of v0.1) requested from Würth on 8 December
  2026. It still waits for stock; for now it comes only through IQD, at Würth from 2027. Until then X301 takes the
  CTS 525L25010ITR.
- **Relays:** G6K-2F-Y DC5 (twelve, surface mount) and G6K-2P-Y DC5 (K901, through-hole), factory
  lead times up to 32 weeks: order them first. Omron's component business has been Aratas since July 2026, and
  distributors list the same part numbers under Aratas.
- **EPC2052 and LMG1020** (Q811–Q841, U811–U841): chip-scale parts, a die with solder bars and a DSBGA with six
  balls at 0.4 mm; reflow only, no iron. Buy spares.
- **PSMN7R5-30YLD and IPD50P04P4L-11** (Q701, Q702, Q101): their values in the converter model come from
  distributor listings; check them in the data sheets.
- **Suffixes that matter:** 1N5711WS-7-F (without -F discontinued), LM4871MX/NOPB or LM4871M/NOPB (the types without
  /NOPB are discontinued), SJ1-3523N (the SJ-3523N is discontinued).
- **Changed on 21 December 2026** (check before ordering, [Resolved](#open-points)): D101 (v0.2), D103 and D701 are
  SMA parts, Vishay SSA34-E3/61T or Diodes B340A-13-F (Vishay's SS34-E3/61T, in the BOM until then, is SMC); U702 is an
  INA180A1IDBVR (gain 20) instead of the INA180A2IDBVR; L901 is new, Würth 74476420 (WE-GF 100 µH, 1210), and the
  Murata LQH32CN101K23L fits the same pads. A BOM exported before that date is out of date.

The toroid cores are not from Würth. Würth has no counterpart for the iron-powder and #61 cores, so T901 stays an
FT37-43 as well: all cores come from Micrometals/Amidon and Fair-Rite, the sources the winding data refer to.

Export it again after a change, together with the schematic as PDF, in `hardware/tools/schgen` with KiCad's Python;
kicad-cli then runs in English, whatever the language of the KiCad installed:

```sh
python3 fab.py --docs
```

## PCB

Four layers, 275 × 150 mm, net classes and design rules set up (the net class Gate, 0.3 mm, for the gate loops of
the stages); placed on 22 December 2026 and routed on 23 December 2026 (2939 tracks, 12.3 m, 1370 vias, 840 of
them ground; [routing](LAYOUT.md#routing-of-v03-from-22-december-2026)). The DRC finds no errors, no warnings and no
unconnected items (since 24 December 2026, when the silkscreen of the gate loops was cleaned up and the labels of v0.2
came over), and the schematic parity is clean; `layoutcheck.py --strict` passes, with every
critical way measured on the routed copper within its target. The parts sit in the floor plan of v0.3: the display over the front left, the
Pico behind it and the receiver at the rear edge as on v0.2 (114 mm from the front buck), the four stages under the
heat sink at the front right, their networks behind it and the low-pass bank at the rear right, the envelope
converter between the relay driver and the controls
([layout guide, placement of v0.3](LAYOUT.md#placement-of-v03-22-december-2026)). Blocks that v0.3 leaves as they
were keep their place from the routed v0.2 (`placement-v02.json`).

The [layer pictures](images/osw-layers.png) show the routed v0.3; its files for the board house come before it is
ordered. Those of the routed v0.2 are in its release
[OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) and on its tag
([its fabrication files](https://github.com/TechnikWeber/OpenShortWave/tree/osw-v0.2/hardware/fab)). The
[layout guide](LAYOUT.md) explains the floor plan, the stack-up and the rules, and where the layout is critical: above
all the four drain nodes and gate loops, the low-pass bank, the half bridge of the envelope converter, the front buck
and the clock lines.

## Checks

- **Electrical rules check:**

  ```sh
  kicad-cli sch erc --severity-all hardware/osw-25w/osw.kicad_sch
  ```

- **Design rules check of the board,** with parity against the schematic:

  ```sh
  kicad-cli pcb drc --schematic-parity --severity-all hardware/osw-25w/osw.kicad_pcb
  ```

- **Layout check,** what the DRC cannot check: the critical ways against their targets (straight from pad to pad
  until a net has tracks, then its tracks), the distance from the front buck to the receiver mixer, and the heights
  under the display and under the heat sink. In `hardware/tools/schgen`, with KiCad's Python like `board.py`;
  `--strict` also fails on a way longer than its target, for the routed board:

  ```sh
  python3 layoutcheck.py
  ```

- The workflow [`hardware.yml`](../../.github/workflows/hardware.yml) runs the ERC, the DRC and `layoutcheck.py` on
  every push that touches `hardware/`. ERC errors and warnings fail it, and so do DRC errors, parity differences, the
  distance from the front buck to the receiver mixer and the heights under the display. Since v0.3 is routed
  (23 December 2026), `ROUTED` in the workflow is `"true"`: unconnected items and a critical way over its target fail
  it as well, and the layout check runs with `--strict` (on v0.2 since 15 December 2026). For a board that is placed
  but not routed yet, `"false"` lets the unconnected items pass. The schematic PDF comes out as an artifact.

## Fabrication files

**`fab/` stays empty until v0.3 is ordered:** the files of v0.2, routed on 15 December 2026, are in its release
[OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) and on its tag
([its `fab/`](https://github.com/TechnikWeber/OpenShortWave/tree/osw-v0.2/hardware/fab)). Everything below describes how
they are written and ordered; v0.3 is ordered the same way, on 275 × 150 mm and with ENIG.

`fab/` holds the files for the board house, written by [`tools/schgen/fab.py`](../tools/schgen/fab.py) with
kicad-cli (in `hardware/tools/schgen`, with KiCad's Python like `board.py`, KiCad closed):

- `fab/gerbers/`: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the
  job file), the drill files (plated and non-plated holes apart) and the drill map;
- `fab/osw-v0.3-gerbers.zip`: the same files in one zip, for the upload, named after the version in the revision of
  the board (`0.3-draft` gives `osw-v0.3`); `fab.py` removes the zip of an earlier revision;
- `fab/osw-pos.csv`: the position file of the fitted parts (mm, both sides, without the DNP parts);
- the [bill of materials](#bill-of-materials) `osw-bom.csv`, exported again.

kicad-cli runs in English there, whatever the language of the KiCad installed (a temporary KiCad configuration that
sets only the language; the user's own settings stay untouched), so Windows and Linux write the same files.

To order the board, upload its zip (v0.2: `osw-v0.2-gerbers.zip`,
[download](https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-v0.2/osw-v0.2-gerbers.zip))
and choose, at JLCPCB for example:

- **4 layers, 1.6 mm, stack-up JLC04161H-7628:** the track widths are computed for it
  ([layout guide](LAYOUT.md#stack-up-and-layers)); the job file names the same stack-up;
- **surface finish ENIG,** as in the board setup of v0.3: flat pads for the bumps of the EPC2052 and the LMG1020
  (v0.2: HASL lead-free); outer copper 1 oz, inner 0.5 oz (the standard);
- **vias tented** (the Gerbers cover them with solder mask), no via-in-pad filling needed: no via hole lies in an
  SMD pad except the thermal vias in the pads of U101 and U107 and one in the large pad of D101;
- the smallest hole 0.3 mm, the narrowest track and gap 0.15 mm, the slots of the jacks in the drill file:
  all in JLCPCB's standard range;
- assembly: none, the first board is assembled by hand; the position file and the BOM are there for an assembly
  service.

**Cost:** five bare boards of v0.2 (225 × 120 mm, HASL) cost 41 $ at JLCPCB in December 2026, plus 12 $ shipping
with Global Standard Direct Line and 15 $ customs for a delivery to Germany, 68 $ in all. v0.3 is larger and has ENIG;
its price comes once it is routed. If the owner orders five, four are to give away: if you want one,
[open an issue](https://github.com/TechnikWeber/OpenShortWave/issues).

Write the files again after every change of the board, and look at them in KiCad's Gerber viewer or the board house's
preview before ordering.

**Releases:** a board that is ready is tagged `osw-vX.Y` (an annotated tag; its first line is the title of the release,
the rest its text). The workflow [`release.yml`](../../.github/workflows/release.yml) then builds the release from the
tagged files in the KiCad container: it checks that the tag matches the revision of the board and that the ERC and the
DRC pass with every item connected, runs `fab.py`, and attaches the Gerbers as a zip, the BOM, the position file, the
schematic and the assembly drawing as PDFs, the 3D model as STEP and GLB, and `SHA256SUMS`. Versions 0.x come out as
pre-releases. [OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) is the first.

[`tools/schgen/layers.py`](../tools/schgen/layers.py) draws the four copper layers as pictures for a look over the routing
without KiCad (`images/osw-layer-*.png`, the overview [`images/osw-layers.png`](images/osw-layers.png); with KiCad's
Python like `fab.py`): those of v0.3 since it is routed (23 December 2026), those of v0.2 on its tag
([`osw-layers.png`](https://github.com/TechnikWeber/OpenShortWave/blob/osw-v0.2/hardware/images/osw-layers.png)).

## How the draft was made

Scripts in [`tools/schgen/`](../tools/schgen/) generated the first version:

| File | What it does |
|---|---|
| `gen.py` | created the project and the project library; the footprints come from `footprints.py` |
| `design.py` | plain-text list of every part and connection, with the notes of each sheet |
| `sheets.py` | where each part and wire goes on its sheet |
| `redraw.py` | draws the sheets from both; `--lint` lists estimated overlaps |
| `symbols.py` | adds the symbols of the LM4871, the LM63610, the TCA4307, the TBD62083A and the front rails to the project library, and makes the TCXO output passive |
| `check.py` | compares the netlist that KiCad exports with `design.py`: 237 nets, no difference |
| `board.py` | prepares the PCB: outline, stack-up, net classes, rules, zones, placement, text sizes; keeps the designators placed in KiCad in `designators.json`; the blocks v0.3 leaves as they were keep their place from the routed v0.2 (`placement-v02.json`) |
| `update.py` | takes the changes of the schematic onto the routed board, as F8 does in the PCB editor: values, fields, marks, nets, new and removed parts; without `--apply` it only shows them |
| `floorplan.py` | draws the floor plan figure of the layout guide (`floorplan25.py`: the proposal of 21 December 2026 for v0.3) |
| `layoutcheck.py` | checks the board against the layout guide: the critical ways against their targets, the distance from the front buck to the receiver mixer, the heights under the display and under the heat sink |
| `footprints.py` | draws the toroid footprints (standing, and the T106 lying flat), the EPC2052, the outline of the heat sink, the Würth BNC jack, encoder and screw terminals, the Samtec display socket and the 2.0 × 1.6 mm TCXO from their datasheets, and writes the 3D models of `toroid3d.py` and `parts3d.py` |
| `toroid3d.py` | 3D model of every toroid with its own number of turns |
| `parts3d.py` | 3D models of the fuse, the two TCXOs and the DSBGA of the LMG1020, which the KiCad library has none for, of the EPC2052 and the heat sink, of the WR-TBL terminal and the display socket, and of the 4″ display module (after its drawing) and its 17 mm M3 standoffs |
| `render3d.py` | the four 3D images: from above as fitted and with every part fitted, both without the display, with every part and the display from the front left, the planned receive screen on it, and the right part as fitted straight from the front with the heights of the display glass, the tallest toroid and the heat sink |
| `screen3d.py` | the screen on the display for `render3d.py`: a second render of the view, with the active area of the display pure green, shows where it is; the picture goes into its four corners through a homography |
| `layers.py` | the four copper layers as pictures (`images/osw-layer-*.png` and the overview `osw-layers.png`), for the README and the blog |
| `fab.py` | the files for the board house ([fabrication files](#fabrication-files)); with `--docs` only the BOM and the schematic as PDF |
| `export3d.py` | the models of the [3D view](https://technikweber.github.io/OpenShortWave/3d/) on the web page (`web/3d`): the bare board, its parts as fitted, the display module, the heat sink, the parts the first build leaves out ("all bands") and the accessory port, each a GLB file of its own that the viewer shows or hides; with the display go the corners of its active area and the six planned screens of the firmware, which the viewer lays onto it. It merges the parts of KiCad's export into one mesh per colour and compresses it, 2 MB for the parts and 1 MB for the board. The workflow `flasher.yml` exports and publishes them on every change of the board or of the planned screens; they are not in the repository |

The scripts are the source of the schematic: changes go into `design.py` and `sheets.py`, and `redraw.py` writes the
sheets again. The board has been its own source since it was routed (23 December 2026): changes go into
`osw.kicad_pcb`, in KiCad or with the router ([LAYOUT.md](LAYOUT.md#working-on-the-board)), and `board.py` does not
run again, because it would build the board without the routing. Both scripts refuse to overwrite edits made in KiCad
(`board.py` except the designators, which it keeps relative to their footprint), and they refuse while KiCad has the
project open. They run in the KiCad container or, on Windows, with the Python of the KiCad installation.

## Open points

Before ordering:

1. **Relays:** computed from Omron's isolation curve (66 dB at 10 MHz, 50 dB at 56 MHz, ≈ 0.09 pF from contact to
   contact), for the layout of v0.2; on v0.3 the low-pass bank and K901 sit as on v0.2. Measure both couplings on
   the first board. The four low-pass relays add ≈ 0.35 pF across the
   low-pass, within its budget of ≈ 1 pF, so one relay per filter is enough
   ([sim/filters](../../sim/filters/README.md#coupling-around-the-low-pass), [LAYOUT.md](LAYOUT.md) spot 7). K901 lets
   the PA output reach the receiver 7–8 dB (20 m) to 1.5–2 dB (10 m) below the measurement tap; that is linear, and
   the calibration takes it in ([sim/filters](../../sim/filters/README.md#k901-while-transmitting), spot 9).
2. **Footprints drawn from datasheets:** the toroids (T68 standing, T106 lying flat, the FT37 coupler), the EPC2052,
   the Würth BNC jack, encoder and the screw terminals. Print them at 1:1 and put the parts on them, the heat sink
   on its five spacers included. The box header J903 uses KiCad's `IDC-Header_2x05_P2.54mm_Vertical`: check the
   WR-BHD on that print as well. The pad ring of KiCad's WA-SMST footprint reaches the 4.4 mm non-plated hole in its
   middle; a rule in `osw.kicad_dru` allows it. Check it with the board house's DFM check.
3. **Expert review:** a review of everything critical for operation (5 December 2026: every pin against its net,
   the states at power-up, the envelope stage) found two faults in the envelope stage, both fixed (Resolved,
   below). An expert still checks the schematic.
4. **TCXO phase noise:** IQD gives maximum values only: −111, −135 and −145 dBc/Hz at 100 Hz, 1 kHz and 10 kHz
   ([datasheets](../datasheets/)). Typical values or a measured plot at 25 MHz and 3.3 V are requested from Würth
   (8 December 2026). Even at the maximum the TCXO's share in the LO on 10 m is ≈ −134 dBc/Hz at 1 kHz: within the
   PLL bandwidth its noise reaches the output frequency f raised by 20·log(f/25 MHz). A signal of S9+40 dB 1 kHz
   away then adds ≈ −134 dBm in 2.4 kHz, below the noise of a quiet 10 m band (≈ −120 dBm); the transmitter is not
   affected. If the part turns out clearly worse, another 3.2 × 2.5 mm TCXO fits the same pads.
5. **U107 pad:** the exposed pad of KiCad's footprint (copper 3.4 × 5 mm, mask opening 2.46 × 2.31 mm) follows
   TI's land pattern of the package (PWP0016K in the datasheet: opening 2.46 × 2.30 mm). TI asks for at least
   4 × 3 thermal vias of 10 mil under the pad; the routing adds them with the board's 0.3 mm drill, tented.
6. **Display mechanics:** the socket J1005, the standoffs and the holes for the module are planned from the
   module's drawing (4″, 108 × 61.7 mm, holes 102.0 × 54.9 mm apart). Measure a module before ordering, above
   all the pins of its header below the plastic: the 17 mm standoffs leave them 4.9 mm in the socket, and Samtec
   wants at least 3.68 mm.
7. **MOSFETs of the converter and the input:** the values of the PSMN7R5-30YLD and the IPD50P04P4L-11 in the model
   come from distributor listings ([sim/pa](../../sim/pa/README.md#envelope-converter-and-supply-at-25-w)); check them
   in the data sheets.

On the board:

1. **Class E stage:** tune L1121 and L1131 (L1101 and L1111 in the full build) to 25 W at V_ENV = 11 V and
   measure AM-AM and AM-PM through the receiver.
2. **Drain of 11+10 m:** the output capacitance of the EPC2052, its tracks and the heat sink are the shunt
   capacitance of the network; C1131 (4.7 pF) only trims it.
3. **Heat:** measure the gap under the heat sink at assembly (0.35–0.45 mm). Then a long carrier on 11 m into a
   dummy load; compare U803 and the heat sink with the model
   ([sim/pa](../../sim/pa/README.md#heat-path-at-25-w)).
4. **Front buck:** check that U107 follows the clock (2.1429 MHz at SW_5VF), and look in the receiver for its
   harmonics next to the bands: 4.286 MHz above 80 m, 27.857 and 30.000 MHz around 10 m. The datasheet does not
   say whether the part dithers its clock (±5 % spread spectrum) while it is synchronized; dithered, the 13th and
   14th harmonics would sweep into 10 m. If the buck disturbs, fit U105 and C118 instead of U107 and L102.
5. **Codec:** the PCM3060 runs at 93.75 kS/s (SCKI 24 MHz from the USB PLL, 256 fs), its ADC as I²S master and the
   DAC, which carries the audio, on the same clocks. Check the level at the headphones (≈ 2 Vpp at full scale) and
   the noise of the DAC there.
6. **Display:** listen for the SPI clock in the receiver, on every band; if it shows up, raise R209–R211.
7. **Envelope stage:** first without the PA (PA_EN_N high), with a load resistor of about 4 Ω (≥ 50 W) from VENV
   (TP702) to GND, about the DC load of a stage at 25 W (3.1–4.3 Ω, [sim/pa](../../sim/pa/README.md)): the step
   response and its overshoot, the ripple at 384 kHz, the edges at the switch node (TP701; fit the snubber R709/C712
   if they ring), the delay from the PWM at GP14 to V_ENV, and the efficiency. Then with the PA: two-tone IMD3 and
   IMD5 through the receiver.
8. **Relay coils:** with a band selected, measure the voltage across an energised coil (A1 to A2): the G6K-2 needs
   4.0 V to operate, and with the TBD62083A ≈ 4.6 V or more are expected ([Bands](#bands)).
9. **Delay of the drive:** at a reset (SW201) with the PA enabled, DRV_DIS (TP802) must follow PA_EN_N by at least
   0.38 ms; measure it before the first carrier.

Resolved (up to 21 December 2026 for v0.1 and v0.2; where v0.3 differs, the entry says so, and the last entry is
v0.3):

- **Würth parts:** Würth Elektronik is the first source wherever they make the part, the part planned before the
  second ([BOM](#bill-of-materials)). The RF choke L801 is an FT50-61 with 15 turns instead of an FT37-43: the #43
  material is lossy at 14 MHz and nears saturation at the 0.6 A DC of the PA.
- **RF at the jacks:** 1 nF C0G from each microphone and key line to ground, directly at the jack (C1012–C1015).
- **TCXO (10 December 2026):** one footprint, 3.2 × 2.5 mm. X301 is the Würth 830410011101 (IQD IQXT-604),
  second source CTS 525L25010ITR; pin 1 stays open on both. The 2.0 × 1.6 mm footprint of v0.1, the crystal and
  the VCTCXO options are gone. R307 (0 Ω) leaves room for a series resistor, should the edge at XA need one.
- **C304 = 100 nF** (8 December 2026): the TCXO drives XA through 100 nF, as in Figure 14 of the Si5351 datasheet
  (1 Vpp at 25 or 27 MHz through 0.1 µF, XB floating) and as Würth advised. At 25 MHz the 10 nF before would have
  done as well (0.64 Ω against 0.06 Ω); 100 nF is the value of the reference circuit and sits in the 100n line of
  the BOM.
- **5 V supply:** a linear regulator (U101), because the harmonics of a free-running buck converter cover the whole
  20 m band. The front rails, which carry the loudspeaker and the backlight, get the synchronized buck U107
  (10 December 2026), whose harmonics fall between the bands.
- **Class E stage and envelope filter (v0.2):** simulated with their component values on every band: at least 5 W at
  V_ENV = 11 V across 80, 40, 20 and 10 m, at 80–84 % drain efficiency. The envelope filter, retuned for 20 Ω, also
  works with the 16–19 Ω of the band networks ([sim/pa](../../sim/pa/README.md)).
- **Bands (4 December 2026):** 80, 40, 20 and 10 m on the board, in a relay-switched bank, instead of plug-in band
  modules: no connectors in the RF path, and fewer sources of error. 11 m is received through the 10 m filters.
  v0.1 was fitted for 20 and 10 m first; v0.2 fits all four.
- **Standing toroids (4 December 2026):** both winding ends on pads under the core; the board shrank from 250 × 130
  to 225 × 120 mm.
- **One relay per filter:** its contact-to-contact coupling stays within the budget of the low-pass (Open points,
  item 1).
- **Heat and SWR (v0.2):** no heat sink. The firmware limits the drain peak per band and the average loss of the
  stage. v0.3 has a heat sink and limits the junction ([Bands](#bands)).
- **Front and accessory port (5 December 2026):** display header, loudspeaker amplifier, internal electret option,
  front supply and the accessory port for an external PA ([above](#front-and-accessory-port)). Since v0.2 all of it
  is fitted; the touch is resistive only, through the I²C-SPI bridge U1003.
- **Generic passives (5 December 2026):** resistors and capacitors without a Würth part carry no MPN; they are
  chosen when ordering ([BOM](#bill-of-materials)).
- **Envelope stage at power-up (review of 5 December 2026; v0.3 has the UCC27282, which needs both inputs high to
  do anything wrong and refuses that, with the same pull-downs R701/R702):** U701 is a TC4428, whose channel A inverts:
  ENV_PWM_H high turns the P-FET on. R701 and R702 (4.7 kΩ) hold both inputs low, so both FETs stay off without
  power, in reset and while the Pico boots. Before, R701 pulled the P-FET input up to +3V3 against the pull-down
  that the RP2350 switches on at reset: 1.1–1.5 V, between the input thresholds, and +3V3 comes up after +VIN. The
  P-FET could switch on, and V_ENV would ring up to ≈ 29 V without a load, above the 26 V that U702 tolerates.
  4.7 kΩ also cover the input leakage of RP2350 erratum E9 (up to 120 µA: below 0.6 V).
- **Load lost while transmitting (review of 5 December 2026):** a reset, the watchdog or flashing switches the
  driver and the half bridge off at once. The current in L702 then charges the filter up to ≈ 29 V. D701 (SS34)
  clamps VENV_F to +VIN, to ≈ 14 V; while the stage runs it never conducts (V_ENV ≤ 11 V). C704, C705 and C804 are
  rated 50 V. R804 holds CLK_TX low while the Si5351 output is off.
- **Calibration level (review of 6 December 2026):** with R911 = 51 Ω the tap brought −29.7 dBm to the detector at
  5 W, and up to −24.3 dBm on 10 m with K901, above the codec's full scale. R911 = 2.7 Ω, chosen by the owner,
  puts the tap 85 dB below the antenna line and lowers the K901 leak by the same 19.7 dB: −49 to −44 dBm at the
  detector ([sim/filters](../../sim/filters/README.md#level-during-the-self-calibration)), 15.5 dB (10 m) to 18.2 dB
  (80 m) below full scale with the resistors of 27 December 2026
  ([sim/qsd](../../sim/qsd/README.md#the-self-calibration)).
- **D102 (review of 6 December 2026):** SMBJ16A (Würth 824520161) instead of the SMBJ18CA. The SMBJ18CA conducts
  1 mA only at 20.0–22.1 V, so a slow overvoltage could pass the 22 V absolute maximum of the TC4428 (U701) and the
  ±20 V gate limit of Q701, both on +VIN. The SMBJ16A conducts from 17.8–19.7 V and still stands off the 16 V of the
  input range. Unidirectional, because D101 already blocks a reversed supply; a bidirectional 16 V part from Würth
  in SMB was not found. Against a wrong supply it conducts until F101 trips, and it may fail short doing so.
- **BS170 (6 December 2026, v0.2):** the thermal limits assume onsemi's BS170 (830 mW at 25 °C, ≈ 150 K/W); other
  makers rate it 350 mW (≈ 357 K/W). Mouser 512-BS170 is onsemi's part (formerly Fairchild).
- **I2C1 with USB alone (6 December 2026):** R203/R204 stay on +3V3. The control inputs of the PCM3060 (MC/SCL,
  MD/SDA, and RST, MS, SCKI, DIN) are rated −0.3 to 6.5 V whatever VDD is (TI datasheet, absolute maximum
  ratings), so they have no diode to its supply and feed nothing into the unpowered +3.3VA. BCK, LRCK and DOUT are
  limited to VDD + 0.3 V: the Pico must not drive BCK or LRCK while the codec has no supply; with the ADC as I²S
  master (codec clock, below) it only reads them.
- **Si5351 bus with USB alone (review of 6 December 2026):** R201/R202 pulled SI_SDA and SI_SCL up to +3V3, which
  the Pico makes from USB, while U301 sits on +3.3VA, which needs the 13.8 V. With only USB plugged in, the
  pull-ups fed the unpowered Si5351 through its input diodes. They now pull up to +3.3VA.
- **C704 (6 December 2026):** 330 nF C0G 50 V comes in 2220, not in 1812 (for example KEMET C2220C334J5GACTU at
  Mouser), so C704 has the 2220 footprint. It stays generic, without an MPN, like the other capacitors without a
  Würth part. X7R would lose capacitance with the envelope voltage and move the filter with it.
- **Keying output (6 December 2026):** the TVS D905, SMAJ24A (Würth 824500241, second source Littelfuse SMAJ24A),
  from TX_OUT to GND right at J902. It conducts from 26.7–29.5 V and clamps at ≤ 38.9 V even at its full 10.3 A,
  below the 50 V of Q902: the spike of an external relay without a flyback diode, or ESD on the cable, no longer
  reaches the BSS138. The keying output takes up to 24 V and 0.2 A. Gone with the RCA jack on 14 December 2026.
- **Codec clock (6 December 2026):** SCKI 24 MHz from GPIO21 (GPOUT0), the USB PLL ÷ 2, so the system clock stays
  at 150 MHz and the envelope PWM at 195 steps. The ADC of the PCM3060 is the I²S master, the DAC runs as slave on
  the same BCK and LRCK ([docs/01 §4.3](../../docs/01-architecture.md)).
- **Relay driver (7 December 2026):** U205 is a Toshiba TBD62083A instead of the ULN2803A, which TI discontinued
  in SOIC-18. It has the same pins and package, and as a DMOS driver it drops ≈ 0.2 V instead of 0.8–1 V, so the
  relay coils get ≈ 4.6 V or more instead of ≈ 4.2 V (3.8 V at worst) against the 4.0 V the G6K-2 needs to
  operate. Its inputs are off only below 0.6 V, and they draw no more than 0.1 mA at 2.5 V (≥ 25 kΩ): with the
  100 kΩ pull-ups of the TCA9555 alone they would sit at 0.66 V or higher at power-up. R212–R219 (10 kΩ to GND)
  hold them at 0.3 V; the ULN2803A's own input resistors used to do that. A high output of the TCA9555 drives
  0.33 mA into each.
- **SN74CBT3253C (7 December 2026):** U402 and U604 are the C version, TI's replacement for the discontinued
  SN74CBT3253, with the same pins (Bill of materials, ordering notes).
- **OSW v0.2 (10 December 2026):** the product board, decided by the owner: every part fitted, no hybrid path, the
  audio from the codec DAC, the synchronized front buck, the socket for the 4″ display, one TCXO footprint and test
  points as bare pads ([what changed](#what-changed-from-v01)).
- **Accessory port (14 December 2026):** decided by the owner: the minimal way, one ribbon cable to an external PA
  on a box header at the front right (+5 V, I²C, TR, each between two ground wires), the RF on its own BNC cable.
  The RCA jack for keying (J902, Q902, C911, D905) and the terminal at the rear edge are gone
  ([front and accessory port](#front-and-accessory-port)).
- **Check before ordering (20 December 2026):** going through the netlist and the parts list with the datasheets
  found four faults that ERC and DRC cannot see; built in on 21 December, approved by the owner.
  1. The coupler had no path for direct current: CPL_V met only C905, C906, R901 and R902, so D902 and D903 stayed
     near 0 V (FWD 6 mV at 5 W in ngspice). L901, 100 µH (Würth WE-GF 74476420, 1210; second source Murata
     LQH32CN101K23L) from CPL_V to GND is their return: FWD 1.7–1.8 V at 5 W into 50 Ω, REF at most 0.04 V. Its
     reactance is at least ten times that of C906 on every band, so the divider stays as it was.
  2. K901 had the footprint of the G6K-2P (contacts at a 2.54 mm pitch) under the G6K-2P-Y of the parts list
     (3.2, 5.4 and 7.6 mm from the coil pins). Now `osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm`: KiCad's -Y footprint
     with 1.6 mm contact pads, so that 0.6 mm stay between them for the net class RF_PWR.
  3. D101, D103 and D701 carried SS34-E3/61T: Vishay makes the SS34 in SMC only, the pads are SMA. Now Vishay
     SSA34-E3/61T, second source Diodes B340A-13-F; any 40 V, 3 A Schottky in SMA fits.
  4. U702 clipped: the INA180A2 (gain 50) ends at 0.66 A with R703 = 0.1 Ω, the PA draws up to 0.69 A into 50 Ω and
     1.5 A at SWR 3. The INA180A1 (gain 20, same pins) reads up to ≈ 1.6 A: I_PA = 2 V/A. On v0.3 R703 is 20 mΩ:
     0.4 V/A, full scale 8.25 A.
- **OSW v0.3 (21 and 22 December 2026):** decided by the owner in 36 numbered points: 25 W in polar inside the
  board, one EPC2052 with an LMG1020 per band under one heat sink, the networks with their relays at the outputs,
  the envelope converter as a half bridge, the board at 275 × 150 mm; no clamp at the drain (the firmware and the
  delay U804 protect the stage); the T106 stays. The first build transmits on 20 m and on 11+10 m
  ([what changed](#what-changed-from-v02), [NEXT.md](../../NEXT.md)). On 22 December the owner approved the 31 points
  in which the drawn and placed board differs from them (D1–D31 in NEXT.md).
- **Accessory port on the bottom (22 December 2026):** decided by the owner: J903 moves to the bottom of the board,
  so that its ribbon goes straight down to the tuner under the radio, and the first build leaves the port out
  ([front and accessory port](#front-and-accessory-port)).

Licence: [CERN-OHL-P-2.0](../LICENSE), a permissive open hardware licence.
