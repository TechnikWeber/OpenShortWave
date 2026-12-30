# Review of the 25 W board

*For everybody who looks over this board before it is ordered. No knowledge of the project is needed.*

**Nothing of it has been built yet.** The board is computed, simulated, drawn and routed. The electrical rules check,
the design rules check and the comparison of the netlist with the design description are clean, but none of them finds
a wrong idea, a misread data sheet or a current that takes another way than planned. For that it takes a second pair
of eyes.

- **What it is:** an open-source all-mode HF transceiver with a display, 25 W on 80, 40, 20 and 10 m, on one board of 280 × 150 mm
  with four layers. The first build transmits on 20 and 10 m. The stages of 80 and 40 m are the same circuit with
  other values; they are placed and stay empty for now.
- **How it transmits:** *polar*. The microcontroller, an RP2350 on a Raspberry Pi Pico 2, splits the speech into phase
  and amplitude. The phase goes into the clock generator Si5351, whose square wave switches a GaN transistor (class
  E). The amplitude goes as PWM into a buck converter, the *envelope converter*, which makes the supply of that
  transistor, V_ENV, from 0 to 11 V (12.6 V at the top of 10 m). The transmit path has no linear amplifier.
- **What is asked:** above all the mistakes that cost a new board: a wrong pin or polarity, a return path that does
  not close, a part beyond its rating. Values and firmware can still change after the order, copper cannot.
- **Little time?** The points 1 to 3 decide whether the transmitter lives.

## What to open

