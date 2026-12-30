# Review of the 5 W board

*For everybody who looks over this board before it is ordered. No knowledge of the project is needed. The [25 W
board](../osw-25w/REVIEW.md) is ordered first; the receiver, the clocks, the display and the controls are the same on
both.*

**Nothing of it has been built yet.** The board is computed, simulated, drawn and routed. The electrical rules check,
the design rules check and the comparison of the netlist with the design description are clean, but none of them finds
a wrong idea, a misread data sheet or a current that takes another way than planned. For that it takes a second pair
of eyes.

- **What it is:** an open-source all-mode HF transceiver with a display, 5 W on 80, 40, 20 and 10 m, on one board of 225 × 120 mm
  with four layers. Every band is fitted.
- **How it transmits:** *polar*. The microcontroller, an RP2350 on a Raspberry Pi Pico 2, splits the speech into phase
  and amplitude. The phase goes into the clock generator Si5351, whose square wave switches three small MOSFETs in
  parallel (class E). The amplitude goes as PWM into a buck converter, the *envelope converter*, which makes the
  supply of these transistors, V_ENV, from 0 to 11 V. The transmit path has no linear amplifier.
- **What is asked:** above all the mistakes that cost a new board: a wrong pin or polarity, a return path that does
  not close, a part beyond its rating. Values and firmware can still change after the order, copper cannot.
- **Little time?** The points 1 to 3 decide whether the transmitter lives.

## What to open

