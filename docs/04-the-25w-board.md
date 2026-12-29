# The 25 W board, explained

How the transmitter of the 25 W board works, how warm it gets, what its filters do and where its layout is critical,
with the numbers behind it. All of them are computed, none is measured yet. The board itself, with its schematic and its
parts list, is in [hardware/osw-25w](../hardware/osw-25w/README.md); the calculations are in [sim](../sim/README.md).

![The 25 W board with every band fitted and its 4″ display](../hardware/osw-25w/images/osw-3d-display.png)

![The same board in its printed case, pulled apart](../hardware/osw-25w/images/osw-3d-case-open.png)

The board carries the receiver, the polar transmitter for 25 W, the bank for 80, 40, 20 and 10 m, the display with
touch, the loudspeaker amplifier and the accessory port, with test points ([hardware](../hardware/osw-25w/README.md)).
It took the 25 W into the radio on 21 and 22 December 2026; the owner decided it in 36 numbered points. The receiver,
the clocks, the MCU, the display and the front are those of the [5 W board](../hardware/osw-5w/README.md) ([what
changed](../hardware/osw-25w/README.md#what-changed-from-v02)). Before routing, the stages, networks, filters, the
coupler, the envelope converter, the heat path and the firmware limits were computed at 25 W with the board's component
values ([sim/pa](../sim/pa/README.md#25-w-for-board-v03), [sim/filters](../sim/filters/README.md#board-v03-at-25-w)).

The first build receives on every band and transmits on 20 m and on 11+10 m; the stages of 80 and 40 m are drawn and
placed but not fitted ([build options](../hardware/osw-25w/BUILD-OPTIONS.md)). 11 m is for tests into a dummy load:
transmitting there is locked by the solder jumper JP203 and in the firmware.

## The transmitter at 25 W

![Output power and drain efficiency across each band](../sim/pa/results/fig9_pa25_bands.png)

- **One stage per band:** an EPC2052 (EPC, gallium nitride, 100 V) with its own LMG1020 driver switches in class E,
  and its own network turns the square wave back into a sine. The relay of the band sits at the network's output, on
  the 50 Ω side: at the drain it would carry 12.9 A rms at the bottom of 80 m and raise the drain peak from 56 to
  69 V.
- **Kelvin source:** the driver's return runs on a track of its own to the source bump next to the gate, so the gate
  loop shares almost no inductance with the drain current. Without it the gate overshot to 7.1 V on 80 m (rated
  6 V); with it, as routed, the gate peaks at 5.25 V.
- **Power:** at V_ENV = 11 V at least 25.2 W on 80, 40 and 20 m and 25–29 W from 26.565 to 28.7 MHz, at 80–91 % drain
  efficiency. At the top of 10 m V_ENV may rise to 12.6 V, for 25 W up to 29.7 MHz
  ([how](../sim/pa/README.md#the-top-of-10-m); with 11 V it would be 19 W). The networks of 80 m and of 11+10 m are
  weighted to the segments used most: the bottom of 80 m with CW and FT8, 11 m, and 28.0–28.5 MHz ([where the bands are
  used](../sim/pa/README.md#where-the-bands-are-used)).

| Band | Output power at 11 V | Drain efficiency | Drain peak, 50 Ω / SWR 3 | IMD3 uncorrected / predistorted |
|---|---|---|---|---|
| 80 m | 25.9–34.4 W | 80.6–90.1 % | 56.0 / 77.4 V | −44.8 / −62.4 dBc |
| 40 m | 26.1–28.6 W | 87.9–90.0 % | 63.6 / 88.5 V | −37.4 / −57.3 dBc |
| 20 m | 25.2–28.9 W | 90.3–90.7 % | 50.8 / 74.5 V | −31.0 / −51.0 dBc |
| 11 m and 10 m | 18.9–29.3 W | 80.2–89.9 % | 45.9 / 70.3 V | −30.1 / −49.8 dBc |

With the stages as routed; IMD3 at 3.55, 7.1, 14.175 and 27.185 MHz, at 28.25 MHz −26.9 / −47.1 dBc.

![AM-AM, AM-PM, drain peak and loss of the stage](../sim/pa/results/fig11_pa25_stage.png)

- **Linearity:** the lower bands are the more linear ones. The output capacitance of the transistor changes with the
  drain voltage, and the higher the band, the larger its share of the network. At 5 W IMD3 after predistortion is
  2.5–7 dB lower than at 25 W. All this holds for the load the radio was calibrated into: an antenna with SWR 2 takes
  it to −29 to −35 dBc at the worst angle ([the calibration and the
  antenna](../sim/pa/README.md#the-calibration-and-the-antenna)), until the firmware has
  [followed it](../firmware/osw/README.md#the-calibration-follows-the-antenna), which takes about a second of speech.
- **Heat:** with a 25 W carrier the whole transmitter (transistor, driver, network with low-pass, envelope converter)
  makes at most 7.4 W on 80 m and 7.1 W on 11+10 m, each at the lower edge, and 4.7 and 4.1 W on 40 and 20 m; of it
  the transistor loses 3.7, 3.2, 1.1 and 0.5 W. The [CB channels 41 to 80](../sim/pa/README.md#cb-channels-41-to-80)
  lie below that edge: up to 8.1 W, of it 4.3 W in the transistor.

## The envelope converter

- A half bridge of two N-channel MOSFETs (PSMN7R5-30YLD) with the UCC27282 driver switches the input voltage at
  384 kHz; an LC low-pass of order 4 (22 µH, 1.5 µF, 15 µH, 330 nF) turns it into V_ENV, the supply of the stage that
  follows the envelope. Its capacitors are film capacitors: the capacitance of X7R ceramics falls with the voltage and
  would distort the envelope.
- The filter falls by 3 dB at 42.5 kHz and by 80–83 dB at 384 kHz, and stays within −1.7 and +0.1 dB up to 20 kHz.
  Its group delay of 10–12 µs is compensated in firmware by delaying the phase path.
- At a 25 W carrier the stage draws about 3 A, and the converter loses 0.73–0.84 W from 13.8 V
  ([converter](../sim/pa/README.md#envelope-converter-and-supply-at-25-w)). The center-aligned PWM of the RP2350 counts
  up and down, so at 150 MHz and 384 kHz it has ≈ 195 steps; first-order noise shaping makes up for it (−80.5 dBc,
  computed for the 5 W board).

## Heat and the limits of the firmware

![Junction against the loss of the transistor, and its rise after a step of the loss](../sim/pa/results/fig15_heat25.png)

- **Heat sink:** a Fischer SK 04, 37.5 mm long, lies on the four dies over pieces of Würth WE-TGF gap pad, on five
  Würth WA-SMST spacers of 1 mm; its fins go up through a cutout in the lid. On a square inch of copper alone EPC
  gives 74 K/W; the stage may have 23–26 K/W, and with the heat sink the board reaches 20.7–21.5 K/W. With a 25 W
  carrier and the room at 40 °C the transistor would lose more than its 3.5 W at the bottom of 80 m and on the CB
  channels from 41 on, so the firmware holds a long carrier there, at 23 W and at 21 W; on CB channel 1 the junction
  reaches 115 °C, on 40 and 20 m 69 and 57 °C
  ([heat path](../sim/pa/README.md#heat-path-at-25-w)).
- **Mismatch:** heat is the limit, not voltage. Up to SWR 3 the drain stays at 89 V or below, of the rated 100 V,
  but the transistor loses more. The firmware estimates the junction from the sensor U803 in front of the heat sink
  and from the loss, and holds it at 125 °C by taking V_ENV back: a long carrier keeps 25 W into a matched load (but
  for those two places) and, at the worst frequency and phase, 7–18 W at SWR 1.5 and 4–10 W at SWR 2. Speech averages
  an eighth of the carrier and keeps 25 W PEP.

![Long carrier against SWR, time to 150 °C after a sudden mismatch, the junction during a trip, and the drain when the drive stops](../sim/pa/results/fig16_limits25.png)

- **An open or shorted antenna line:** at full drive the transistor would lose 51–77 W, and from a long 25 W carrier its
  junction reaches 150 °C after 0.12 ms on 80 m and 0.08 ms on CB channel 41. So the firmware checks every sample of the
  reflected power and trips through the converter: about 35 µs after the line opens it sets D = 0, V_ENV falls to half
  in 16–30 µs, and the junction stays at 142 °C at most. A comparator is not needed ([firmware
  limits](../sim/pa/README.md#firmware-limits-at-25-w)).
- **The drive must not stop while V_ENV is up:** GaN has no avalanche, and the RF choke drives its current on into a
  transistor that stays off: 119–205 V at the drain from a 25 W carrier, against the rated 100 V. So the drive stops
  only below 0.5 V of V_ENV, and at a reset of the RP2350 the delay U804 keeps it running for at least 0.38 ms while
  V_ENV decays.
- **Supply:** a power supply of 13.8 V and 5 A. 25 W on every band from 12.5 V on; below 10.5 V and above 16 V the radio
  does not transmit. A 25 W carrier draws 2.7 A from 13.8 V and 3.0 A from 12 V; the DC jack is rated for 5 A, the screw
  terminal for 10 A, and the plug on the cable must be for 5 A as well (many are for 3 A). Against reverse polarity the
  P-channel MOSFET Q101 loses 0.12 W at 3 A, where a diode would lose 1.5 W; the polyfuse F101 holds 5 A.

## Band filters

![Transmission of the four low-pass filters, with the harmonics of each band](../sim/filters/results/fig1_tx_lowpass.png)

- **Harmonics:** each band has a 7th-order low-pass with 40–57 dB on the 2nd and 70–89 dB on the 3rd harmonic. With the
  stage and its network in front of it, the simulated 2nd harmonic at the load lies 72 dB or more below the carrier on
  every band, the 3rd 86 dB or more. The limit is 50 dB, the project aims at 60 dB. At 25 W the toroids are T68 and the
  capacitors C0G 200 V: the inductors lose 0.4–0.5 W, those of 10 m up to 1 W, and up to 151 V stand on the capacitors
  into SWR 3. On a real board, the coupling around a filter decides more than the filter itself
  ([sim/filters](../sim/filters/README.md)).

![2nd harmonic at the antenna against the coupling around the low-pass](../sim/filters/results/fig3_board_coupling.png)

- **Coupling around the filter:** the relay contacts and the copper add a small capacitance from a filter's input
  to its output, past the filter. Up to about 1 pF the 2nd harmonic stays at −65 dBc or lower on every band; at
  2 pF it reaches −64 dBc on 10 m. The four relays bring 0.35 pF (Omron's isolation curve), so one relay per filter
  is enough, and the copper gets the rest of the budget (`layoutcheck.py --strict` estimates it on the routed board).
- **Coupling between the toroids:** the two outer toroids of a filter must couple with a factor below 0.015. As they are
  wound and placed they reach 0.0016 at most, and each of them 0.009 with the middle one; together that lifts the
  highest harmonic by 2.3 dB at most ([sim/toroids](../sim/toroids/README.md)).

![Receive path of each band: low-pass, band-pass, relays](../sim/filters/results/fig2_rx_filters.png)

- **Receive:** a Tayloe detector also mixes at the odd harmonics of its LO. The low-pass of the band and a
  band-pass keep its responses at 3f at least 105 dB and at 5f at least 152 dB down; in the band the signal loses
  0.9–1.4 dB. FM broadcast reaches the 10 m detector 127 dB down; the weakest point is medium wave on 80 m, 37 dB.
- **Measurement tap at 25 W:** R908 (4.7 kΩ in 2512) and R911 (1.2 Ω) put the tap 91.7 dB below the antenna line
  (on the 5 W board: 85 dB), so the codec gets within 0.8 dB of what it gets at 5 W, 16–18 dB below its full scale
  ([board v0.3 at 25 W](../sim/filters/README.md#board-v03-at-25-w)).
- **Noise figure of the receiver:** 14–17 dB at the antenna, since the resistors at the I/Q amplifiers went from
  4.7 kΩ and 470 kΩ (24–27 dB) to 470 Ω and 47 kΩ on 27 December 2026, a hint by KL7NA
  ([sim/qsd](../sim/qsd/)).

## The PCB

280 × 150 mm, four layers (JLC04161H-7628), ENIG for the flat pads of the chip-scale GaN parts; placed on 22 December
2026 and routed on 23 December 2026. The 446 footprints sit in the floor plan the owner approved on 21 December 2026:
the left half as on the 5 W board, with the 4″ display over the front left and only low parts under it, the Pico right
behind it and the receiver at the rear edge, 114 mm from the front buck; at the front right the four stages under the
heat sink, their networks in lanes behind it, the low-pass bank at the rear right and the envelope converter between the
relay driver and the controls. ERC clean, the netlist equal to the design description, DRC without errors, warnings and
unconnected items, and [`layoutcheck.py`](../hardware/tools/schgen/layoutcheck.py) finds every critical way within its
target, measured on the routed copper. Under the heat sink sit only parts lower than 0.9 mm. Ten M3 holes belong to the
board alone: in the corners, along the edges and one in the middle of its right half; it lies flat on bosses of the case
and is screwed down from above ([how](../hardware/osw-25w/README.md#fastening-in-the-case)). Four more carry the
display. 10 N on the encoder bend the board by 0.02–0.09 mm, 20 N at the antenna jack by 0.05–0.16 mm
([sim/mech](../sim/mech/)).

Every 3D model is in the repository, so KiCad's 3D viewer shows the whole board from a fresh clone. The
[BOM](../hardware/osw-25w/osw-bom.csv) names a standard part for every line, Würth Elektronik first where it counts
(jacks, terminals, encoder, inductors), a second source next to it, and the LCSC number of what JLCPCB places. The first
build fits 336 of the 409 parts in the BOM; the other 73 are the stages of 80 and 40 m (39 parts), the accessory port
(15), the loudspeaker amplifier (10), the internal microphone (2), a snubber (2) and two fallbacks (5) ([build
options](../hardware/osw-25w/BUILD-OPTIONS.md)). The EPC2052 and the LMG1020 are chip-scale parts: they need reflow, not
an iron.

Since 5 December the board also has what the radio needs to work on its own
([details](../hardware/osw-25w/README.md#front-and-accessory-port)):

- a socket for a 4″ SPI TFT (ST7796S, 480 × 320) with resistive touch, which stands on 17 mm standoffs above the
  board, its glass 3.9 mm above the tallest toroids. A flat plate above it, the top of the case, has its window,
  and the encoder (with a knob sunk into it) and the buttons (with plungers) reach through it; there is no front
  panel board. The touch needs no pin of the Pico: an I²C-SPI bridge on the bus that is already
  there gives it an SPI of its own;
- the audio from the codec DAC, to the headphones and to a class AB loudspeaker amplifier (≈ 0.56 W), which
  plugging in headphones switches off; the places of the loudspeaker amplifier and of an internal electret microphone
  stay empty in the first build;
- a front supply for the loudspeaker and the display: a synchronous buck that the Pico clocks at 2.1429 MHz, so that
  its harmonics fall between the bands;
- an accessory port behind the controls for the antenna tuner or an external PA: a 2 × 5 box header for a ribbon
  cable with I²C behind a protecting buffer, 5 V and the transmit line TR, every signal between two ground wires; the
  RF goes on its own BNC cable. The band data is our own and suits the planned antenna tuner; other amplifiers need a
  small adapter;
- a 25 MHz TCXO in 3.2 × 2.5 mm for the Si5351, the CTS 525L25010ITR (±1 ppm), with the IQD IQXT-604 (Würth
  830410011101, ±0.5 ppm) as second source on the same pads.

### Reviews along the way

A review before the routing of v0.2 checked every IC pin against its net, the states at power-up and the envelope stage,
and found two faults there, both fixed: the envelope half bridge is off at power-up (today the UCC27282 with both inputs
pulled down), and the Schottky diode D701 catches the filter current if the load drops away while transmitting ([open
points](../hardware/osw-25w/README.md#open-points)). Remote operation goes over USB and a computer at the radio; the
board takes the Pico 2 without W, and an area behind the Pico stays free of copper for trying a Pico 2 W.

A second review on 6 December went over the whole repository. The measurement tap was too strong for the codec
at 5 W; the 5 W board has it 85 dB below the antenna line, the 25 W board 91.7 dB
([level plan](../sim/filters/README.md#level-during-the-self-calibration)). The pull-ups of the Si5351 bus moved to the
Si5351's own supply, so USB alone feeds nothing into it, and the documents got corrected numbers for the 5 V regulator
while transmitting and for battery operation. The owner decided the open points the same evening: R911 = 2.7 Ω (1.2 Ω at
25 W), the codec at 93.75 kS/s from a 24 MHz clock out of the USB PLL, a 16 V TVS at the input, at least 6 cm² of copper
for the 5 V regulator, 4S LiFePO4 as the battery, C704 in a 2220 package (film capacitors at 25 W) and a TVS at the
keying output. Still open then: the noise figure of the receiver on 10 m, computed since and lowered by 10 dB with
other resistors ([sim/qsd](../sim/qsd/)); the first board will show it.

Ordering the parts on 7 December turned up two that are no longer made. TI discontinued the relay driver ULN2803A
in its 18-pin package; U205 is now a Toshiba TBD62083A on the same footprint. As a DMOS driver it drops ≈ 0.2 V
instead of the Darlington's 0.8–1 V, so the relay coils get ≈ 4.6 V or more, where the ULN2803A left ≈ 4.2 V and
at worst 3.8 V against the 4.0 V the relays need to pull in. Eight 10 kΩ resistors hold its inputs off at power-up.
The Tayloe detector takes the SN74CBT3253C, TI's pin-for-pin replacement of the SN74CBT3253; its
4 pF more at the detector input cost 0.02 dB on 10 m. The Si5351A-B-GTR stays as it is; the
[ordering notes](../hardware/osw-25w/README.md#bill-of-materials) list what to watch for the other parts.

### Where the layout decides

![Floor plan of the 25 W board with the critical spots](../hardware/osw-25w/images/osw-floorplan.png)

The floor plan of the 25 W board as placed on 22 December 2026; its left half is that of the 5 W board for the 4″
display, approved on 10 December 2026. The dashed boxes are the function groups, dashed outlines the parts that are not
fitted, and the teal frame is the display above the board: the parts under it are 7 mm high at most. The numbers mark
the spots where the layout decides whether the circuit works as simulated ([layout
guide](../hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026)):

1. **Front buck:** it switches the input voltage at 2.1429 MHz with steep edges, next to a receiver that hears
   microvolts. The clock puts its harmonics between the bands; a tight hot loop, 114 mm from the receiver mixer,
   keeps their level down.
2. **Class E stages:** each EPC2052 switches with edges of about a nanosecond, and at the bottom of 80 m 12.9 A rms
   flow between its drain and its network. Its gate loop with the Kelvin source and its drain node with the shunt
   capacitors and the choke must be small: on 11+10 m the output capacitance of the transistor, its tracks and the
   heat sink are the whole shunt capacitance.
3. **Envelope converter:** it switches the input voltage at 384 kHz with steep edges and about 3 A. Its 37th
   harmonic, 14.208 MHz, falls inside the 20 m band, and others fall into 10 and 11 m.
4. **Current shunt:** R703, 20 mΩ, with a Kelvin connection, so that the track resistance is not measured too.
5. **Receiver:** the mixer and the I/Q amplifier work at microvolt levels; clocks and digital lines stay away.
6. **Si5351 and clocks:** CLK_TX runs from the synthesizer around the envelope converter to the clock gate U802
   (102 mm in a straight line, 135 mm at most), and from there the clocks of the four drivers run 23–93 mm, under the
   heat sink. At these edge rates they are transmission lines:
   over solid ground, without stubs, never alongside sensitive signals.
7. **Low-pass bank:** four filters, two side by side in each row, 40–57 dB on the 2nd and 70–89 dB on the 3rd
   harmonic, but only if nothing couples from a filter's input past it to its output: about 1 pF in all, of which the
   relays take 0.35 pF (above). The two sides of each relay stay apart, and the return of each filter runs below the
   ground plane.
8. **Power input:** up to 5 A through F101 and Q101. The 5 V regulator dissipates ≈ 1.3 W while receiving and needs
   at least 6 cm² of ground copper, partly on the bottom layer.
9. **T/R relay and tap:** while transmitting, the receiver listens through a tap 91.7 dB below the antenna line for the
   self-calibration. The relay itself lets the PA output through, 2.1–2.8 dB (10 m) to 19–20 dB (80 m) below the tap;
   that path is linear and the calibration takes it in. The copper must not add another one.

The microphone and key jacks have 1 nF capacitors right at their contacts, which short RF picked up by the cables
to ground.
[LAYOUT.md](../hardware/osw-25w/LAYOUT.md) gives the layout rules for each spot, and
[`layoutcheck.py`](../hardware/tools/schgen/layoutcheck.py) checks the lengths of the critical lines against their
targets and the heights under the display and the heat sink.