| What | Where |
|---|---|
| Schematic | [osw.pdf](osw.pdf), an overview and twelve sheets |
| Board, without KiCad | [3D view in the browser](https://technikweber.github.io/OpenShortWave/3d/) with switches for the parts, the display and the heat sink; [the four layers](images/osw-layers.png) as pictures |
| Board, in KiCad 10 | [download the repository](https://github.com/TechnikWeber/OpenShortWave/archive/refs/heads/main.zip) and open `hardware/osw-25w/osw.kicad_pro`; every library and 3D model is in it. The [walk through the board](#a-walk-through-the-board-in-kicad) below shows where to look |
| Parts | [osw-bom.csv](osw-bom.csv), with maker and part number |
| Reasons and numbers | [layout](LAYOUT.md#the-critical-spots), [simulation of the transmitter](../../sim/pa/README.md#25-w-for-board-v03) |

## The way of the signal

![Copper of the 25 W board in four colours, with the numbers of the points](images/osw-review-overview.png)

*The copper of top and bottom without the ground; the numbers are those of the points below.*

- **Transmit:** Pico 2 → Si5351 (8) → CLK_TX → U802, which passes the clock only to the stage of the chosen band (2) →
  driver and GaN transistor (1) → network of the band and its relay (6) → PA_OUT → K901, the relay between transmitter
  and receiver → low-pass of the band → coupler → antenna jack.
- **Its supply:** input (4) → envelope converter (3) → V_ENV → an RF choke at each stage.
- **Receive:** antenna jack → coupler → low-pass → K901 → band-pass of the band → detector and amplifiers (7) → codec
  → Pico 2.

| Key figure | Value |
|---|---|
| Supply | 9–16 V, to transmit 10.5–16 V; 2.7 A at 13.8 V with a 25 W carrier |
| Envelope converter | half bridge at 384 kHz with a filter of 4th order (−3 dB at 42.5 kHz), 0–12.6 V, up to 3.5 A |
| GaN stage | EPC2052 (100 V) with the driver LMG1020; drain 46–64 V into 50 Ω, up to 89 V into SWR 3 |
| Loss in the transistor | 0.2–4.3 W at a 25 W carrier, most at the lower ends of 80 m and 11 m |
| Receiver | switching detector without a preamplifier, noise figure 14–17 dB |
| Stack-up | JLC04161H-7628: outer copper 35 µm, inner 15 µm, 0.21 mm from the top to the solid ground plane In1 |

## The points, the riskiest first

### 1. The GaN stages

*Sheet PA; Q811, Q821, Q831, Q841 with their drivers U811 to U841 under the heat sink. The picture shows the 10 m
stage.*

![Top copper of the 10 m stage: drain, gate, Kelvin source and the supply of the driver](images/osw-review-stage.png)

- **Drain:** 46–64 V into 50 Ω, up to 89 V into SWR 3. An open or shorted line brings 104–122 V for the 35 to 45 µs
  until the firmware has stopped the converter. The EPC2052 allows 100 V, and 120 V in pulses. There is no clamp at
  the drain.
- **Gate:** 5.25 V at the peak, 5.6 V into SWR 3, 6 V allowed. The gate loop has 3.1 nH (10 m: 4.1 nH), the resistors
  are 2.7 to 4.7 Ω. The driver's return runs on copper of its own (green) and meets the ground only inside the
  transistor.
- **Neck:** the drain leaves between the bumps on 0.3 mm of copper and widens right behind them. At the lower end of 80 m
  it carries about 13 A rms and gets about 40 K warmer than the board, on 20 and 10 m 2 to 3 K (an estimate).

**Questions:** Are the pads and nets of Q841 and U841 right against both data sheets, including the side each drawing
is seen from? Would you trust the transistor with 122 V for 45 µs? Do you see ringing coming that the model misses?

### 2. The drive must not stop while V_ENV is up

*Sheets PA and Envelope; U804 with R805 and C806, U802, R205, R701 and R702.*

- **Why:** an RF choke feeds each stage. If the transistor stops switching while V_ENV is up, the current of the choke
  charges the drain: 119–205 V from a 25 W carrier, 542–802 V from an open line. Below 0.5 V of V_ENV it is harmless.
- **How:** whatever goes wrong, the converter stops first. V_ENV is below 0.5 V after 0.12 ms, and U804 keeps the
  drive running for 0.38 to 1.9 ms after its enable line PA_EN_N has gone. R205, R701 and R702 do the same without
  firmware, at a reset, a watchdog or while flashing.
- **Not covered:** the drive itself fails, because the clock CLK_TX or the drivers' supply +5VP is gone. A clamp at
  the drain would help only into a matched load, so it was left out.

**Question:** Which fault stops the drive before the converter, apart from these two?

### 3. The envelope converter

*Sheet Envelope; U701, Q701, Q702, L701, L702, R703, U702.*

![Copper of the converter: input, switch node, filter, gates](images/osw-review-converter.png)

- **Bridge:** UCC27282 and two PSMN7R5-30YLD (30 V) at 384 kHz. C713 and C703 sit right at the bridge, C708 to C710
  beside them; the ground returns through the pour and In1.
- **Filter:** 22 µH, 1.5 µF, 15 µH, 330 nF, then the capacitors at the chokes. No feedback loop: the firmware computes
  the duty cycle from the measured input voltage and corrects the known errors of the stage in advance.
- **Current:** up to 3.5 A, 5.5 to 7 A for milliseconds into SWR 3. R703 (20 mΩ) and U702 measure it for the firmware;
  there is no comparator in hardware. D701 carries the current of L702 to +VIN when the bridge stops.

**Questions:** Is the loop of C713, C703, Q701, Q702 and ground tight enough for a 13.8 V bridge beside a receiver?
Does the filter need damping when the stage behind it draws no current? The way from the source of Q701 back to pin HS
of U701 is about 15 mm long: short enough? Is a trip by firmware after 35 to 45 µs fast enough?

### 4. The input

*Sheet Power; J101, J102, F101, Q101, D102, U101.*

- **Protection:** polyfuse F101 (holds 5 A at 23 °C, 3.3 A at 60 °C), P-channel MOSFET Q101 against reversed polarity,
  D102 (SMBJ16A) behind it. The bridge and the regulators hang on +VIN directly, U701 through 47 Ω with a TVS of its
  own (D702).
- **5 V:** two linear regulators, U101 for the logic and the relays (about 1.3 W) and U805 for the gate drivers (about
  1.1 W), each cooled by the copper around it.

**Questions:** Does the SMBJ16A protect the 30 V transistors when a live supply is plugged in, or on a car's battery?
Is a polyfuse of this size the right choice at 3 A of steady current?

### 5. The heat sink

*HS801, MP801 to MP805, U803.*

- **Mounting:** a Fischer SK 04 of 37.5 mm lies on the backs of the four dies, over gap pads of 0.5 mm, on five
  spacers of 1.0 mm. The gap over a die is meant to be 0.35 to 0.45 mm. Every other part under the heat sink is lower
  than 0.9 mm.
- **Numbers:** 21 K/W from the junction to the room. With a 25 W carrier in a room of 40 °C the junction reaches at
  most 122 °C on 80 m, 115 °C on 11 m, 70 °C on 10 m, 69 °C on 40 m and 57 °C on 20 m. The firmware estimates the
  junction from U803 and holds it at 125 °C; on CB channel 41, the lowest frequency of 11 m, that leaves 21 W.

**Questions:** Is a bare die of 1.5 × 1.5 mm under a screwed heat sink a good idea at all, or does it crack? What
would you do against uneven pressure?

### 6. From the stage to the antenna

*Sheets PA networks, Low-pass and RF out; K1101 to K1131, K901, K1201 to K1231, T901, J901.*

- **Relays:** Omron G6K, 0.71 A at 25 W into 50 Ω, 1.2 A into SWR 3. They switch only without RF. The relay of a stage
  sits behind its network, on the 50 Ω side.
- **Low-pass:** 7th order with toroids on T68. The filter alone takes the second harmonic down by 40 to 57 dB.
  Whatever couples from its input to its output goes past it: 0.38 to 0.43 pF as routed, 1 pF is the budget.
- **Coupler:** a Bruene bridge with T901 on an FT37-43 core, 27 to 53 dB of directivity by computation. The firmware
  protects the transistor with it.

**Questions:** Do the input and the output of the filters keep apart well enough on this board? Is T901 (1:10 on an
FT37-43) good enough for 25 W at 3.5 MHz?

### 7. The receiver

*Sheets Band-pass and Receiver; K1301 to K1331, D401, U402, U403.*

- **Way:** the low-pass, K901, a band-pass of two sections, diodes against overload (D401), a switching detector
  SN74CBT3253C, the amplifier LT6231, a codec of 24 bit. There is no preamplifier.
- **Self-calibration:** in transmit a tap 92 dB below the antenna line feeds the receiver, so that the firmware hears
  its own signal and corrects it. The leak of K901 lies only 8 dB (20 m) and 2 dB (10 m) below this tap.

**Questions:** Is a noise figure of 14 to 17 dB good enough for 10 m? What will the detector hear of the converter and
the display?

### 8. The clocks and the front buck

*Sheets Synthesizer and Power; U301, X301, U802, U107.*

- **Transmit clock:** the Si5351 follows the phase through new register values over I²C, about 16,000 times a second.
  CLK_TX runs 125 mm to U802, over solid ground.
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
1:1](osw-print-1to1.pdf). The two smallest cannot: the EPC2052 (nine bumps, own footprint after EPC's data sheet) and
the LMG1020 (six balls, 0.4 mm apart, KiCad's footprint).

**Question:** Who compares these two with the data sheets, pad by pad?

## What is decided

An opinion on it is welcome, but it will not change on this board: a polar transmitter with GaN in class E and a stage
for each band; no clamp at the drain; the Pico 2 as a module; relays for the bands; toroids wound by hand; the size
and the place of the connectors.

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

- [ ] **3D view:** every connector stands at its edge, nothing touches the heat sink, the display clears the toroids.
  Turn it over once: on the bottom sits only the header J903, which the first build leaves out.
- [ ] **Ground plane:** show In1.Cu alone. It is one piece with holes in it, without a track and without a slot under
  the receiver, the clocks and the stages.
- [ ] **Design rules check:** Inspect → Design Rules Checker, with "Refill all zones" and "Test for parity": no error,
  no warning, no unconnected item.

### The supply

- [ ] **Input (J101, F101, Q101, D102):** the pin of the jack is plus: VIN_RAW → F101 → VIN_F → the tab of Q101 →
  +VIN. The bar of D102 points to +VIN.
- [ ] **5 V (U101, U805):** the tab lies in ground copper with many vias. On the bottom below U101 no track cuts the
  copper.
- [ ] **Front buck (U107):** C124 and C125 right at the pins, SW_5VF only between U107, C126 and L102.

### The converter

- [ ] **Bridge (Q701, Q702):** +VIN runs along C710, C709, C708, C703 and C713 to the tab of Q701. SW_ENV is a short,
  wide piece on the top without a via.
- [ ] **Shunt (R703):** two thin tracks start at the inner edges of its pads and go to U702, and nothing else hangs on
  them.
- [ ] **V_ENV:** highlight VENV. The way from R703 to L811, L821, L831 and L841 is 2 mm wide, with several vias where
  it changes the layer.

### The stages

- [ ] **10 m (Q841, U841):** compare every bump with the data sheets. Highlight SK10: five parts, no via, no contact
  to the ground. Highlight G10: from the resistors straight to the gate.
- [ ] **Drain (PA10_D):** from the die along C1131, C1137 and C1132, with two vias to L841. Beyond the outline of the
  die no other net comes closer than 0.6 mm.
- [ ] **Source:** six ground vias beside the bumps, and a ground end with vias at C1131.
- [ ] **20, 40 and 80 m (Q831, Q821, Q811):** the same picture with other values. Count the resistors at the gates:
  two each, on 10 m four.
- [ ] **Delay (U804):** PA_EN_N → R805 and C806 → U804 → R806 → all four drivers.

### The way to the antenna

- [ ] **PA_OUT:** from the four relays K1101 to K1131 to K901, far from the drains.
- [ ] **Low-pass (K1201 to K1231):** highlight LPF_IN, then LPF_OUT. They cross once, at a right angle and with the
  ground plane between them.
- [ ] **Antenna line (T901, J901):** LPF_OUT goes through the hole of T901 to the pin of the jack; R901, R902, D902
  and D903 lie close to it, the two sides alike.

### The receiver and the clocks

- [ ] **Receive (K901, K1301 to K1331, D401, U402):** RX_RF and BPF_OUT keep away from PA_OUT, SW_ENV and the clocks.
- [ ] **I and Q (U402, U403, U501):** the two paths look alike; I_N and Q_N at U403 are short.
- [ ] **Clocks (U301):** R301 and R303 right at the Si5351; CLK_TX and CLK_RX have ground beside them.

### On paper, and at the end

- [ ] **[Print at 1:1](osw-print-1to1.pdf):** measured first, then every connector, toroid, relay and the heat sink
  laid on it.
- [ ] **Silkscreen:** every designator readable and at its part, pin 1 and the polarities visible once the parts are
  on. The texts are placed finely at the very end.