| What | Where |
|---|---|
| Schematic | [osw.pdf](osw.pdf), an overview and twelve sheets |
| Board, without KiCad | [3D view in the browser](https://technikweber.github.io/OpenShortWave/3d/?board=5w) with switches for the parts and the display; [the four layers](images/osw-layers.png) as pictures |
| Board, in KiCad 10 | [download the repository](https://github.com/TechnikWeber/OpenShortWave/archive/refs/heads/main.zip) and open `hardware/osw-5w/osw.kicad_pro`; every library and 3D model is in it. The [walk through the board](#a-walk-through-the-board-in-kicad) below shows where to look |
| Parts | [osw-bom.csv](osw-bom.csv), with maker and part number |
| Reasons and numbers | [layout](LAYOUT.md#the-critical-spots), [simulation of the transmitter](../../sim/pa/README.md#heat-and-the-firmware-limits) |

## The way of the signal

![Copper of the 5 W board in four colours, with the numbers of the points](images/osw-review-overview.png)

*The copper of top and bottom without the ground; the numbers are those of the points below.*

- **Transmit:** Pico 2 → Si5351 (8) → CLK_TX → driver U802 (2) → three BS170 (1) → relay and network of the band (6) →
  PA_OUT → K901, the relay between transmitter and receiver → low-pass of the band → coupler → antenna jack.
- **Its supply:** input (4) → envelope converter (3) → V_ENV → the choke L801.
- **Receive:** antenna jack → coupler → low-pass → K901 → band-pass of the band → detector and amplifiers (7) → codec
  → Pico 2.

| Key figure | Value |
|---|---|
| Supply | 9–16 V, to transmit 10.5–16 V |
| Envelope converter | half bridge at 384 kHz with a filter of 4th order, 0–11 V, up to about 1.1 A |
| Class E stage | three BS170 (60 V) in parallel behind a 74ACT244; drain 38–51 V into 50 Ω |
| Loss in the transistors | up to 0.38 W each into 50 Ω, held at 0.5 W each in a long carrier; no heat sink |
| Receiver | switching detector without a preamplifier, noise figure 14–17 dB |
| Stack-up | JLC04161H-7628: outer copper 35 µm, inner 15 µm, 0.21 mm from the top to the solid ground plane In1 |

## The points, the riskiest first

### 1. The class E stage

*Sheet PA; Q801 to Q803, U802, C805, L801, and the relays K1101 to K1131 on the sheet PA networks.*

![Copper around the three transistors: gates, drain, relays, networks](images/osw-review-stage.png)

- **Drain:** 38–51 V into 50 Ω, 60 V allowed. Into a mismatch the firmware lowers V_ENV so that the drain stays at 54
  V. An open or shorted line at full V_ENV brings 99–135 V for some ten microseconds, until the converter has stopped.
  There is no clamp at the drain.
- **Relays at the drain:** the relay of a band joins its network to the drain, so its contacts carry the unfiltered
  current of the stage. They switch only without RF.
- **Strays:** on 10 m the transistors make nearly the whole shunt capacitance. The simulation allows 7 pF for the
  copper of the drain node, as routed 33 mm².

**Questions:** Do three BS170 in parallel share the current well enough, each driven by its own output? Does a BS170
survive 99–135 V for some ten microseconds in avalanche? Is the TO-92 with its long source leads too slow for 29 MHz?

### 2. The drive must not stop while V_ENV is up

*Sheets PA and Envelope; U804 with R805 and C806, U802, R205, R701 and R702.*

- **Why:** the choke L801 feeds the stage. If the transistors stop switching while V_ENV is up, the current of the
  choke charges the drain: 88–283 V in the simulation, from 5 W into 50 Ω. Below 0.5 V of V_ENV it is harmless.
- **How:** whatever goes wrong, the converter stops first. V_ENV is below 0.5 V after at most 0.14 ms, and U804 keeps
  the drive running for 0.38 to 1.9 ms after its enable line PA_EN_N has gone. R205, R701 and R702 do the same without
  firmware, at a reset, a watchdog or while flashing.
- **Not covered:** the drive itself fails, because the clock CLK_TX or the +5 V of U802 is gone.

**Question:** Which fault stops the drive before the converter, apart from these two?

### 3. The envelope converter

*Sheet Envelope; U701, Q701, Q702, L701, L702, R703, U702.*

![Copper of the converter: input, switch node, filter, gates](images/osw-review-converter.png)

- **Bridge:** UCC27282 and two IRLML0030 (30 V, SOT-23) at 384 kHz. C713 and C703 sit right at the bridge; the ground
  returns through the pour and In1.
- **Filter:** 120 µH, 330 nF, 82 µH, 68 nF. No feedback loop: the firmware computes the duty cycle from the measured
  input voltage and corrects the known errors of the stage in advance.
- **Current:** at most 1.1 to 1.2 A. R703 (0.1 Ω) and U702 measure it for the firmware; there is no comparator in
  hardware. D701 carries the current of L702 to +VIN when the bridge stops.

**Questions:** Is the loop of C713, C703, Q701, Q702 and ground tight enough beside a receiver? Does the filter need
damping when the stage behind it draws no current? The way from the source of Q701 back to pin HS of U701 is about 20
mm long: short enough?

### 4. The input

*Sheet Power; J101, J102, F101, D101, D102, U101.*

- **Protection:** polyfuse F101 (holds 1.5 A), Schottky diode D101 against reversed polarity, D102 (SMBJ16A) behind
  it. The bridge and the regulators hang on +VIN directly, U701 through 47 Ω with a TVS of its own (D702).
- **5 V:** the linear regulator U101 supplies the logic, the relays and the driver U802, cooled by the copper around
  it.

**Question:** Does the SMBJ16A protect the 30 V transistors when a live supply is plugged in, or on a car's battery?

### 5. Heat without a heat sink

*Q801 to Q803, U803.*

- **Numbers:** 150 K/W from the junction of a BS170 to the room. Into 50 Ω each loses at most 0.38 W and reaches 97 °C
  in a room of 40 °C. In a long carrier the firmware holds the loss at 0.5 W each, and the junction at 125 °C.

**Question:** Are 150 K/W right for three TO-92 side by side on this board?

### 6. From the stage to the antenna

*Sheets PA networks, Low-pass and RF out; K901, K1201 to K1231, T901, J901.*

- **Low-pass:** 7th order with toroids on T37 and T50. The filter alone takes the second harmonic down by 40 to 57 dB.
  Whatever couples from its input to its output goes past it; 1 pF is the budget.
- **Coupler:** a Bruene bridge with T901 on an FT37-43 core. The firmware protects the transistors with it.

**Question:** Do the input and the output of the filters keep apart well enough on this board?

### 7. The receiver

*Sheets Band-pass and Receiver; K1301 to K1331, D401, U402, U403.*

- **Way:** the low-pass, K901, a band-pass of two sections, diodes against overload (D401), a switching detector
  SN74CBT3253C, the amplifier LT6231, a codec of 24 bit. There is no preamplifier.
- **Self-calibration:** in transmit a tap at the antenna line feeds the receiver, so that the firmware hears its own
  signal and corrects it. The leak of K901 lies only 7 to 8 dB (20 m) and 2 dB (10 m) below this tap.

**Questions:** Is a noise figure of 14 to 17 dB good enough for 10 m? What will the detector hear of the converter and
the display?

### 8. The clocks and the front buck

*Sheets Synthesizer and Power; U301, X301, U802, U107.*

- **Transmit clock:** the Si5351 follows the phase through new register values over I²C, about 16,000 times a second.
  CLK_TX runs 74 mm to U802, over solid ground.
- **Front buck:** U107 makes the 5 V of the display and the loudspeaker at 2.14 MHz, clocked by the Pico so that its
  harmonics miss the bands.

**Questions:** Has anybody seen the Si5351 glitch when its registers change in steps of a few degrees? Is one series
resistor at the source enough for CLK_TX?

### 9. Switch-on, reset, USB alone

*Not in the picture: R212 to R219, R205, R207, R804, R806.*

- **States without firmware:** while the firmware does not run, resistors keep every relay and the drive off, the
  receiver on the antenna and CLK_TX low.
- **USB alone:** it supplies the Pico and what hangs on its 3.3 V; every other rail is at 0 V. Series resistors such
  as R806 limit what flows from there into chips without a supply.

**Question:** Do you find a way that supplies a chip through its inputs, or a state in which the transmitter could
start?

### 10. Footprints

Every part drawn for this board, and the parts whose body reaches over the edge, can be laid on a [print at
1:1](osw-print-1to1.pdf). The pins of the BS170 deserve a look as well: drain, gate and source stand in another order
on parts that look the same.

**Question:** Who compares the BS170 and U701 with their data sheets, pin by pin?

## What is decided

An opinion on it is welcome, but it will not change on this board: a polar transmitter in class E with three BS170; no
clamp at the drain; the Pico 2 as a module; relays for the bands; toroids wound by hand; the size and the place of the
connectors.

## How to answer

- **As an [issue on GitHub](https://github.com/TechnikWeber/OpenShortWave/issues/new/choose),** or directly to whoever
  sent you this page. German or English, notes in the PDF or a photo with a circle on it are fine.
- **Say which points you looked at,** even if everything was right there. A point nobody has looked at stays open.
- **A doubt helps too:** "I would have expected X here" is a good finding.

## A walk through the board in KiCad

For the owner before the order, and for everybody who has KiCad open. `Ctrl+F` finds a part, `` ` `` over a pad
highlights its whole net and `Esc` ends that, `Alt+3` opens the 3D view, `Ctrl+Shift+M` measures. More about the
program: [working in KiCad](LAYOUT.md#working-in-kicad).

### The board as a whole

- [ ] **3D view:** every connector stands at its edge, the display clears the toroids. Turn it over once: on the bottom
  sits only the header J903, which the first build leaves out.
- [ ] **Ground plane:** show In1.Cu alone. It is one piece with holes in it, without a track and without a slot under
  the receiver, the clocks and the stage.
- [ ] **Design rules check:** Inspect → Design Rules Checker, with "Refill all zones" and "Test for parity": no error,
  no warning, no unconnected item.
- [ ] **The hole H9** beside the antenna jack, new in v0.3: nothing touches the head of its screw.

### The supply

- [ ] **Input (J101, F101, D101, D102):** the pin of the jack is plus: VIN_RAW → F101 → VIN_F → D101 → +VIN. The bars
  of D101 and D102 point to +VIN.
- [ ] **5 V (U101):** the tab lies in ground copper with many vias, and no track cuts the copper on the bottom below
  it.
- [ ] **Front buck (U107):** C124 and C125 right at the pins, SW_5VF only between U107, C126 and L102.

### The converter, new in v0.3

- [ ] **Bridge (Q701, Q702):** compare the three pins of both with the data sheet. +VIN reaches Q701 at C703 and C713;
  SW_ENV stays on the top, without a via.
- [ ] **Driver (U701):** its eight pins against the data sheet, C711 right between HB and HS, D702 at its supply.
- [ ] **Shunt (R703):** two thin tracks start at the inner edges of its pads and go to U702, and nothing else hangs on
  them.
- [ ] **V_ENV:** highlight VENV. The way from R703 to L801 is 1.2 mm wide and stays on the top.

### The stage

- [ ] **Transistors (Q801 to Q803):** drain, gate and source against the data sheet, seen from above. Each source has
  two ground vias beside it.
- [ ] **Gates (G1, G2, G3):** three short tracks of about 20 mm from U802.
- [ ] **Drain (DRAIN):** only the transistors, C805, L801, TP801 and the four relays, about 50 mm of track in all.
- [ ] **Delay (U804), new in v0.3:** PA_EN_N → R805 and C806 → U804 → R806 → the enable pins of U802.

### The way to the antenna

- [ ] **PA_OUT:** from the four relays K1101 to K1131 to K901, at least 2.7 mm away from the drain.
- [ ] **Low-pass (K1201 to K1231):** highlight LPF_IN, then LPF_OUT. They cross once, at a right angle and with the
  ground plane between them.
- [ ] **Antenna line (T901, J901):** LPF_OUT goes through the hole of T901 to the pin of the jack; R901, R902, D902
  and D903 lie close to it, the two sides alike.

### The receiver and the clocks

- [ ] **Receive (K901, K1301 to K1331, D401, U402):** RX_RF and BPF_OUT keep away from PA_OUT, SW_ENV and the clocks.
- [ ] **I and Q (U402, U403, U501):** the two paths look alike; I_N and Q_N at U403 are short.
- [ ] **Clocks (U301):** R301 and R303 right at the Si5351; CLK_TX and CLK_RX have ground beside them.

### On paper, and at the end

- [ ] **[Print at 1:1](osw-print-1to1.pdf):** measured first, then every connector, toroid and relay laid on it.
- [ ] **Silkscreen:** every designator readable and at its part, pin 1 and the polarities visible once the parts are
  on. The texts are placed finely at the very end.
