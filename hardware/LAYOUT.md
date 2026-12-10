# Layout of dev board v0.1

**Status, 5 December 2026: placed, not routed.** The board has its outline, stack-up, net classes, design rules
and ground zones. Every footprint is linked to its symbol and placed in its functional group. The placement is a
starting point: fine placement and routing are done by hand in KiCad. This page explains what is prepared, the
rules behind it, and where the layout decides whether the radio works. New to routing? Start with the
[quick guide](#quick-guide-track-by-track).

![Floor plan with the critical spots](images/devboard-floorplan.png)

*Floor plan. Dashed boxes are the functional groups (also on the layer User.Drawings in KiCad), dashed parts are
not fitted. The numbers mark the [critical spots](#the-critical-spots).*

![3D view of the placed board as fitted for the first tests](images/devboard-3d.png)

*3D view of v0.1 as it is fitted for the first tests: 20 m and 10 m. KiCad leaves out the parts marked DNP: those
of 80 and 40 m, the hybrid path, the display, the loudspeaker amplifier and the accessory port.*

![3D view with every part fitted](images/devboard-3d-allbands.png)

*The same board with every part fitted: thirteen relays, eight band networks and filters on standing toroids, and
every option. Every 3D model is in the repository ([lib/kicad-3dmodels](lib/kicad-3dmodels/README.md),
[lib/osw.3dshapes](lib/osw.3dshapes/README.md)), and [`tools/schgen/render3d.py`](tools/schgen/render3d.py)
draws both images.*

## Quick guide: track by track

*For beginners: every track from where to where, how wide, on which layer, and what matters. The list runs from very
critical to uncritical, which is also a good order for routing: critical tracks get the shortest way. The reasons
are in the [critical spots](#the-critical-spots) below.*

### Working in KiCad

- **Layers:** F.Cu is the top with the parts, B.Cu the bottom. In1.Cu is the solid ground plane: never a track
  there, a rule prevents it. In2.Cu takes power and slow signals. A via connects the layers.
- **Route a track:** press `X`, click the start pad, click the way, click the target pad. `/` switches the posture,
  `Esc` cancels. The thin lines (ratsnest) show what is still open.
- **The width comes by itself:** leave the track width dropdown in the top toolbar at "use netclass width". Every
  track then gets the width and clearance of its net class, and the classes are set up ([table](#net-classes-and-rules)).
  Only two tracks differ, items 1 and 6. For them, `W` and `Shift+W` step through the predefined widths while
  routing (0.2, 0.25, 0.36, 0.5, 0.8, 1.0, 1.2, 1.5 mm), or select the finished track and change it with `E`.
- **Change layers:** before routing, `PgUp` for F.Cu or `PgDn` for B.Cu. While routing, `V` places a via and
  switches the layer.
- **Router mode:** Route → Interactive Router Settings → "Walk Around". New tracks then go around the finished ones;
  "Shove" would push tracks that are already routed, critical ones included.
- **Follow a net:** hover over a pad and press `` ` `` (backtick) to highlight the whole net; `~` or `Esc` clears it.
- **Read a length:** View → Panels → Net Inspector, column Track Length.
- **Ground vias:** `Ctrl+Shift+X` places a free via; set its net to GND with `E`. For a row, select the via, press
  `Ctrl+T` (Array) and enter count and pitch.
- **Two tracks as a pair:** route them one after the other with `X`, the second right next to the first. The
  differential pair router (`6`) only takes nets whose names end in P/N or +/−, so none of the pairs here.
- **In between:** `B` refills the ground zones, Inspect → Design Rules Checker checks the rules.

**What "50 Ω" means here:** a track has 50 Ω on this board when it runs 0.36 mm wide on F.Cu over the ground plane
In1 (net class RF_SIG). There is nothing to compute: the net class sets the width, and the order needs the stack-up
JLC04161H-7628. At 3.5–30 MHz the tracks are far shorter than the wavelength (on 10 m about 6 m on the board), so an
unbroken ground under a track matters more than its exact width. The power tracks (RF_PWR, 0.8 mm) are wider for
current and voltage, about 30 Ω; at these lengths that does no harm.

### Step 0: move these parts together first

The placement from board.py is a draft, and in these groups parts sit too far apart. Move them together with `M`
before routing:

- **Envelope buck:** Q701, Q702, C703, C702 and U701 into one tight block (in the generated placement Q702 sits
  24 mm from C703). The filter L701 → C704 → L702 → C705 → R703 in a line, D701 next to C705.
- **Current sense:** U702 within a few millimetres of R703 (generated: 25 mm).
- **PA:** C805 near the middle of the three transistors (generated: at the lower end, 17 mm from Q801). U802 with
  C802 and C803, the pull-downs R801–R803 and the temperature sensor U803 close to Q801–Q803.
- **Receiver:** the divider U401 next to the QSD U402 (generated: 19 mm).
- **RF out:** D901 at the coil of K901; D902 and D903 symmetric to the coupler T901.
- **Hybrid:** the QSE U604 with R606 and C609 close to the frame SH601.

### Tier 1, very critical: whether the transmitter works cleanly

1. **PA drain (DRAIN):** from the drains of the three BS170 Q801–Q803 to C805, TP801, the choke L801 and the commons
   of the four relays K1101–K1131.
   - How: 0.6 mm wide, 0.6 mm clearance (PA_HV, automatic), on F.Cu as a short star or bus. Only 0.5 mm to the choke
     L801.
   - Watch: up to 51 V of RF. Every piece of copper is a capacitor that detunes the 10 m network: at most ≈ 55 mm
     of track in all, no areas, no detours.
   - KiCad: the length in the Net Inspector, net DRAIN. For the 0.5 mm to L801, step on with `W` while routing.
2. **PA switching loop:** drain → C805 → ground → sources of Q801–Q803.
   - How: as small as possible, the ground end of C805 next to the source pads.
   - Watch: every source pad gets at least two vias right at the pad, down into the ground plane.
3. **Gate drive (G1, G2, G3):** from the driver U802 to the gates of Q801–Q803.
   - How: 0.25 mm (Clock), on F.Cu, short and about equally long. R801–R803 right at the gates, C802 and C803 right
     at the supply pins of U802.
   - KiCad: compare the three lengths in the Net Inspector.
4. **Hot loop of the envelope buck:** C703 and C702 → Q701 → Q702 → ground → back to C703, and the switch node
   SW_ENV to L701 and TP701.
   - How: 1.2 mm (HighCurrent, automatic), all on F.Cu, as small as possible. Ground vias at the source of Q702 and
     at the ground end of C703. GATE_H and GATE_L from U701 short.
   - Watch: SW_ENV is the strongest noise source on the board, with edges of a few nanoseconds and harmonics up into
     20 and 10 m. Keep it small and away from the receiver, the clocks and the RF chain.
5. **Envelope filter and clamp diode:** L701 → C704 → L702 → C705 → R703, then VENV to the choke L801; D701 from
   VENV_F to +VIN.
   - How: 1.2 mm (HighCurrent). Input and output of the filter apart, C704 and C705 with their own ground vias. D701
     by the shortest way to C703.
   - Watch: VENV carries up to ≈ 1 A and stays on an outer layer; the inner copper is too thin.
6. **Current sense at R703 (Kelvin):** two sense tracks from R703 to the inputs of U702.
   - How: 0.25 mm, side by side, each starting at the inner edge of its R703 pad.
   - Watch: the sense tracks belong to the nets VENV_F and VENV and would get 1.2 mm by themselves, so choose the
     width by hand. They must not share copper with the current path.
   - KiCad: step to 0.25 mm with `W` while routing.
7. **Limiter input (LIM_IN, LIM_REF):** inside the frame of the shield can SH601, around the comparator U605.
   - How: 0.25 mm, 0.3 mm clearance (Limiter). LIM_IN and LIM_REF as a short pair. C610, R607, R608, R609 and C611
     right at U605, C612 at its supply pin with its own via.
   - Watch: LIM_OUT leaves the frame on the opposite side, R611 sits at the output pin. No other net passes through
     the frame. Tracks enter the frame on In2 or B.Cu, not through the gaps of the frame pads on F.Cu. A ground via
     along the frame pads every 2–3 mm.
   - KiCad: the rule area `LIMITER` keeps the PA nets out, and the DRC reports violations. The via row with
     `Ctrl+T`.

### Tier 2, critical: clocks and the RF chain

8. **Clocks from the Si5351:** CLK_RX (R301 → divider U401), CLK_QSE (R302 → divider U603), CLK_TX (R303 → selector
   U801 → driver U802), and LIM_OUT from the limiter to U801 (at least 115 mm).
   - How: 0.25 mm (Clock), on F.Cu over In1, point to point without stubs. R301–R304 right at the outputs of U301.
     Three track widths (0.75 mm) to other tracks, or ground fill between.
   - Watch: never parallel to RX_RF, the I/Q lines, audio or the limiter input. The DRC only checks 0.25 mm; keep
     the 0.75 mm yourself. Where a clock changes layer, a ground via goes right next to the signal via. The test
     points TP301–TP303 and TP602 next to the series resistors.
9. **Transmit path to the antenna:** PA_OUT from the four relays K1101–K1131 as one bus to K901, then LPF_IN →
   low-pass bank → LPF_OUT → coupler T901 → BNC jack J901.
   - How: 0.8 mm, 0.6 mm clearance (RF_PWR, automatic), on F.Cu.
   - Watch: PA_OUT away from the drain node, which carries all the harmonics.
10. **Low-pass bank:** per band a relay K12x1 at the left and the ladder C12x1 → L12x1 → C12x2 → L12x2 → C12x3 →
    L12x3 → C12x4 to the right.
    - How: 0.8 mm (RF_PWR). The return from the end of the filter to the relay runs on B.Cu, under the ground plane.
      LPF_IN and LPF_OUT run as two buses along the column of relays; where one has to cross the other, it changes
      to B.Cu at a right angle.
    - Watch: the start and the end of a filter must not see each other: at most ≈ 1 pF from LPF_IN to LPF_OUT, or
      the harmonics get past the filter. Keep the two sides of each relay apart, with ground copper between. Every
      shunt capacitor gets its own vias, and a row of ground vias runs between the rows.
11. **Receiver input RX_RF (50 Ω):** from K901 to the band-pass bank (up to 77 mm), then BPF_OUT to C403 and D401.
    - How: 0.36 mm on F.Cu over In1, which is 50 Ω (RF_SIG, automatic). If possible without a layer change.
    - Watch: not parallel to clocks, PA_OUT or the low-pass bank, and not across rows of signal vias that slot the
      ground plane. D401 gets a short way to ground. In the band-pass bank each filter compact, its input and output
      apart at the relay.
12. **Measurement tap and coupler:** RX_PATH and TAP_ATT at K901, the tap R908 at the antenna line, CPL_A and CPL_B
    at the coupler T901.
    - How: 0.36 mm (RF_SIG). R908 right at the antenna line between T901 and J901. CPL_A and CPL_B symmetric to D902
      and D903, C905 and C906 short. D901 right at the coil of K901.
    - Watch: the tap lies ≈ 85 dB below the antenna line. Whatever couples from PA_OUT or LPF_IN into these tracks
      falsifies the self-calibration: keep them away from those, each as short as possible.

### Tier 3, medium: receiver details and fast digital lines

13. **QSD and I/Q:** LO_RX0 and LO_RX1 from the divider U401 to the QSD U402, the I/Q signals through U403 as RX_I and
    RX_Q to the codec U501.
    - How: 0.25 mm (Clock and Analog, automatic). C406–C409 right at the switch pins of U402, arranged
      symmetrically. Lay out the I and Q paths alike, RX_I and RX_Q as a pair.
    - Watch: I_N and Q_N at U403 are high-impedance: short, and away from clocks and digital lines.
14. **Si5351 bus (SI_SDA, SI_SCL):** from the Pico (GP2, GP3) ≈ 100 mm to U301.
    - How: 0.2 mm, side by side and as directly as possible over In1. R201 and R202 stay at the Pico; a +3.3VA track
      runs to them (0.5 mm, automatic).
    - Watch: the bus is clocked at up to ≈ 1 MHz: away from the receiver and the clock outputs.
15. **I²S to the codec:** BCK (GP10), LRCK (GP11), DIN (GP12), DOUT (GP13) and SCKI (GP21) between the Pico and U501.
    - How: short, point to point, nothing else on them.
    - Watch: the codec is the master and drives BCK, LRCK and DOUT itself; any extra load degrades it.
16. **Display:** DISP_SCK, DISP_MOSI and DISP_DC ≈ 175 mm from R209–R211 at the Pico to J1005.
    - How: together over the unbroken ground plane. The 33 Ω resistors stay at the Pico pins.
    - Watch: DISP_SCK runs at several tens of MHz: away from the receiver, the band-pass bank and the clocks.
17. **Envelope PWM:** ENV_PWM_H and ENV_PWM_L from the Pico to U701.
    - How: 0.25 mm (Clock). R701 and R702 at the inputs of U701.
    - Watch: fast edges, away from the receiver.

### Tier 4, important but forgiving: power

18. **Input:** J101/J102 → F101 → D101 → +VIN.
    - How: 1.2 mm (HighCurrent, automatic). D102 and C101 close to the input.
19. **Copper for U101:** the tab of the 5 V regulator is ground and needs ≥ 6 cm² of ground copper.
    - How: on F.Cu around the tab, as much as there is room for (≈ 1–1.5 cm²). The rest goes on B.Cu right below: a
      ground area of ≥ 5 cm² (about 22 × 23 mm) that no track crosses. A field of vias in and around the tab pad
      joins the two.
    - KiCad: the ground zone on B.Cu is already there; just route no track through it. The via field with `Ctrl+T`.
20. **Power tracks:** +5V, +5VA, +3.3VA, +3V3, VSYS, +5VF, +3V3F, ACC_5V.
    - How: 0.5 mm (Power, automatic). They may run on In2, the power layer. The supply reaches every IC pin through
      the pad of its decoupling capacitor, whose ground via sits at its ground pad.
    - Watch: under a clock or RF track on B.Cu, In2 must be ground, not a power track.

### Tier 5, uncritical

21. **Relay coils:** BAND80_N…BAND10_N and PAN80_N…PAN10_N from the driver U205 to the relays.
    - How: 0.2 mm, on In2 or B.Cu. Slow DC lines; they only need to stay away from the RF.
22. **Slow digital lines:** buttons, encoder, I²C to the OLED, the touch controller and the accessory port, the TR
    line.
    - How: 0.2 mm, any route, but not across the RF areas.
    - Watch: beyond the end of the Pico opposite the USB lies the rule area `PICO_W_ANTENNA`: route GP14–GP17 there
      to the sides.
23. **Jacks:** the RF bypass capacitors C1012–C1015 with short tracks to the tip and ring pads of the microphone and
    key jacks, each with its own ground via. D904 right at J903. C911 and D905 at the RCA jack J902, the anode of
    D905 with its own ground via.

### Finally

24. **Stitch and check:** ground vias along the board edge every 5–10 mm, along the clock and RF tracks and at the
    edges of the ground fill. Then `B` (fill zones) and Inspect → Design Rules Checker with "Test for parity between
    PCB and schematic": no errors. Last, clean up the silkscreen warnings.

## What is prepared

| Item | State |
|---|---|
| Outline | 225 × 120 mm, corners r = 3 mm, six M3 holes on GND (8 December 2026): H1–H4 in the corners, 4 mm from both edges; H5 in the middle at x 112.5 mm, y 50 mm, in the free field between the synthesizer and the relay driver, 9 mm from every courtyard (the clocks pass it on either side); H6 in front of the encoder at x 135.5 mm, y 116 mm, 0.55 mm from the courtyard of SW1001. H5 and H6 carry the board when the encoder or a button is pressed: 0.007–0.04 mm under the encoder instead of 1.2–3.0 mm on the corner holes alone ([sim/mech](../sim/mech/README.md)). The PA25 and the tuner get the same six holes. The three jacks sit in the front edge, and their footprints close the outline there: moving a jack away from the edge opens the outline |
| Stack-up | 4 layers, 1.6 mm, JLCPCB JLC04161H-7628 (see [Stack-up](#stack-up-and-layers)) |
| Net classes and rules | 9 net classes and 4 custom rules (see [Rules](#net-classes-and-rules)) |
| Placement | 404 footprints in 23 groups, no overlapping courtyards. The parts of 80 and 40 m are placed and marked DNP. The large RF, PA and connector parts are placed one by one, the rest follows the layout of their sheet. All toroids stand on the board, both winding ends on pads under the core |
| Zones | GND on all four layers (clearance 0.3 mm, solid to SMD pads, thermal spokes to through-hole pads, except the class E sources). Rule area `LIMITER` around the limiter, rule area `PICO_W_ANTENNA` beyond the antenna end of the Pico |
| Checks | DRC: no errors, schematic parity clean. 350 silkscreen warnings and 499 unconnected items, because nothing is routed yet |

The board is larger than a final radio needs: a development board needs room for test points, probes and rework,
and the limiter sits 142 mm away from the PA (see [spot 1](#1-limiter-input-isolation-from-the-pa)).

## Working on the board

Until fine placement begins, the scripts in [`tools/schgen/`](tools/schgen/) are the source: changes to parts,
connections or the floor plan go into them, and `redraw.py` and `board.py` write the files again. Designators may
be placed in KiCad meanwhile: `board.py` keeps them (in `tools/schgen/designators.json`, relative to their
footprint) and refuses to run after any other edit made in KiCad. Close KiCad before running the scripts.

Once fine placement and routing begin, the KiCad files are the source:

1. **Schematic changes** are made in the schematic editor. In the PCB editor, Tools → Update PCB from Schematic
   (F8) takes them over.
2. **Do not run `tools/schgen/board.py` again.** It refuses to overwrite a board with moved footprints or tracks;
   `--force` would throw the routing away.
3. **Before every commit:** refill the zones (Edit → Fill All Zones, `B`) and run Inspect → Design Rules Checker
   with "Test for parity between PCB and schematic".

A suggested order:

1. Fine placement, spot by spot ([below](#the-critical-spots)), starting with the PA, the envelope buck and the
   RF chain.
2. Route the power loops: class E stage, buck half bridge, current shunt.
3. Route clocks and LO lines, then the RF chain from the PA to the antenna and to the receiver.
4. Route the limiter, the receiver baseband and the codec lines.
5. Route power distribution, then everything else.
6. Add ground stitching vias, refill the zones, run the DRC, and clean up the silkscreen.
7. Check the 3D view: jack fronts, the USB connector of the Pico and the heights for a case (the T68 toroids stand
   ≈ 18 mm high, the encoder shaft ends 26.6 mm above the board; the plate above the board needs a shaft extension
   or a case lowered at the encoder).

## Stack-up and layers

| Layer | Thickness | Use |
|---|---|---|
| F.Cu | 35 µm | parts, RF and clock tracks, short power loops |
| prepreg 7628 | 0.21 mm, εr 4.4 | |
| In1.Cu | 15 µm | **solid ground, no tracks** (enforced by a rule). The reference plane of every track on F.Cu |
| core | 1.07 mm, εr 4.6 | |
| In2.Cu | 15 µm | power tracks and slow signals, the rest filled with ground. The reference plane of B.Cu |
| prepreg 7628 | 0.21 mm, εr 4.4 | |
| B.Cu | 35 µm | signals, ground fill |

What follows from it:

- **Fast tracks go on F.Cu**, 0.21 mm above the solid ground plane. A track on B.Cu uses In2 as its reference: under
  a clock or RF track on B.Cu, In2 must be ground fill, not a power track.
- **50 Ω on F.Cu is 0.36 mm wide** (net class RF_SIG). At 14 MHz a track of a few centimetres is short against the
  wavelength. The width matters less than an unbroken ground plane under the track.
- **High currents stay on the outer layers.** The inner copper is only 15 µm thick: a 1.2 mm track carries about
  0.75 A there at 10 °C rise, against 2.7 A on F.Cu or B.Cu.
- **Copper over In1 adds capacitance**, ≈ 0.19 pF per mm². That matters at the drain node of the PA (spot 2).
- **Order with this stack-up.** At JLCPCB choose JLC04161H-7628. The widths in the net classes are computed for it.

## Net classes and rules

| Class | Track / clearance | Nets | Why |
|---|---|---|---|
| PA_HV | 0.6 / 0.6 mm | drain, the band networks behind their relays (PA80_D…PA10_D, series nodes PA80_S…PA10_S) | up to 51 V peak at 5 W; into a mismatch the firmware keeps it ≤ 54 V. IPC-2221 B2 asks for 0.6 mm from 31 to 150 V. Narrow tracks keep the drain capacitance small (spot 2) |
| RF_PWR | 0.8 / 0.6 mm | PA output, outputs of the band networks, low-pass bank, antenna | 22 V peak at 5 W, ≈ 30 V into an SWR of 2 |
| HighCurrent | 1.2 / 0.25 mm | input, buck switch node, envelope supply | up to ≈ 1 A |
| Limiter | 0.25 / 0.3 mm | QSE output, limiter input and reference | small signal that must stay clean |
| RF_SIG | 0.36 / 0.3 mm | receiver input, band-pass bank, measurement tap, coupler | 50 Ω |
| Clock | 0.25 / 0.25 mm | Si5351 outputs, LO lines, limiter output, gate drive, codec clocks, PWM, display clock | fast edges |
| Analog | 0.25 / 0.25 mm | QSD, I/Q, audio (also the loudspeaker input and the internal microphone), sense lines | sensitive to coupling |
| Power | 0.5 / 0.2 mm | +5V, +5VA, +3.3VA, +3V3, VSYS, +5VF, +3V3F, loudspeaker outputs, backlight, +5 V of the accessory port | |
| Default | 0.2 / 0.2 mm | everything else | |

Vias: 0.6/0.3 mm by default, 0.8/0.4 mm for currents. Board Setup → Net Classes shows the patterns, and the Nets
tab of the Appearance panel colours the classes.

Custom rules in [`osw-devboard.kicad_dru`](osw-devboard/osw-devboard.kicad_dru) (Board Setup → Custom Rules):

1. **In1 is the ground plane:** no tracks on In1.Cu.
2. **Limiter area:** no PA_HV or RF_PWR track, via, pad or zone inside the rule area `LIMITER`.
3. **Class E transistors:** between the pins of a TO-92, 0.2 mm instead of 0.6 mm. Their pins are closer than the
   net class asks for.
4. **Fine pitch:** 0.15 mm between the pins of the Si5351 (U301, MSOP-10), of the ADS1115 (U204, TSSOP-10) and of
   the TCA4307 (U901, VSSOP-8). The ground fill keeps its 0.3 mm.

## The critical spots

The numbers match the floor plan. Spots 1 to 4 decide whether the transmitter works cleanly. Spots 5 to 9 decide
how well the receiver and the self-calibration work.

### 1. Limiter input: isolation from the PA

In the hybrid the limiter drives the PA. Whatever couples from the output back into the limiter input bends the
phase in step with the envelope ([report §4.10](../docs/02-polar-simulation.md)). The limiter input needs **≥ 63 dB
of isolation from the PA output at 5 W, ≈ 70 dB with a 25 W PA.** At 5 W that means less than ≈ 16 mV peak at the
limiter input, against 22 V at the output.

What the placement already does: the limiter (U605 with its input network, in the frame of the shield can SH601)
sits at the left edge, 142 mm from the drain node. The nearest pad with drain or output voltage, at the choke L801,
is 130 mm from the frame. The rule area keeps drain, output and antenna nets out.

What the layout has to do:

- C610, R607 and the reference network R608, R609, C611 sit right at U605, inside the frame. LIM_IN and LIM_REF run
  as a short pair: the comparator has a differential input, and what couples into both equally cancels.
- C612 goes directly at the supply pin of U605, with its own via to ground.
- **Keep the output away from the input.** LIM_OUT is a 3.3 V square wave at the carrier frequency. Coupling back
  into LIM_IN works like positive feedback around a comparator with only a few millivolts of hysteresis. R611 sits
  at the output pin, and LIM_OUT leaves the frame on the side opposite the input.
- Ground fill on all four layers inside the frame, and a row of ground vias along the frame pads, every 2–3 mm.
  No other net passes through the frame.
- The shield can is not fitted (DNP), but the layout must allow it. Bring tracks into the frame on In2 or B.Cu, not
  through the gaps of the frame pads on F.Cu, so that a fitted can sits flat and cannot touch a track.
- The QSE (U604) and its low-pass R606, C609 belong close to the frame, so QSE_OUT stays short.

### 2. Class E stage and the band networks

The drain swings up to 51 V, and the current through the three transistors peaks at ≈ 1.5 A. The drain node reaches
the networks of all four bands: each relay K11x1 connects it to the network of its band (PAx_D) and the network's
output (PAx_O) to PA_OUT. Loop inductance shifts the tuning and causes ringing, and copper area adds capacitance,
which matters most on 10 m.

- **A small drain node:** the drains of Q801–Q803, C805, TP801 and the commons of K1101–K1131. The four relays sit
  in a 2 × 2 block right of the transistors, and these drain pads lie within 22.3 mm; the choke L801 stands above
  the transistors, its drain pad 7.5 mm from Q801. Route DRAIN as a short star or bus from the transistors to the
  four relays.
- **Stray budget: 10 pF.** The simulation assumes 7 pF for the drain tracks, the relay commons, TP801 and the pad
  of L801 ([sim/pa](../sim/pa/README.md)). On 10 m the whole shunt capacitance is 59 pF, and C1131 adds only
  3.3 pF: up to 3 pF more strays are taken up by leaving C1131 out, beyond that the 10 m network detunes. Each
  10 mm² of copper over In1 adds ≈ 2 pF, so keep the drain copper under ≈ 40 mm². The 0.6 mm tracks of the net
  class carry the ≈ 0.6 A of RF current; ≈ 55 mm of drain track then cover ≈ 33 mm².
- **The choke L801** connects with a thin track (0.5 mm): its far end is cold for RF. C804 sits at its supply end,
  with its own vias to ground.
- **The switching loop:** drain → C805 → ground → source → drain, as small as possible. C805 goes between the drain
  node and the sources, with its ground end next to the source pads.
- **Sources straight into the plane:** at least two vias per source pad, directly at the pad. The source pads are
  connected solidly to the ground zones (no thermal spokes); a hotter soldering iron helps.
- **The gate drive:** U802 next to the transistors. G1–G3 short and about equally long. R801–R803 at the gates.
  C802 and C803 directly at the supply pins of U802.
- **Clearance:** 0.6 mm around the drain and the band networks (net class). Mount the TO-92 low, with short legs.
- **Heat, without a heat sink:** into a matched antenna each BS170 loses 0.2–0.4 W at full power: ≈ 85 °C at the
  junction at 25 °C ambient, ≈ 100 °C at 40 °C. A long carrier into a mismatch heats them more (SWR 2: up to 1.1 W
  each), so the firmware holds the stage loss at ≤ 1.5 W on average
  ([sim/pa](../sim/pa/README.md#heat-and-the-firmware-limits)). Wide copper on the source pads helps; the drain
  copper must stay small, see above. U803 sits right at the transistors as the backstop, its ground on the source
  copper.
- **The band networks** (group PA networks): four short rows right of the relay block, C11x1 and C11x2 towards the
  relays, then the standing toroid L11x1 and C11x3. L11x1 sets the output power of its band and is tuned by
  spreading its turns: keep every toroid reachable. Neighbouring rows couple along the toroid axes (k ≈ 0.004),
  which does no harm: only one band is switched in.
- **PA_OUT** from the four relays to K901 runs as one bus with RF_PWR width, away from DRAIN: the drain carries the
  unfiltered waveform with all its harmonics.

### 3. Envelope buck

The half bridge switches the input voltage at 384 kHz with edges of a few nanoseconds. Its 37th harmonic,
14.208 MHz, falls inside the 20 m band, its 73rd to 77th inside 10 m and its 71st, 27.264 MHz, inside 11 m. 80 and
40 m are free of them.

- **The hot loop:** C703 and C702 → Q701 → Q702 → ground → back to C703. All on F.Cu, as small as possible, with
  ground vias at the source of Q702 and at the ground end of C703.
- **A small switch node:** SW_ENV only connects Q701, Q702, L701 and TP701. It is the strongest broadband source on
  the board: keep it away from the receiver, the clocks and the RF chain.
- U701 next to the two FETs, GATE_H and GATE_L short. C701 and C702 at the supply pin of U701, the pull-downs R701
  and R702 at its inputs.
- **The filter in a line:** L701 → C704 → L702 → C705 → R703, with the input and output sides apart. C704 and C705
  get their own ground vias. They must be C0G (C704 in 2220): X7R would add distortion.
- **The clamp diode D701** next to C705, from VENV_F to +VIN by the shortest way to C703. If the load drops away
  while transmitting, it carries the current of L702 (up to ≈ 1 A) for a few microseconds; give it HighCurrent
  width.
- VENV runs to the choke L801 with HighCurrent width.

### 4. Current shunt

R703 (0.1 Ω) measures the PA current through U702.

- **Kelvin connection:** two thin sense tracks from the inner edges of the R703 pads to the inputs of U702, routed
  side by side. They must not share copper with the current path.
- U702 sits within a few millimetres of R703, with C706 at its supply pin.
- The divider R704, R705 taps VENV after the shunt.

### 5. Receiver

- **RX_RF** from the relay K901 to the band-pass bank, up to 77 mm: a 0.36 mm track over In1, not parallel to clocks,
  the PA output or the low-pass bank.
- **Band-pass bank:** four filters in their own group, each relay K13x1 switching the input and the output of its
  filter. Each filter (L13x1, C13x1, L13x2, C13x2) compact, its input and output apart at the relay. The 10 m filter
  also serves 11 m. BPF_OUT runs to C403 and the clamp D401, which gets a short way to ground.
- **QSD:** the sampling capacitors C406–C409 directly at the switch pins of U402, arranged symmetrically.
  C410 and C411 at the common VBIAS point.
- **LO:** the divider U401 next to U402, LO_RX0 and LO_RX1 short (a few millimetres of length difference do not
  matter). CLK_RX from R301 to U401.
- **I/Q amplifier U403:** the inputs I_N and Q_N are high-impedance (470 kΩ feedback). Keep these nodes short and
  away from clocks and digital lines. Lay out the I and Q paths alike.
- **RX_I and RX_Q** run to the codec as a pair, away from the codec clocks.
- **I²S:** the ADC of the PCM3060 is the master and drives BCK, LRCK and DOUT: short tracks to the Pico with nothing
  else on them (TI: heavy loads on them degrade the codec in master mode). SCKI from GPIO21 short as well.

### 6. Si5351 and clocks

- C301 and C302 directly at the supply pins of U301, each with its own ground via.
- The TCXO X301 (2.0 × 1.6 mm) next to U301, its option X302 (3.2 × 2.5 mm) right below it; only one of them is
  fitted. C303 sits between their VDD pads, R307 between their outputs (both fixed in board.py). TCXO_OUT → R307
  → C304 → XA short; the branch to the empty footprint may be a few millimetres long.
- The series resistors R301–R304 directly at the clock outputs.
- **Si5351 bus:** SI_SDA and SI_SCL (GP2/GP3, timed by the PIO at up to ≈ 1 MHz) run ≈ 100 mm from the Pico to
  U301. Route them side by side and as directly as possible over In1, away from the receiver and the clock outputs;
  the pull-ups R201/R202 stay at the Pico. The Si5351 quick test may change their value, not their place. Since 6
  December 2026 they pull up to +3.3VA, the supply of the Si5351, so a thin +3.3VA track runs to them; next to U301
  they would work as well at ≈ 1 MHz.
- **Clock tracks on F.Cu over In1**, with ground fill or at least three track widths of space to other tracks.
  Never parallel to RX_RF, the I/Q lines, audio lines or the limiter input.
- **Long runs:** LIM_OUT runs at least 115 mm to the drive selector U801, CLK_QSE at least 65 mm and CLK_TX at least
  35 mm. At these edge rates they are transmission lines. Route them point to point without stubs, and put the test
  points TP301–TP303 and TP602 next to their series resistors. Where a clock changes layer, put a ground via right
  next to the signal via, so the return current can change planes as well.

### 7. Low-pass bank

Four 7th-order filters, one row per band: 10 m at the top, 80 m at the bottom next to the PA networks. They
attenuate the 2nd harmonic by 40–53 dB and the 3rd by 70–86 dB ([sim/filters](../sim/filters/README.md)), but only if
nothing couples from a filter's input to its output, or from one row into the next.

- Each relay K12x1 sits at the left end of its row and switches the input and the output of its filter. The ladder
  C12x1, L12x1, C12x2, L12x2, C12x3, L12x3, C12x4 runs to the right, and its return to the relay runs on B.Cu, under
  the solid ground of In1: the end of a filter never sees its beginning on the same layer.
- LPF_IN and LPF_OUT run as two buses along the column of relays, to K901 and to the coupler T901. Where one has to
  cross the other or a return, it changes to B.Cu, at a right angle.
- **Coupling past the filter:** a relay's two contacts carry the filter's input and output, and all four relays sit
  on LPF_IN and LPF_OUT. The budget is ≈ 1 pF in all from LPF_IN to LPF_OUT: up to that the 2nd harmonic stays
  within ≈ 3 dB of the filter alone, at 2 pF it reaches −62 dBc on 10 m
  ([sim/filters](../sim/filters/README.md#coupling-around-the-low-pass)). The relays take ≈ 0.35 pF of it (Omron's
  isolation curve, ≈ 0.09 pF per relay from contact to contact, worst case), the copper the rest. Keep the two sides
  of each relay apart, with ground copper between them.
- **Coupling between the toroids:** the two outer toroids of a row must not see each other, |k| < 0.015 for
  −60 dBc on every band. Standing in one plane with the middle one crosswise between them, they stay far below.
- Each shunt capacitor with its own vias to ground, directly at its pad. No shared ground track.
- A row of ground vias between the rows, and between the 80 m row and the PA networks.
- 0.8 mm tracks, 0.6 mm clearance (RF_PWR).

### 8. Power input and 5 V regulator

- U101 (L78M05 in TO-252) dissipates ≈ 1.3 W at 13.8 V while receiving. Transmitting adds two relays and the PA
  driver U802 (≈ 35 mA on 20 m, ≈ 73 mA on 10 m): ≈ 2.0 W on 20 m, up to ≈ 2.3 W on 10 m (review of 6 December
  2026). Its tab is ground: give it **≥ 6 cm² of ground copper** (decided by the owner on 6 December 2026). On F.Cu
  the neighbours (J102, F101, D101, C102 and the places of the buck option) leave only about 1–1.5 cm² around the
  tab. Put the rest on B.Cu right below U101: an unbroken ground area of ≥ 5 cm² that no track crosses, joined to
  the tab by a field of vias in and around its pad, which also reach In1 and In2. Moving the buck option (U102,
  L101, C108–C111) a few millimetres away gives F.Cu more.
- Input path J101/J102 → F101 → D101 → +VIN with HighCurrent width. D102 and C101 close to the input.
- The buck option U102 is not fitted. Keep its loop C108 → U102 → ground small anyway, in case it gets fitted for
  tests.
- U105, the front 5 V regulator (not fitted on the first board), feeds the loudspeaker amplifier and the display.
  At 13.8 V it dissipates ≈ 1.5 W with loud speech and the backlight on, ≈ 3 W with a steady tone at full volume.
  Its tab is ground as well: at least 4 cm², with vias. With JP102 closed instead, U101 takes this load on top of
  its own: ≈ 2.8 W with loud speech, the limit for 4 cm² (README, front supply), which the 6 cm² raise a little.
  While transmitting on 10 m with the front on JP102, a bright display brings U101 to ≈ 2.8 W even with the
  loudspeaker muted.

### 9. T/R relay and measurement tap

K901 joins the PA output, the low-pass input, the receiver path and the measurement tap. While transmitting, the
receiver hangs on the tap for the self-calibration: R908–R911 put it ≈ 85 dB below the antenna line, into the
receiver's 50 Ω (R911 = 2.7 Ω since the review of 6 December 2026). Coupling on the board must stay well below
that. A coupling into RX_RF scales with R911 like the tap; one into the receiver behind the band-pass does not, and
weighs 6 dB more against the tap than with 5.6 Ω.

- **K901 itself** is the first path: with ≈ 0.09 pF from the transmitting pole to the receiving pole (Omron's
  isolation curve, worst case) the PA output reaches the receiver 7–8 dB below the tap on 20 m and only 1.5–2 dB
  below it on 10 m ([sim/filters](../sim/filters/README.md#k901-while-transmitting)). That coupling is linear and
  stays the same during a transmission, so the self-calibration still sees the stage correctly: it only shifts the
  level and phase of the measurement, and the receiver's band-pass removes the harmonics it carries. The copper
  must not add a second path of that size.

- RX_PATH, RX_RF and TAP_ATT away from PA_OUT and LPF_IN, each as short as possible.
- R908 (the tap, 1206) at the antenna line between T901 and J901.
- The coupler: CPL_A and CPL_B symmetric to D902 and D903, the divider C905, C906 short.
- D901 directly at the relay coil.

## Display, loudspeaker and accessory port

Added on 5 December 2026 (README, [front and accessory port](README.md#front-and-accessory-port)).

- **Display lines:** DISP_SCK, DISP_MOSI and DISP_DC run ≈ 175 mm from R209–R211 at the Pico to J1005. Route them
  together over the unbroken ground plane, away from the receiver, the band-pass bank and the clock lines; the
  33 Ω resistors stay at the Pico pins, where they terminate the source. DISP_SCK runs at several tens of MHz and
  is in the Clock class.
- **Touch lines:** CTP_SCL and CTP_SDA (J1005 pins 10 and 12) come from I2C1, best from the OLED header J1001,
  which is the nearest point of the bus. R1025/R1026 sit next to J1005. Without them, the track from the bus to
  their pads is a stub of a few centimetres, which I²C does not mind. Default width; keep the lines with the display
  lines, away from the RF parts.
- **Resistive touch:** the I²C-SPI bridge U1003 (not fitted) sits with C1024, R1028–R1030 and JP1001 at the right
  edge, next to the end of J1005 (group Touch). It takes I2C_SCL and I2C_SDA from the same bus. R1028 (RTP_CLK) and
  R1029 (RTP_MOSI) feed pins 10 and 12 of J1005, the same pins as R1025/R1026. Only one of the two pairs is fitted,
  so the track to the other pair is a stub, which neither I²C nor an SPI at 455 kHz minds. JP1001 joins pin 11 to
  LCD_RST or to the chip select RTP_CS. C1024 right at VDD and VREFP of U1003. Default width.
- **Loudspeaker amplifier:** C1019 and C1020 at the VDD pin of U1002, C1018 at BYPASS. SPK_O1 and SPK_O2 side by
  side to J1006 (they carry opposite currents), 0.5 mm. SPK_IN comes from the break contact of J1004 as an analog
  line, away from the envelope buck and the PA.
- **Accessory port:** the TVS array D904 right at J903, R915/R916 between it and U901, U901 close to the port.
  C911 and the TVS D905 at the RCA jack (the cathode of D905 by the signal holes, its anode with its own ground
  via), Q902 next to them. ACC_5V 0.5 mm from F901. The TR line from U203 is slow and may take any
  route.
- **Front supply:** C118 at the input of U105, C119/C120 at its output, U106 with C121–C123 next to it.

## General rules

- **Every ground pad gets its own via** to In1, right at the pad.
- **Decoupling capacitors** sit at the supply pin. The supply reaches the pin through the capacitor's pad, and the
  capacitor's ground via sits at its ground pad.
- **Keep In1 whole.** Rows of signal vias cut slots into the ground plane, for example under connectors. Do not run
  RF or clock tracks across such a row.
- **Stitching:** ground vias along the board edge every 5–10 mm, along the edges of ground fill on the outer layers,
  and along clock and RF tracks.
- **Digital lines** from the Pico (I²S, I²C, PWM) stay away from the receiver's RF and baseband nodes. The envelope
  PWM lines ENV_PWM_H and ENV_PWM_L carry fast edges as well.
- **Pico 2 W antenna:** the board takes the Pico 2 without W, but a W can be tried in the same socket. Its antenna
  sits at the end opposite the USB, and its datasheet wants it at the board edge with nothing near it. The Pico
  footprint keeps copper out under the antenna (9 × 14 mm, all layers). The rule area `PICO_W_ANTENNA` continues
  that beyond the end of the module, as wide as the Pico, up to the microphone group (≈ 8 × 21 mm): no track, via,
  pad or zone fill on any layer. Route GP14–GP17 at that end of the Pico to the sides.
- **Jack lines:** the RF bypass capacitors C1012–C1015 sit at the tip and ring pads of the microphone and key jacks.
  Connect them to the pads with short tracks, each with its own ground via. RF from the cables then never reaches
  the board.
- **Test points** must stay reachable with a probe. TP801 carries the drain voltage: up to 51 V of RF.
- **Toroids** stand on the board, both winding ends on the pads under the core. A dab of neutral-cure silicone holds
  each core; silicone that cures with acetic acid attacks the copper.
- **Relay coils:** BAND80_N…BAND10_N and PAN80_N…PAN10_N from U205 are slow DC lines. Route them on In2 or B.Cu,
  away from the RF. U205 has its flyback diodes inside, to +5V at its COM pin; its pull-downs R212–R219 lie beside
  its inputs. The relays switch only while the PA is off, so no contact ever switches RF power.

## Check before ordering

- **J102:** the wire entry of the screw terminal must face the rear edge. Its footprint marks the entry on F.Fab.
- **Accessory port:** the wire entry of J903 faces the rear edge; the socket of the RCA jack J902 reaches ≈ 6 mm
  beyond it. The entry of the loudspeaker terminal J1006 faces the front edge.
- **Footprints drawn from datasheets** (`osw:L_Toroid_T37_Vertical`, `osw:L_Toroid_T50_Vertical`,
  `osw:L_Toroid_T68_Vertical`, `osw:T_Toroid_FT37_Coupler_Vertical`, the Würth BNC jack, encoder and screw
  terminals, the RCA jack J902 and the 2.0 × 1.6 mm TCXO X301): print them at 1:1 and put the wound parts and the
  connectors on them. Both holes on the axis of the RCA jack carry the signal, because its datasheet does not say
  clearly which one is the centre contact: check that on the first part.
- **Jacks and USB:** fronts flush with the edges, as in the 3D view.
- **BNC J901:** its block ends 0.75 mm inside the rear edge, and the tube with the bayonet reaches 17.4 mm beyond
  it. The pads of its posts keep 0.75 mm from the edge.
- **Silkscreen:** fix the 329 warnings; reference designators must stay readable next to their parts.
- **DRC** without errors, parity clean, zones filled.
- **Values:** the points critical for operation were reviewed on 5 December 2026; an expert still checks the
  schematic ([README](README.md), Open points).

## Floor plan

| Area | Content | Reason |
|---|---|---|
| Rear left | Power | next to the DC input |
| Rear middle | Accessory port (terminal, RCA jack) at the edge, the codec below it, receiver | the cables of an external PA come in next to the DC input; short I/Q lines to the codec |
| Rear, right of the receiver | Band-pass bank, the relay driver U205 below it | between K901 and the detector. U205 drives the relays of all three banks |
| Rear, right of the band-pass | RF out: K901, coupler, BNC | the antenna at the rear edge. K901 between the PA, the low-pass bank and the receiver |
| Right, top | Low-pass bank, 10 m at the top, 80 m at the bottom | relays in a column next to RF out, so that LPF_IN and LPF_OUT stay short |
| Right, bottom | PA networks, the 2 × 2 relay block at the transistors | a small drain node. The networks next to the low-pass bank, separated by a row of ground vias |
| Middle | PA, envelope, synthesizer | the envelope supply next to the PA; clocks to the receiver, the QSE and the PA |
| Left | Limiter, hybrid | as far from the PA as the board allows |
| Front | MCU, microphone, phones, key, controls | USB of the Pico at the left edge, jacks and controls at the front |
| Front right | Display header with the touch bridge at its end, front supply, loudspeaker amplifier | under the display on the plate, far from the receiver |

With the toroids standing, the low-pass bank (about 53 mm high) and the four PA networks (about 32 mm) fit above
each other in 120 mm: the bank adds 45 mm to the width of the single-band board (180 × 120 mm).

[`tools/schgen/board.py`](tools/schgen/board.py) wrote this preparation, and
[`tools/schgen/floorplan.py`](tools/schgen/floorplan.py) draws the floor plan figure from the board file.
