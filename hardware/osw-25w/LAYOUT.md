# Layout of OSW v0.3

**v0.3 placed on 22 December 2026 and routed on 23 December 2026** ([routing of
v0.3](#routing-of-v03-from-22-december-2026), at the end of this page). `board.py` placed the 25 W board of 275 × 150 mm in the floor plan the
owner approved on 21 December 2026: the four stages under the heat sink at the front right, their networks in lanes
behind it, the low-pass bank at the rear right, the envelope converter between the relay driver and the controls. DRC
without errors (silkscreen warnings only, all gone since 24 December 2026), parity clean, `layoutcheck.py` passes with every way straight from pad to
pad. What was placed where, what to watch when routing, and the targets of the layout check:
[placement of v0.3](#placement-of-v03-22-december-2026), at the end of this page. The quick guide, the rules and the
critical spots below describe v0.3 (brought up to date in the review of 22 December 2026); the next paragraph and the
floor plan of v0.2 are the history of v0.2, routed on 15 December 2026 and archived on the tag `osw-v0.2`. The figures
show v0.3.

**v0.2: routed and reviewed, 15 December 2026: ready to order.** The owner went over the routing by hand in KiCad (small
changes on DISP_DC, DISP_MOSI, FWD and I2C_SCL). A review for the board house followed: 23 vias had their hole in an
SMD pad or less than 0.07 mm from it (0805 resistors and capacitors, SOT-23 pins, D103, F101, C703), where solder
would run into the hole. They moved beside their pads, their tracks along and a short stub to the pad; the three
vias in the pad of C204 became one beside it, and two of their B.Cu ways end at the +3V3 via below the pad. At
C703, R704 and R1024 the ring still touches the pad, the hole lies at least 0.1 mm outside it, under the solder
mask. Only the thermal vias in the pads of U101 and U107 stay, and one via in the large pad of D101 (2.5 × 1.8 mm),
between the 1.2 mm tracks of VIN_RAW and +VIN. `stitch.py` then put two ground vias into fill the moves had cut.
Last, the owner labelled the board: 28 texts on F.Silkscreen (the title block, the connectors and controls, the
jumpers, the input range and the polarities, each checked against its net); the six small ones have 0.15 mm strokes
like the designators, JP201's designator sits above the jumper and TP103's 0.9 mm to the left, off the title block.
DRC without errors and warnings, no unconnected items, parity clean, `layoutcheck.py --strict` passes; the
fabrication files are written again ([README](README.md#fabrication-files)), and `tools/schgen/layers.py` draws the
four copper layers ([pictures](README.md#pcb)). All seven Tier 1 items are routed. The envelope filter
feeds L801 on F.Cu, D701 returns to C703 on B.Cu, and two separate 0.25 mm sense tracks run from R703 to U702. The
front buck U107 has a 4.99 mm switch net and twelve ground vias in its exposed pad. At U802 the nearest driver
outputs to G1, G2 and G3 run 9.66, 10.03 and 9.70 mm to the transistor gates. Each second buffer output adds 9.30 mm.
All three run on F.Cu above ground on In1. The Si5351 clock routes, including the raw nets at their series
resistors, measure 22.84 mm for CLK_RX, 78.12 mm for CLK_TX and 92.02 mm for CLK_MON. The divider U401 is
10.3 mm from the mixer U402, centre to centre. All four PA matching networks now feed K901 pin 14 through
PA_OUT. The four low-pass filters run from K901 pin 11 to T901 pin 1. The antenna line from T901 pin 2 to J901,
both coupler detectors and the measurement tap to K901 are routed. All four band-pass filters connect the
50 Ω receiver input to the clamp and U402. The divider, local oscillator outputs, QSD, bias and both I/Q
channels through the codec inputs are routed. The Pico connects to the codec digital interface and both
Si5351 control pins. The three display signals, backlight and touch interface are routed. From the Pico through
R209–R211 to J1005, SCK measures 36.8 mm, MOSI 34.2 mm and D/C 35.5 mm. SCK stays on F.Cu. The two
0.25 mm envelope PWM nets measure 34.3 mm (H) and 46.8 mm (L), including their pull-down branches. C703
receives the protected input supply. Both I_PA and VENV_SENSE reach U204 over an adjoining ground plane.
**14 December 2026:** the supplies are routed (section a, with [`tools/schgen/route.py`](#router)): +VIN to U103,
+5V, +5VA, +3.3VA, +3V3, +5VF, 5V_LDO_IN, 3V3_EXT, 3V3_EN and VIN_SENSE, in their net-class widths (Power 0.5 mm,
mostly on In2, vias 0.8/0.4 mm), each regulator and decoupling capacitor with its own ground via. C112, C115 and
C117 moved so that the supply runs through the capacitor pads; U202 with C201, C202 and JP202 moved out from under
the display, between SW201 and TP202. The accessory port moved to the front right ([below](#display-loudspeaker-and-accessory-port)).
DRC without errors, parity clean, `layoutcheck.py --strict` passes (U101 copper 6.59 cm²); 131 connections remain
(the signals, and ACC_5V at the port). Later that day the relay coils and U205 with the BAND, PAN and TX11_EN lines
from U203 (section b, ground vias at R212–R219 and U205): 101 connections remain. Before section c, every ground
pin of U203, U204 and U501 got its own via. Then section c, the control lines from the Pico, U203 and U204 to the
front controls, the PA driver, the codec and the SWR bridge: 65 connections remained. The encoder lines leave the
Pico under its body, past the antenna keep-out, and run on B.Cu along the front edge below the envelope stage. Then
section d, the front audio: 22 connections remain, all at the accessory port. The speaker lines from U1002 to J1006
stay clear of the PA current monitor U702 and its shunt R703; since 15 December they run as a pair (SPK_O1 under
SPK_O2 on the diagonal, then side by side along the front edge), so that the bridge current encloses little area.
On 15 December section e, the accessory port with I²C to U901 and TR to Q901 and R917: every
connection is routed, DRC without errors and without unconnected items. SCL runs from R204 through the gap between
VENV_SENSE and VENV beside the PA, SDA down the left side of the +3V3 line and under U702 on B.Cu; both pass under
VENV and reach U901 along the front. D904 pin 2 has its own ground via. Then the ground stitching: 174 vias along
the board edge (about every 6 mm), along clock and RF tracks (a ground via within 4 mm of every point) and in the
ground fill of F.Cu, In2.Cu and B.Cu (a ground via within 10 mm of every point, measured inside the fill), outside
the courtyards; they bring back most of the fill pieces KiCad had removed as islands. Then the silkscreen: six
designators moved off pads and outlines, that of U101 off the rear edge, and the jacks J1002–J1004 and J101 take
copies of their KiCad footprints from `lib/osw.pretty` whose outlines end 0.25 mm inside the board edge and beside
the notch: the DRC finds nothing at all, not even a warning. Six control lines got new ways with fewer vias
([router](#router), one net after the other): PA_EN_N 13 → 6 vias, TR 9 → 6 (212 → 177 mm), REF 7 → 5, BTN2_N
6 → 1, ENC_SW 6 → 3, TEMP_PA 6 → 4 (its escapes at U204 and U803 kept), 25 instead of 47 at about the same length;
`stitch.py` then put four ground vias into fill the old ways had cut off. The 3D check (step 7 below) passes: the
jack fronts at the front edge, the USB connector of the Pico at the left edge, at most 6.0 mm under the display, the
display glass 22.65 mm above the board over the tallest toroid (L1101, 18.8 mm), only the encoder shaft higher. The
fabrication files are in `fab/` ([README](README.md#fabrication-files)), written again after the review.
Continue from `osw.kicad_pcb`. The placement figures below show the original floor plan.
The board has its outline,
stack-up, net classes, design rules and ground zones, and every footprint is linked to its symbol. The parts sit in
the floor plan the owner approved on 10 December 2026: the display over the front left, the Pico behind it, the
receiver at the rear edge, as far from the front buck as the board allows ([floor plan](#floor-plan)). Fine
placement and routing are done by hand in KiCad. This page explains what is prepared, the
rules behind it, and where the layout decides whether the radio works. New to routing? Start with the
[quick guide](#quick-guide-track-by-track).

![Floor plan with the critical spots](images/osw-floorplan.png)

*Floor plan of v0.3, as placed on 22 December 2026. Dashed boxes are the functional groups (also on the layer
User.Drawings in KiCad), dashed parts are not fitted (the stages of 80 and 40 m in the first build). The teal frame is
the 4″ display above the board (User.Comments in KiCad): the parts below it are 7 mm high at most. The numbers mark
the [critical spots](#the-critical-spots); spot 2 is the 11+10 m stage.*

![3D view with every part fitted](images/osw-3d-allbands.png)

*v0.3 with every part, the stages of 80 and 40 m and the fallbacks that the first build leaves out included: the
heat sink over the four stages at the front right, the networks behind it with their T106 inductors lying flat and
their T68 chokes standing, thirteen relays. The display is left out so that the parts below it show; its four standoffs stand at
H3, H5, H7 and H8 ([with the display](images/osw-3d-display.png),
[straight from the front](images/osw-3d-front.png)). Every 3D model is in the repository
([lib/kicad-3dmodels](../lib/kicad-3dmodels/README.md),
[lib/osw.3dshapes](../lib/osw.3dshapes/README.md)), and [`tools/schgen/render3d.py`](../tools/schgen/render3d.py) draws
the images.*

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
  A few tracks differ: the sense tracks (item 6), the thin branches of +VIN to small loads, and V_ENV where it gets
  wider than 2 mm (item 5). For them, `W` and `Shift+W` step through the predefined widths while routing (0.2, 0.25,
  0.36, 0.5, 0.8, 1.0, 1.2, 1.5, 2.0, 3.0 mm), or select the finished track and change its width with `E`.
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

### Step 0: the placement

The placement of v0.3 comes from `board.py` ([placement of v0.3](#placement-of-v03-22-december-2026)), which puts
every critical group together: each LMG1020 2.3 mm from its die with its gate resistors and capacitors around the
balls, each network in its lane behind its stage, the envelope converter in one block, the receiver, the synthesizer
and the front buck where the routed v0.2 had them. Nothing has to move before routing; if something must, move the
whole group and run the layout check again.

[`tools/schgen/layoutcheck.py`](../tools/schgen/layoutcheck.py) measures the critical ways of this list, item by item,
against a target: straight from pad to pad as long as a net has no tracks, then its tracks. It also checks the
distance from the front buck to the receiver mixer and the heights of the parts under the display, under the heat
sink and under the front plate. It runs with KiCad's Python and in the workflow hardware.yml on every push, with
`--strict`, as the board is routed (`ROUTED` in the workflow is `"true"`).

### Tier 1, very critical: whether the transmitter works cleanly

1. **Gate loops (net class Gate: Gb, OHb, OLb, SKb of each band b):** from each LMG1020 U811–U841 through its gate
   resistors to the gate bump of its EPC2052 Q811–Q841, and back from the Kelvin source bump 2 to the driver's GND
   ball (SKb).
   - How: the placement sets the loop (`GATE_R_AT` in `board.py`, 22 December 2026). The driver sits 2 mm right of
     the die, so SKb runs straight from bump 2 to its GND ball. R8x1 (OUTH) stands upright right at the balls, and
     the OUTL track runs under its body to R8x2 (OUTL) beside it. On 10 m R843 stands next to R841, with R842 and
     R844 beyond them. The G pads of the resistors lie at the bottom, on a G track of 0.8 mm back to the gate bump.
     C8x1 (100 nF) lies right above VDD, with its SKb pad over the SK link; C8x2 (1 µF) and C8x4 (1 nF from
     DRV_DIS) lie above it. IN+ and IN− leave the loop through one via each: IN+ to R8x5 (33 Ω) below the G track,
     IN− to C8x4. Everything is on F.Cu, at least 0.2 mm where the tracks enter the 0.4 mm balls.
   - Why so tight: the ball map of the LMG1020 is the mirror image of the die's bumps, so the G track has to go
     around the driver's IN row. Placed that way, the turn-on loop computes to about 3.0 nH and the turn-off loop to
     about 3.1 nH (10 m: 3.0/3.8 and 3.8/4.5 nH for its two branches). The first placement gave 6.2 and 4.5 nH. The
     bodies keep 0.2 mm apart, the pads 0.15 mm; the courtyards overlap, which a rule of `osw.kicad_dru` allows for
     the parts of one stage.
   - Watch: SKb meets GND only inside the die, at bumps 2 and 3 next to the gate (bump 3 since P2). No via and no
     copper from SKb to the ground plane, or the drain current's di/dt enters the gate loop. Keep each loop small, over
     solid ground on In1. `sim/pa` computes each stage with its loops as routed (`LAYOUT` in `pa25.py`): with 3.1 nH,
     the 1.1 nH at the drain of item 2 and 4.7 Ω in OUTH and OUTL, the gate of the 80 m stage peaks at 5.25 V into
     50 Ω and at 5.6 V into SWR 3 at a 5.2 V supply; the gate is rated 6 V at most ([NEXT.md](../../NEXT.md), P1).
2. **Drain node of each band (PA_HV: PA80_D…PA10_D):** from the three drain bumps of the die to the shunt
   capacitors C11x1 and C11x4–C11x6, the series capacitors C11x2 and C11x7, the choke L8x1 and TP8x1.
   - How (routed): the three drain bumps join on a neck of 0.3 mm, 0.6 mm from the SKb pad of C8x1. It widens left
     of the gate capacitors to a body of about 1.9 mm and between the two columns of capacitors to a bar of 1.3 mm,
     down to the third row. Two 0.8/0.4 mm vias in the bar take it to B.Cu, where a 1.2 mm track runs under the
     capacitor block to the choke's pin 2; TP8x1 hangs on the choke's pad on F.Cu. PA_HV keeps 0.6 mm to every other
     net outside the die's courtyard. Each node has 40–46 mm² of copper on F.Cu and B.Cu, about 9–10.5 pF over the
     planes, within the 20 pF of strays of the model. The series node PAb_S runs on F.Cu, 0.6 mm, from the series
     capacitors between the test point and C11x8 to L11x1 (on 20 m straight up). The series capacitors are a few ohms
     at the band, so its 3.6–4.7 pF act at the drain as well: 13–15 pF of strays in all.
   - Watch: into SWR 3 at full V_ENV the drain swings to 77, 89 and 75 V on 80, 40 and 20 m and to 68 V on 11+10 m,
     of the 100 V of the EPC2052 (48–64 V into 50 Ω). The routed strip puts 1.1 nH between the drain and the first
     row of shunt capacitors: the neck between the bumps, the strip and the mounted inductance of a 1206. `sim/pa`
     computes with it (`LAYOUT` in `pa25.py`; with the 0.3 nH assumed before routing it gave 67–69 V,
     [NEXT.md](../../NEXT.md), P3) and allows 20 pF of strays; every 10 mm² of copper over In1 adds ≈ 2 pF. So the shunt
     capacitors take the row at the die first (`pa_networks` in `board.py`), and the strip widens as soon as it leaves
     the die. On 11+10 m the transistor's own capacitance is the whole shunt capacitance (C1131, 4.7 pF, trims): no
     areas, no detours. Targets of the layout check: 50 mm on 80 and 40 m,
     40 mm on 20 and 11+10 m (33.3, 33.3, 33.1 and 33.3 mm as routed), and at most 50 mm² of copper.
3. **Switching loop and sources:** drain bumps → shunt capacitors → ground → source bumps 7, 8 and 9 of the die.
   Bump 3 lies between the drain strip, SKb and C8x1, where no ground track reaches it; it belongs to SKb
   ([NEXT.md](../../NEXT.md), P2).
   - How: the ground ends of the shunt capacitors next to the die; the source bumps on a solid F.Cu area with a row of
     ground vias right beside the die, down into the plane. Under the heat sink only parts below 0.9 mm.
   - Watch: the drain current, about 3 A on average with peaks of several amperes, closes through this loop; every
     0.1 nH in it adds ringing and loss.
4. **Hot loop of the envelope buck:** C703, C708–C710 and C713 → Q701 (its tab is +VIN) → SW_ENV → Q702 → ground →
   back to the capacitors.
   - How: SW_ENV 1.2 mm (Switch), +VIN 2 mm (HighCurrent), all on F.Cu, as small as possible. Ground vias at the
     sources of Q702 and at the ground ends
     of the capacitors. GATE_H through R707 and GATE_L through R708 short, C711 between HB and HS right at U701.
   - Watch: SW_ENV is the strongest noise source on the board, with edges of a few nanoseconds and harmonics up into
     20, 11 and 10 m. Keep it small and away from the receiver, the clocks and the RF chain.
5. **Envelope filter, V_ENV and the clamp diode:** L701 → C704 → L702 → C705 → R703, then VENV to the four chokes
   L811–L841; D701 from VENV_F to +VIN.
   - How: up to ≈ 3 A at a 25 W carrier, 5.5–7 A for milliseconds into SWR 3: only on F.Cu or B.Cu, never on In2,
     whose 15 µm carry ≈ 0.8 A on 1.2 mm for 10 K. VENV runs ≈ 118 mm from R703 to the farthest choke: at least
     2 mm wide on an outer layer, or on F.Cu and B.Cu in parallel with vias every ≈ 10 mm. At every layer change
     several 0.8/0.4 mm vias (≈ 1 A each). C704 and C705 with their own ground vias, D701 by the shortest way to
     C703.
   - Watch: 1.2 mm on an outer layer warm up by ≈ 12 K at 3 A and drop ≈ 0.12 V over 100 mm.
6. **Current sense at R703 (Kelvin):** two sense tracks from R703 (20 mΩ) to the inputs of U702.
   - How: 0.25 mm, side by side, each starting at the inner edge of its R703 pad.
   - Watch: the sense tracks belong to the nets VENV_F and VENV and would get the HighCurrent width by themselves,
     so choose the width by hand. They must not share copper with the current path.
   - KiCad: step to 0.25 mm with `W` while routing.
7. **Hot loop of the front buck:** C124/C125 → VIN of U107 → SW_5VF → L102 → C128/C129 → ground → back to C124.
   - How: SW_5VF 1.2 mm (Switch, automatic), all on F.Cu, as short as the pins allow. C124 and C125 right at
     VIN and PGND, C126 between CBOOT and SW right at the pins, C127 at VCC. The exposed pad gets at least 4 × 3
     vias into the ground plane.
   - Watch: SW_5VF switches +VIN at 2.14 MHz with edges of a few nanoseconds, the second switch node on the board
     after SW_ENV. Keep it small and away from the receiver, the clocks and the RF chain.

### Tier 2, critical: clocks and the RF chain

8. **Clocks:** CLK_RX (R301 → divider U401) and CLK_TX (R303 → driver U802) from the Si5351, and CLK_5VF from the
   Pico (R220 → SYNC/MODE of U107).
   - How: 0.25 mm (Clock), on F.Cu over In1, point to point without stubs. R301, R303 and R304 right at the
     outputs of U301, R220 right at GP4. Three track widths (0.75 mm) to other tracks, or ground fill between.
   - Watch: never parallel to RX_RF, the I/Q lines or audio. The Si5351 clearance rule checks 0.75 mm to RF_SIG
     and Analog copper on the same layer. Where a clock changes layer, a ground via goes right next to the signal via. The test
     points TP301 and TP303 next to the series resistors.
9. **Transmit path to the antenna:** PA_OUT from the four relays K1101–K1131 as one bus to K901, then LPF_IN →
   low-pass bank → LPF_OUT → coupler T901 → BNC jack J901.
   - How: 0.8 mm, 0.6 mm clearance (RF_PWR, automatic), on F.Cu or B.Cu; In2 only for short crossings, its 15 µm
     warm up at the 0.7 A of a 25 W carrier (1.2 A into SWR 3).
   - Watch: PA_OUT away from the drain nodes, which carry all the harmonics.
10. **Low-pass bank:** per band a relay K12x1 at the left and the ladder C12x1 → L12x1 → C12x2 → L12x2 → C12x3 →
    L12x3 → C12x4 to the right.
    - How: 0.8 mm (RF_PWR). The return from the end of the filter to the relay runs on B.Cu, under the ground plane.
      LPF_IN and LPF_OUT run as two buses along the column of relays; where one has to cross the other, it changes
      to B.Cu at a right angle.
    - Watch: the start and the end of a filter must not see each other: at most ≈ 1 pF from LPF_IN to LPF_OUT, or
      the harmonics get past the filter. Keep the two sides of each relay apart, with ground copper between. Every
      shunt capacitor gets its own vias, and a row of ground vias runs between the rows.
11. **Receiver input RX_RF (50 Ω):** from K901 to the band-pass bank (≈ 64 mm straight), then BPF_OUT
    to C403 and D401.
    - How: 0.36 mm on F.Cu over In1, which is 50 Ω (RF_SIG, automatic). If possible without a layer change.
    - Watch: not parallel to clocks, PA_OUT or the low-pass bank, and not across rows of signal vias that slot the
      ground plane. D401 gets a short way to ground. In the band-pass bank each filter compact, its input and output
      apart at the relay.
12. **Measurement tap and coupler:** RX_PATH and TAP_ATT at K901, the tap R908 at the antenna line, CPL_A and CPL_B
    at the coupler T901.
    - How: 0.36 mm (RF_SIG). R908 right at the antenna line between T901 and J901. CPL_A and CPL_B symmetric to D902
      and D903, C905 and C906 short. D901 right at the coil of K901.
    - Watch: the tap lies ≈ 92 dB below the antenna line. Whatever couples from PA_OUT or LPF_IN into these tracks
      falsifies the self-calibration: keep them away from those, each as short as possible.

### Tier 3, medium: receiver details and fast digital lines

13. **QSD and I/Q:** LO_RX0 and LO_RX1 from the divider U401 to the QSD U402, the I/Q signals through U403 as RX_I and
    RX_Q to the codec U501.
    - How: 0.25 mm (Clock and Analog, automatic). C406–C409 right at the switch pins of U402, arranged
      symmetrically. Lay out the I and Q paths alike, RX_I and RX_Q as a pair.
    - Watch: I_N and Q_N at U403 are high-impedance: short, and away from clocks and digital lines.
14. **Si5351 bus (SI_SDA, SI_SCL):** from the Pico (GP18, GP19) ≈ 55 mm to U301.
    - How: 0.2 mm, side by side and as directly as possible over In1. The pull-ups R201 and R202 sit near U301,
      where +3.3VA is at hand.
    - Watch: the bus is clocked at up to ≈ 1 MHz: away from the receiver and the clock outputs.
15. **I²S to the codec:** BCK (GP10), LRCK (GP11), DIN (GP12), DOUT (GP13) and SCKI (GP21) between the Pico and U501,
    29–39 mm.
    - How: short, point to point, nothing else on them.
    - Watch: the codec is the master and drives BCK, LRCK and DOUT itself; any extra load degrades it.
16. **Display:** DISP_SCK, DISP_MOSI and DISP_DC ≈ 63 mm from R209–R211 at the Pico to J1005 (v0.2: ≈ 33 mm; the
    display moved 30 mm to the front).
    - How: together over the unbroken ground plane. The 33 Ω resistors stay at the Pico pins.
    - Watch: DISP_SCK runs at several tens of MHz: away from the receiver, the band-pass bank and the clocks.
17. **Envelope PWM:** ENV_PWM_H and ENV_PWM_L from the Pico to U701, ≈ 65 mm straight (85 and 81 mm as routed,
    [step 10](#routing-of-v03-from-22-december-2026)).
    - How: 0.25 mm (Clock). R701 and R702 at the inputs of U701.
    - Watch: fast edges, away from the receiver.

### Tier 4, important but forgiving: power

18. **Input:** J101/J102 → F101 → Q101 → +VIN, up to ≈ 3 A (6.6 A for milliseconds into SWR 3).
    - How: 2.0 mm (HighCurrent, automatic), on F.Cu and B.Cu only, wider where there is room; +VIN to the half
      bridge and its capacitors
      as directly as possible. D102 and C101 close to the input.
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
22. **Slow digital lines:** buttons, encoder, I²C to the touch bridge and the accessory port, the TR
    line (from U203 through R917 to J903).
    - How: 0.2 mm, any route, but not across the RF areas.
    - Watch: beyond the end of the Pico opposite the USB lies the rule area `PICO_W_ANTENNA`: route GP14–GP17 there
      to the sides.
23. **Jacks:** the RF bypass capacitors C1012–C1015 with short tracks to the tip and ring pads of the microphone and
    key jacks, each with its own ground via. The internal microphone MK1001 with C1016 on the break contact of J1002
    (Analog). D904 right at J903, C916 at the TR pin.

### Finally

24. **Stitch and check:** ground vias along the board edge every 5–10 mm, along the clock and RF tracks and at the
    edges of the ground fill. Then `B` (fill zones) and Inspect → Design Rules Checker with "Test for parity between
    PCB and schematic": no errors. Then `tools/schgen/layoutcheck.py --strict`: every critical way within its target.
    Last, clean up the silkscreen warnings.

## What is prepared

| Item | State |
|---|---|
| Outline | 275 × 150 mm (v0.3), corners r = 3 mm, eleven M3 holes on GND: H1 (4, 4), H2 (271, 4) and H3 (4, 146) in three corners, H4 on the right edge (271, 50.5), H5 (106.04, 91.1) and H7 (4, 91.1) under the rear corners of the display, H6 in front of the encoder (135.5, 146), H8 (106.04, 146) for the display alone, since 27 December 2026 H9 (178, 4) beside the antenna jack, H10 (119, 4) on the rear edge and H11 (216, 52.5) between the low-pass bank and the networks; the spacers MP804 and MP805 at the front corners of the heat sink are columns of the stack as well ([sim/mech](../../sim/mech/README.md)). The three jacks sit in the front edge, and their footprints close the outline there: moving a jack away from the edge opens the outline |
| Stack-up | 4 layers, 1.6 mm, JLCPCB JLC04161H-7628 (see [Stack-up](#stack-up-and-layers)) |
| Net classes and rules | 9 net classes besides Default and 3 custom rules (see [Rules](#net-classes-and-rules)) |
| Placement | 443 footprints (61 not fitted in the first build), no overlapping courtyards, in the floor plan approved on 21 December 2026 ([placement of v0.3](#placement-of-v03-22-december-2026)). The low-pass toroids and the RF chokes stand on the board, both winding ends on pads under the core; the series inductors of the networks (T106) lie flat |
| Display | The outline of the 4″ module MSP4021 on User.Comments, 108.0 × 61.7 mm over the front left (x 1.0–109.0 mm, y 87.7–149.4 mm), from the module's drawing. Every part below it is 7 mm high at most: the layout check finds 5.4 mm ([display](#display-loudspeaker-and-accessory-port)) |
| Zones | GND on all four layers (clearance 0.3 mm, solid to SMD pads, thermal spokes to through-hole pads). Rule area `PICO_W_ANTENNA` beyond the antenna end of the Pico |
| Checks | v0.3, routed (23 December 2026): DRC without errors, warnings and unconnected items (the last 58 silkscreen warnings, in the gate loops, went on 24 December 2026), parity clean; `layoutcheck.py --strict` passes, and the workflow holds it. v0.2 was routed without errors, warnings and unconnected items (15 December 2026) |

The board grew from the 225 × 120 mm of v0.1 and v0.2 to 275 × 150 mm for the four 25 W stages, their heat sink and
the converter for 3 A; the tuner of the stack gets the same outline and holes.

## Working on the board

The routed board is its own source: changes go into `osw.kicad_pcb`, in KiCad or with the [router](#router). The
schematic is drawn by the scripts in [`tools/schgen/`](../tools/schgen/). Close KiCad before running one of them.

1. **Schematic changes** go into `design.py` (parts, nets) and `sheets.py` (drawing), and `redraw.py` writes the
   sheets again; it refuses if a sheet was edited in KiCad. In the PCB editor, Tools → Update PCB from Schematic (F8)
   takes the changes over, or without KiCad `update.py`: called alone it lists what the board lacks, with `--apply` it
   takes it over, refills the zones and saves. A new part needs its place there (`--apply H9=178,4`), in mm from the
   rear left corner as in this guide; new connections are routed afterwards. Then `fab.py --docs` writes the BOM and the
   schematic as PDF again.
2. **Do not run `tools/schgen/board.py` again.** It builds the board without the routing, so it refuses to overwrite
   one with moved footprints or tracks; `--force` would throw the routing away.
3. **Before every commit:** refill the zones (Edit → Fill All Zones, `B`) and run Inspect → Design Rules Checker
   with "Test for parity between PCB and schematic". Then run `tools/schgen/layoutcheck.py` (with KiCad closed): the
   lengths of the critical ways, the distance from the front buck to the receiver and the heights under the
   display.

A suggested order:

1. Fine placement, spot by spot ([below](#the-critical-spots)), starting with the PA, the envelope buck and the
   RF chain.
2. Route the power loops: class E stage, buck half bridge, current shunt.
3. Route clocks and LO lines, then the RF chain from the PA to the antenna and to the receiver.
4. Route the front buck, the receiver baseband and the codec lines.
5. Route power distribution, then everything else.
6. Add ground stitching vias, refill the zones, run the DRC, and clean up the silkscreen.
7. Check the 3D view: jack fronts, the USB connector of the Pico, nothing under the display higher than 7 mm, and
   the heights for the flat front plate: the glass of the display lies 22.65 mm above the board, nothing else may
   reach that high (the T68 toroids stand ≈ 18.8 mm high, the terminals 8.5 mm); only the encoder shaft does, which
   ends 26.6 mm above the board and gets an extension, and the heat sink (26 mm), whose fins go up through the
   cutout of the plate.

## Router

[`tools/schgen/route.py`](../tools/schgen/route.py) is a grid router that helps with the routing in KiCad; the board
file stays the source, and every result goes through the DRC and `layoutcheck.py --strict` before it is kept. It
routes net by net, island by island (A* on a 0.05 mm raster over F.Cu, In2 and B.Cu), in the widths, vias and
clearances of the net classes and the custom rules, keeps vias off the Pico body and the copper of U101, and keeps
other nets away from the RF and clock copper and from the tracks `layoutcheck.py` checks for a ground reference.
[`tools/schgen/routeio.py`](../tools/schgen/routeio.py) is its KiCad side. With KiCad closed:

```sh
# in the container (or with KiCad's Python on Windows), in hardware/tools/schgen
python3 routeio.py export ../../osw-25w/osw.kicad_pcb geom.json
# on the host, with the .venv of the simulations (numpy, Pillow)
python3 route.py refnets layoutcheck.txt geom.json refnets.json    # from the output of layoutcheck.py --strict
python3 route.py route geom.json spec.json routes.json --refnets refnets.json
# in the container again: add the tracks and vias (locked), refill the zones
python3 routeio.py apply ../../osw-25w/osw.kicad_pcb routes.json ../../osw-25w/osw.kicad_pcb
python3 routeio.py gndvias ../../osw-25w/osw.kicad_pcb ../../osw-25w/osw.kicad_pcb gndvias.json
```

The spec names the nets in order, the cost of each layer, the cost of a via, pairs of pads to join first (so that
a supply runs through the pad of its capacitor) and pads to leave alone; `route.py` explains the format. Work on a
board that lies next to `osw.kicad_pro`: the net classes come from it. `routeio.py` saves the board without
touching the project file (pcbnew would otherwise write default rules into it). A high via cost (10 to 25, a via
then costs as much as that many millimetres of track) gives ways with few vias. A net routed again goes around the
present ways of all other nets: route several nets one after the other, each on the board with the new ways of the
ones before, or two of them may claim the same free space.

[`tools/schgen/stitch.py`](../tools/schgen/stitch.py) places the ground stitching vias, with the same clearances:

```sh
python3 routeio.py fills ../../osw-25w/osw.kicad_pcb fills.json    # KiCad's Python: the ground fill, islands kept
python3 stitch.py geom.json refnets.json fills.json stitch.json --png stitch.png    # on the host
python3 routeio.py apply ../../osw-25w/osw.kicad_pcb stitch.json ../../osw-25w/osw.kicad_pcb
```

It puts a ground via beside every via of a reference net, for the return current between the planes (pass 0, within
1.5 mm, 2 mm at the 0.8 mm vias of RF_PWR; `--passes 0` alone during the routing), walks the board edge (a ground
via about every 6 mm), the clock and RF tracks (a ground via within 4 mm of every point) and the ground fill of
F.Cu, In2.Cu and B.Cu (every point within 10 mm of a ground via, measured inside the fill, the pieces KiCad would
remove as islands included), and keeps its vias out of the courtyards (but those of pass 0), from under the Pico
and out of the U101 copper. Run it again after a change of the routing: where nothing is missing it places no via.

`route.py` knows v0.3 since 22 December 2026: the regions that other nets avoid (the four stages with their drains
and the envelope half bridge), the drain nets as sensitive nets, the fine-pitch parts and the classes Gate and Switch.
`board.py` draws the rule area `U101 thermal copper`.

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
| PA_HV | 0.6 / 0.6 mm | the drain of each stage and the series node of its network (PA80_D…PA10_D, PA80_S…PA10_S) | 48–64 V peak into 50 Ω, up to 89 V into SWR 3 at 25 W; IPC-2221 B2 asks for 0.6 mm from 31 to 150 V. Narrow tracks keep the drain capacitance small (spot 2) |
| RF_PWR | 0.8 / 0.6 mm | PA output, outputs of the band networks, low-pass bank, antenna | 50 V peak and 0.71 A at 25 W into 50 Ω, up to 75 V or 1.2 A into SWR 3 |
| HighCurrent | 2.0 / 0.25 mm | input (VIN_RAW, VIN_F, +VIN), envelope supply (ENV1, VENV_F, VENV) | up to ≈ 3 A (7 A for milliseconds into SWR 3); outer layers only (since 22 December 2026; 1.2 mm before) |
| Switch | 1.2 / 0.25 mm | the switch nodes of both bucks, SW_ENV and SW_5VF | the same current, but their copper radiates: short and small |
| RF_SIG | 0.36 / 0.3 mm | receiver input, band-pass bank, measurement tap, coupler | 50 Ω |
| Clock | 0.25 / 0.25 mm | Si5351 outputs, LO lines, the clock lines CKb and INb to the drivers, the gates of the half bridge, codec clocks, PWM, display clock, the clock of the front buck | fast edges |
| Gate | 0.3 / 0.2 mm | the gate loops of the stages: Gb, OHb, OLb and SKb | short and wide between the 0.4 mm balls of the LMG1020 |
| Analog | 0.25 / 0.25 mm | QSD, I/Q, audio (also the loudspeaker input and the internal microphone), sense lines | sensitive to coupling |
| Power | 0.5 / 0.2 mm | +5V, +5VP, +5VA, +3.3VA, +3V3, VSYS, +5VF, +3V3F, loudspeaker outputs, backlight, +5 V of the accessory port | +5VP carries ≈ 120 mA for the drivers on 11+10 m |
| Default | 0.2 / 0.2 mm | everything else | |

Vias: 0.6/0.3 mm by default, 0.8/0.4 mm for currents. Board Setup → Net Classes shows the patterns, and the Nets
tab of the Appearance panel colours the classes.

Custom rules in [`osw.kicad_dru`](osw.kicad_dru) (Board Setup → Custom Rules):

1. **In1 is the ground plane:** no tracks on In1.Cu.
2. **Heat sink spacers:** the pad ring of each WA-SMST spacer MP801–MP805 reaches the edge of its 4.4 mm hole, which
   the spacer's collar fills.
3. **Fine pitch:** 0.15 mm between the pins of the Si5351 (U301, MSOP-10), of the ADS1115 (U204, TSSOP-10), of the
   TCA4307 (U901, VSSOP-8), of each EPC2052 (0.22 mm between its bumps, where the drain's 0.6 mm cannot apply) and of
   each LMG1020 (0.17 mm between its balls). The ground fill keeps its 0.3 mm.

v0.2 had two more: 0.2 mm between the pins of its TO-92 transistors, and 0.75 mm from the Si5351 clocks to RF_SIG and
Analog copper. On v0.3 keep that distance by hand (Tier 2, item 8).

## The critical spots

Spots 1 to 4 decide whether the transmitter works cleanly and the front stays quiet. Spots 5 to 9 decide how well
the receiver and the self-calibration work. The rules hold for v0.3. The paragraphs that give measured lengths,
areas, via distances or coupling of routed copper (in spots 5 to 9, and the steps 19 and 20 in spot 8) describe v0.2
as routed on 15 December 2026; the routing of v0.3 (23 December 2026, below) reaches the same.

### 1. Front buck: a switcher between the bands

U107 makes +5VF for the loudspeaker and the display from +VIN. The Pico clocks it at 2.1429 MHz, so that its
harmonics fall between the bands ([README](README.md#front-and-accessory-port)); on 10 m they lie 143 kHz below the
band and 300 kHz above it. The clock places the frequencies, the layout has to keep the levels down: a switcher next
to a receiver that hears microvolts.

- **One tight block on F.Cu:** C124/C125 at VIN and PGND, U107, C126 at CBOOT and SW, C127 at VCC, L102, C128/C129
  at the output. The hot loop C124 → VIN → SW → PGND → C124 is the one that radiates; it fits in a few millimetres.
- **Exposed pad:** the footprint has TI's land pattern (copper 3.4 × 5 mm, mask opening 2.46 × 2.31 mm). Put at
  least 4 × 3 thermal vias into it, 0.3 mm drill, tented, down into the ground plane.
- **SW_5VF** stays small and on F.Cu; under it and under L102 the inner layers carry only ground.
- **FB103** sits between +VIN and C124/C125, so the input ripple stays at the buck.
- **Far from the receiver:** U107 sits under the display, 114 mm from the mixer U402 at the rear edge, with the codec
  and the synthesizer between (`layoutcheck.py` asks for at least 80 mm), and close to the display and the
  loudspeaker amplifier it feeds.
- **SYNC_5VF** from R220 is a 2.14 MHz square wave in the Clock class: point to point, away from the RF. R220 sits at
  GP4 in front of the Pico, U107 under the display: ≈ 39 mm straight (v0.2: 20 mm).

### 2. Class E stages and the band networks

Each band has its own stage under the heat sink: an EPC2052 (Q811–Q841) with its LMG1020 (U811–U841) 2.3 mm beside
it, the choke L8x1 and the network in a lane of 30.5 mm behind it, the relay K11x1 on the 50 Ω side of the network.
The drain swings to 48–64 V into 50 Ω (up to 89 V into SWR 3), and its current averages about 3 A at 25 W. Only one
stage runs at a time: U802 passes the clock only to the band whose relay is on.

- **The gate loop:** LMG1020 → R8x1/R8x2 → gate bump → Kelvin source bump 2 → SKb → the driver's GND ball, with
  C8x1 and C8x2 between +5VP and SKb right at the driver (Tier 1, item 1). The datasheet asks for the driver as close
  to the die as possible and for the gate resistors right at its outputs; at 29.7 MHz each edge takes about 1 ns.
- **The drain node:** small, as in Tier 1, item 2: the drain bumps, the shunt and series capacitors, L8x1 and
  TP8x1. The choke's far
  end is cold for RF; C8x3 sits there as its bypass to ground and is part of the envelope filter.
- **The switching loop:** drain → shunt capacitors → ground → source bumps → drain, as small as possible, the ground
  vias of the shunt capacitors and of the source area right beside the die (Tier 1, item 3).
- **Heat:** the heat sink lies on the backs of the four dies over a gap pad (Würth WE-TGF, 0.5 mm); part of the heat
  also leaves through the bumps into the copper. Large ground copper around the source bumps helps, the drain copper
  must stay small. U803 sits 2 mm in front of the heat sink, in the middle of the row
  ([heat path](../../sim/pa/README.md#heat-path-at-25-w)).
- **Under the heat sink** only parts below 0.9 mm: the dies, the drivers, 0402 and 0603 parts (the layout check
  measures them).
- **The band networks:** in each lane the shunt and series capacitors towards the die, then the T106 L11x1 lying flat,
  the output capacitors C11x3/C11x8 and the relay K11x1. L11x1 sets the output power of its band and is tuned by
  spreading its turns: keep every toroid reachable. Only one band is switched in, so the coupling between neighbouring
  lanes does no harm.
- **PA_OUT** from the four relays to K901 runs as one bus with RF_PWR width, away from the drain nodes, on an outer
  layer (Tier 2, item 9).

### 3. Envelope buck

The half bridge switches the input voltage at 384 kHz with edges of a few nanoseconds. Its 37th harmonic,
14.208 MHz, falls inside the 20 m band, its 73rd to 77th inside 10 m and its 71st, 27.264 MHz, inside 11 m. 80 and
40 m are free of them.

- **The hot loop:** C703, C708–C710 and C713 → Q701 → Q702 → ground → back to the capacitors. All on F.Cu, as
  small as possible, with ground vias at the sources of Q702 and at the ground ends of the capacitors.
- **A small switch node:** SW_ENV only connects Q701, Q702, L701, TP701 and the snubber R709/C712 (not fitted). It
  is the strongest broadband source on the board: keep it away from the receiver, the clocks and the RF chain.
- U701 next to the two FETs, GATE_H (R707) and GATE_L (R708) short, C711 between HB and HS. C701 and C702 at the
  supply pin of U701, the pull-downs R701 and R702 at its inputs.
- **The filter in a line:** L701 → C704 → L702 → C705 → R703, with the input and output sides apart. C704 and C705
  get their own ground vias. X7R would add distortion: film capacitors on v0.3, C0G on v0.2 (C704 in 2220).
- **The clamp diode D701** next to C705, from VENV_F to +VIN by the shortest way to C703. If the load drops away
  while transmitting, it carries the current of L702 (≈ 3 A) for a few microseconds; give it HighCurrent width.
- VENV runs to the four chokes L811–L841 on an outer layer, at least 2 mm wide (Tier 1, item 5).

### 4. Current shunt

R703 (20 mΩ in 2512) measures the PA current through U702 (0.4 V/A, full scale 8.25 A).

- **Kelvin connection:** two thin sense tracks from the inner edges of the R703 pads to the inputs of U702, routed
  side by side. They must not share copper with the current path.
- U702 sits within a few millimetres of R703, with C706 at its supply pin.
- The divider R704, R705 taps VENV after the shunt.
- As routed on v0.3: IN+ on F.Cu around the outer end of R703 pin 1 (6.8 mm), IN− on B.Cu under R703 (12.5 mm),
  both 0.25 mm; `layoutcheck.py` checks that each starts in the inner half of its land and touches no copper of the
  current path.

### 5. Receiver

- **RX_RF** from the relay K901 to the band-pass bank, ≈ 64 mm straight: a 0.36 mm track over In1, not
  parallel to clocks, the PA output or the low-pass bank.
- **Band-pass bank:** four filters in their own group, each relay K13x1 switching the input and the output of its
  filter. Each filter (L13x1, C13x1, L13x2, C13x2) compact, its input and output apart at the relay. The 10 m filter
  also serves 11 m. BPF_OUT runs to C403 and the clamp D401, which gets a short way to ground.
- **QSD:** the sampling capacitors C406–C409 directly at the switch pins of U402, arranged symmetrically.
  C410 and C411 at the common VBIAS point.
- **LO:** the divider U401 next to U402, LO_RX0 and LO_RX1 short (a few millimetres of length difference do not
  matter). CLK_RX from R301 to U401.
- **I/Q amplifier U403:** the inputs I_N and Q_N are high-impedance (47 kΩ feedback). Keep these nodes short and
  away from clocks and digital lines. Lay out the I and Q paths alike.
- **RX_I and RX_Q** run to the codec as a pair, away from the codec clocks.
- **I²S:** the ADC of the PCM3060 is the master and drives BCK, LRCK and DOUT: short tracks to the Pico with nothing
  else on them (TI: heavy loads on them degrade the codec in master mode). SCKI from GPIO21 short as well.

The receive input leaves K901 pin 21 on B.Cu for 15.69 mm over In2 ground. A single signal via returns it to
F.Cu, with a ground via 1.10 mm away. The paths from K901 to the common contacts of the 10, 20, 40 and 80 m
relays are 49.00, 58.80, 68.60 and 79.05 mm respectively. The southern approach keeps RX_RF away from the
LPF_IN feeder. Both common buses, all four LC networks and the output through D401 and C403 to U402 stay on
F.Cu. All 15 signal nets use 0.36 mm copper over the adjacent ground plane. The closest same-layer clearance
to the Si5351 chain is 1.44 mm. Each shunt and each D401 ground pin has its own ground via. C403 pin 2 to
U402 pin 7 is 8.38 mm. Use `layoutcheck.py --require-way "Receiver band-pass"` for the geometry and returns.

The two U401 outputs reach U402 on 17.33 mm (LO_RX0) and 14.29 mm (LO_RX1) of 0.25 mm track.
The four switch pins each reach their sampling capacitor in 3.18 mm on F.Cu. Each LO signal via has
a ground return within 1.41 mm, and the sampling-signal vias have returns within 1.08 mm. C410 and C411
decouple the shared VBIAS rail next to the sampling capacitors. The two U403 inverting nodes have mirrored
top copper, 6.83 mm per net including all branches. Both noninverting nodes use 7.53 mm. C415 and C416 feed
U501 pins 25 and 26 with two 30.193 mm tracks on F.Cu. They stay at least 4.25 mm from the codec clock pads.
C504 and C505 sit beside the analog supply pin on the same side of the codec. The closest routed codec clock
copper on F.Cu is 1.79 mm from the I/Q pair. Use `layoutcheck.py --require-way "Receiver LO and IQ"` to check the widths,
connectivity and ground reference after later edits.

### 6. Si5351 and clocks

The Pico's four I²S nets run south of the antenna keepout on B.Cu, and SCKI goes north. Each net uses one
signal via at U501. Total copper including the links between ADC and DAC clock pins measures 54.44 mm for
BCK, 50.77 mm for LRCK, 33.68 mm for DIN, 34.64 mm for DOUT and 53.23 mm for SCKI. The 0.2 mm Si5351
control pair measures 63.02 mm for SDA and 63.51 mm for SCL. It changes to B.Cu between the Pico and the
synthesizer to cross the receiver area over In2 ground. R201 and R202 are beside U301.

CLK_RX and CLK_MON run entirely on F.Cu. CLK_TX has two sections on B.Cu, one across the PA supply and one
joining the inputs on the far side of U802. Their combined length is 12.94 mm. Each of the five clock vias has
a ground via 0.92–0.96 mm away. TP301 and TP303 lie directly in their tracks. `layoutcheck.py --require-way
"Si5351 clocks"` checks the three length budgets and the width, connectivity and reference copper of the
eight nets from the TCXO to the clock loads.

- C301 and C302 directly at the supply pins of U301, each with its own ground via.
- The TCXO X301 (3.2 × 2.5 mm) next to U301, C303 at its VDD pad and R307 at its output. TCXO_OUT → R307 → C304 →
  XA short.
- The series resistors directly at the clock outputs: R301 at CLK0 towards the divider U401 (CLK_RX ≈ 19 mm), R303
  and R304 at CLK2. board.py places them, U301 and the TCXO one by one.
- **Si5351 bus:** SI_SDA and SI_SCL (GP18/GP19, timed by the PIO at up to ≈ 1 MHz) run ≈ 55 mm from the Pico to
  U301. Route them side by side and as directly as possible over In1, away from the receiver and the clock outputs.
  Since 6 December 2026 the pull-ups R201/R202 pull up to +3.3VA, the supply of the Si5351; since 10 December they
  sit near U301, where +3.3VA is at hand. On a bus this short their place does not matter at ≈ 1 MHz. The
  Si5351 quick test ran up to 3.75 MHz with the same 2.2 kΩ on the bench (December 2026), so they stay.
- **Clock tracks on F.Cu over In1**, with ground fill or at least three track widths of space to other tracks.
  Never parallel to RX_RF, the I/Q lines or audio lines.
- **Long runs:** CLK_TX runs ≈ 102 mm straight around the envelope converter to U802 (129.5 mm as routed on v0.3,
  with CLK2_RAW; v0.2: 51 mm), CLK_MON ≈ 62 mm
  to GP20 of the Pico. At these edge rates
  the clock lines are transmission lines. Route them point to point without stubs, and put the test points TP301
  and TP303 next to their series resistors. Where a clock changes layer, put a ground via right next to the signal
  via, so the return current can change planes as well.

### 7. Low-pass bank

Four 7th-order filters, two side by side in a row on v0.3: 10 m and 20 m at the rear edge, 40 m and 80 m in front of
them, next to the networks (v0.2: one row per band). They
attenuate the 2nd harmonic by 40–53 dB and the 3rd by 70–86 dB ([sim/filters](../../sim/filters/README.md)), but only if
nothing couples from a filter's input to its output, or from one row into the next.

- Each relay K12x1 sits at the left end of its filter and switches the input and the output of it. The ladder
  C12x1, L12x1, C12x2, L12x2, C12x3, L12x3, C12x4 runs to the right, and its return to the relay runs on B.Cu, under
  the solid ground of In1: the end of a filter never sees its beginning on the same layer.
- LPF_IN and LPF_OUT run as two buses along the column of relays, to K901 and to the coupler T901. Where one has to
  cross the other or a return, it changes to B.Cu, at a right angle.
- **Coupling past the filter:** a relay's two contacts carry the filter's input and output, and all four relays sit
  on LPF_IN and LPF_OUT. The budget is ≈ 1 pF in all from LPF_IN to LPF_OUT: up to that the 2nd harmonic stays
  within ≈ 3 dB of the filter alone, at 2 pF it reaches −62 dBc on 10 m
  ([sim/filters](../../sim/filters/README.md#coupling-around-the-low-pass)). The relays take ≈ 0.35 pF of it (Omron's
  isolation curve, ≈ 0.09 pF per relay from contact to contact, worst case), the copper the rest. Keep the two sides
  of each relay apart, with ground copper between them.
- **Coupling between the toroids:** the two outer toroids of a row must not see each other, |k| < 0.015 for
  −60 dBc on every band. Standing in one plane with the middle one crosswise between them, they stay far below.
- Each shunt capacitor with its own vias to ground, directly at its pad. No shared ground track.
- A row of ground vias between the filters, and between the front row and the networks.
- 0.8 mm tracks, 0.6 mm clearance (RF_PWR).

On the routed v0.3 (22 December 2026) LPF_IN leaves K901 pin 11 on B.Cu and runs along the front of the bank at
y 39.7, with an F.Cu riser at each pair of relays (x 181.35 and 227.85) up to pin 11 of both. LPF_OUT runs as a B.Cu
trunk from T901 pin 1 between the two rows (y 22.81) to the right pair; at each pair it goes on F.Cu to the front
relay and on B.Cu to the rear one. Each filter output returns on B.Cu over the In2 ground; where a return meets an
LPF_IN riser, both inner ground planes lie between them. Each shunt capacitor has two dedicated ground vias (those
of C1214 and C1234 0.6 mm to the left, clear of the right LPF_OUT riser), and every via of LPF_IN, LPF_OUT and the
four returns has a ground via within 1.4–2.2 mm. The coil lines of the four relays and their +5V stay out of the
filter rows: on In2 in the strip between the rows and along the front of the bank, on F.Cu to the coil pins.

The direct electric coupling estimate uses the actual outer-layer copper of the buses and, in each relay
state, the selected filter's input and output lands and tracks. On v0.3 it gives 0.031–0.075 pF of copper
coupling, or 0.38–0.43 pF with the four relays (40 m the most: the end of its B.Cu return lies near the B.Cu run
of LPF_IN; v0.2: 0.033–0.047 pF). The model uses homogeneous FR4 and an ideal inner ground plane on each
face. Via barrels, plane openings, the unselected branches and magnetic coupling are outside this estimate.
Measure stop-band transmission on the assembled board. Reproduce the estimate with KiCad Python and NumPy
using `lpfcoupling.py --pitch 0.125` in `hardware/tools/schgen`. The section check uses a 0.2 mm grid.

### 8. Power input and 5 V regulator

- U101 (L78M05 in TO-252) dissipates ≈ 1.3 W at 13.8 V while receiving, a little more while transmitting (the relays
  of the band); on v0.3 the gate drivers have their own regulator U805. Its tab is ground: give it **≥ 6 cm² of
  ground copper** (decided by the owner on 6 December 2026), on F.Cu
  around the tab and on B.Cu right below U101: an unbroken ground area that no track crosses, joined to the tab by a
  field of vias in and around its pad, which also reach In1 and In2. Since v0.2 the front no longer loads U101: the
  loudspeaker and the display run from U107 (spot 1). `board.py` draws the rule area `U101 thermal copper` (B.Cu, no
  tracks) below U101 as on v0.2 (22 December 2026): `layoutcheck.py --strict` and `route.py` read it.
- **U805** (L78M05, +5VP for the four LMG1020 and U802) dissipates ≈ 1.1 W at 13.8 V while transmitting on
  11+10 m: ground copper at its tab as well, with vias, and C803/C805 at its output. As routed: six vias in its tab
  and six around it, no track on B.Cu below it; C804 and C805 right at its pins, C803 (10 µF) where +5VP changes to
  B.Cu for the drivers.
- Input path J101/J102 → F101 → Q101 → +VIN with HighCurrent width, on the outer layers (≈ 3 A at 25 W). D102 and
  C101 close to the input.
- **As routed on v0.2, step 19:** seven 0.6/0.3 mm GND vias lie inside the U101 tab pad and sixteen surround it.
  All reach ground on all four layers. The `U101 thermal copper` rule area keeps tracks out of B.Cu while
  allowing the ground pour. With the local supplies routed, the connected pour measures 5.334 cm² within that area and 1.254 cm² in the
  14.4 × 11.0 mm F.Cu window around the tab, after subtracting the drill holes. Run
  `layoutcheck.py --require-way "U101 thermal copper"` after routing the adjacent power paths.
  [U101 copper and via field on both outer layers](images/u101-thermal.svg)
- **Local supply on v0.2, step 20:** the 1.2 mm +VIN branch runs from C101 through C102 and C105 to U101 pin 1.
  Pin 3 feeds C107, C106 and TP103 on F.Cu. From C106 a 0.5 mm branch crosses In2 to the anode of D103
  and supplies FB102 pin 1. No B.Cu track crosses the clearance of that In2 branch. VSYS runs from the
  cathode of D103 to Pico pin 39 on F.Cu. C102–C107 and R102 each have their own ground via.
- The linear fallback U105 (not fitted) shares +5VF with U107; its tab is ground as well. Fitted, it dissipates
  ≈ 9 V times the front current: give it at least 4 cm² of ground copper, with vias.

### 9. T/R relay and measurement tap

K901 joins the PA output, the low-pass input, the receiver path and the measurement tap. While transmitting, the
receiver hangs on the tap for the self-calibration: R908–R911 put it 91.7 dB below the antenna line, into the receiver's
50 Ω (R908 4.7 kΩ in 2512 and R911 = 1.2 Ω on v0.3; 85 dB with 2.7 Ω on v0.2). Coupling on the board must stay well
below that. A coupling into RX_RF scales with R911 like the tap; one into the receiver behind the band-pass does not,
and weighs 6.5 dB more against the tap than on v0.2 (about 12 dB more than with the 5.6 Ω before 6 December 2026).

- **K901 itself** is the first path: with ≈ 0.09 pF from the transmitting pole to the receiving pole (Omron's
  isolation curve, worst case) the PA output reaches the receiver 7.7–8.1 dB below the tap on 20 m and only
  1.8–2.7 dB below it on 11+10 m at 25 W ([sim/filters](../../sim/filters/README.md#board-v03-at-25-w)), as on v0.2
  ([K901 while transmitting](../../sim/filters/README.md#k901-while-transmitting)). That coupling is linear and
  stays the same during a transmission, so the self-calibration still sees the stage correctly: it only shifts the
  level and phase of the measurement, and the receiver's band-pass removes the harmonics it carries. The copper
  must not add a second path of that size.

- RX_PATH, RX_RF and TAP_ATT away from PA_OUT and LPF_IN, each as short as possible.
- R908 (the tap, 1206) at the antenna line between T901 and J901.
- The coupler: CPL_A and CPL_B symmetric to D902 and D903, the divider C905, C906 short. L901 (100 µH) returns the
  direct current of both detectors from CPL_V to ground; its reactance is ten times that of C906 or more, so its
  place is not critical.
- D901 directly at the relay coil.

On the routed v0.3 (22 December 2026) T901 pin 2 to J901 is 9.69 mm of straight 0.8 mm F.Cu, as on v0.2; from
J901 the line runs 6.7 mm to R907, and R908 taps it with a 3.0 mm branch. The 0.36 mm secondary traces to D902 and
D903 are mirror images, each 4.51 mm long, with matching 12.3 mm branches to R901 and R902, all on F.Cu. CPL_V
joins R901 and R902 on F.Cu, passes under T901 on 13.5 mm of B.Cu over In2 ground and comes up beside C905. R909
sits at the output of R908, and TAP1 runs from it on B.Cu over In2 ground (50.7 mm) to R910 below K901; R910 and
R911 meet at K901 pin 24 (TAP_ATT, 5.10 mm of F.Cu with both branches). RX_PATH bridges the relay contacts on
5.08 mm of F.Cu. Each of the four signal vias (two of CPL_V, two of TAP1) has a ground via within 1.1–2.0 mm. FWD
leaves its detector on B.Cu north of T901 and crosses TAP1 with a short F.Cu hop before it meets its v0.2 route to
the Pico; REF keeps its v0.2 route (section c, 14 December 2026).

Two changes after the check before ordering (21 December 2026, by hand in the routed board): K901 has the footprint
of the G6K-2P-Y (`osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm`, contacts at 3.2, 5.4 and 7.6 mm from the coil pins), and
the tracks at its six contacts follow them by 0.02–0.66 mm. L901 sits above C906, where the label "50Ω" was (now on
the line of "RF OUT"): CPL_V reaches it on 8.6 mm of 0.36 mm F.Cu from C906, and its ground pad runs to the stitching
via beside it.

With PA_OUT joined to LPF_IN and TAP_ATT joined to the routed RX_RF bus as in transmit, the outer-face model
estimates 0.029–0.030 pF direct copper coupling at 0.2 and 0.125 mm panel pitch on v0.3 (v0.2: 0.037–0.039 pF).
This is additional to the relay package estimate above. The calculation uses the [same assumptions as the low-pass model](#7-low-pass-bank).
Use `layoutcheck.py --require-way "RF coupler and tap"` to repeat the estimate. Tap attenuation, coupler
directivity and receiver matching still require measurement on the assembled board.

## Display, loudspeaker and accessory port

Added on 5 December 2026 (README, [front and accessory port](README.md#front-and-accessory-port)), placed for the
4″ display on 10 December 2026.

- **The display:** the 4″ module MSP4021 (ST7796S, resistive touch) lies over the front left of the board on 17 mm
  standoffs at H3, H5, H7 and H8 (since 11 December 2026; before, 11 mm). Its 14-pin header runs along its left
  short edge, 2.00 mm in, with pin 1 towards the rear edge; the elevated socket J1005 (Samtec ESW-114-23, 13.59 mm)
  sits there at x 3.0 mm. These places come from the module's drawing (26 April 2024): check them on the first
  module (header, holes, the parts on its back). In KiCad's 3D view the module stands on J1005 and the standoffs on
  its four holes (models of `tools/schgen/parts3d.py`, after the drawing); to see the parts below it, untick the
  module in the properties of J1005 (3D Models). Its glass lies 22.65 mm above the board, 3.9 mm above the T68
  toroids, so that the front plate can be flat ([from the front](images/osw-3d-front.png)). The parts on its back
  reach down to about 14 mm; every part under the outline on User.Comments still stays 7 mm high at most, as planned
  for the 11 mm standoffs, which `tools/schgen/layoutcheck.py` checks from the 3D models.
- **Display lines:** DISP_SCK, DISP_MOSI and DISP_DC run ≈ 63 mm (straight) from R209–R211 at the front row of the Pico
  to J1005. Route them together over the unbroken ground plane; the 33 Ω resistors stay at the Pico pins, where they
  terminate the source. DISP_SCK runs at several tens of MHz and is in the Clock class.
- **Touch:** the I²C-SPI bridge U1003 sits with C1024 and R1028–R1031 next to the end of J1005 (group Touch) and
  takes I2C_SCL and I2C_SDA from the bus. T_CLK (from R1028), T_DIN (from R1029), T_CS (from R1031) and T_DO run the few
  centimetres to pins 10–13 of J1005; R1027 pulls T_IRQ up at pin 14. C1024 right at VDD and VREFP of U1003.
  Default width. Added after the routing (23 December 2026): LCD_RST_IO from GPIO1 of U1003 (pin 16) runs on B.Cu,
  about 21 mm with two vias, to R1032 next to C1021, whose other end joins LCD_RST (the display's reset under the
  firmware's control).
- **Loudspeaker amplifier:** C1019 and C1020 at the VDD pin of U1002, C1018 at BYPASS. SPK_O1 and SPK_O2 side by
  side to J1006 (they carry opposite currents), 0.5 mm. J1006 sits right of the display, ≈ 55 mm from U1002: run the
  pair along the front, below the envelope buck, not through its hot loop. SPK_IN comes from the break contact of
  J1004 as an analog line, away from the envelope buck and the PA.
- **Internal microphone:** MK1001 sits at the front edge under the display (its capsule at x ≈ 28.5 mm, 5 mm from
  the edge), C1016 right at it, on the break contact of J1002. The front panel needs a sound hole in front of it,
  just above the board.
- **Accessory port (on the bottom behind the controls since 22 December 2026, not fitted in the first build):** the
  box header J903 (2 × 5, odd pins signals, even pins ground) on the bottom, its ribbon straight down to the tuner;
  on the top around it the TVS array D904, R915/R916 between D904 and the pull-ups R913/R914, U901 and F901. ACC_5V
  0.5 mm from F901 through C915 to D904 and pin 1. TR from U203 through R917, C916 at the header; it is slow and may
  take any route. (v0.2 had the port at the front right, all on the top.)
- **Front supply:** the buck U107 as in spot 1, U105 and C118 (not fitted) next to it; U106 with C121–C123 and
  C119/C120 on +5VF close by.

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
- **Test points** must stay reachable with a probe. TP811–TP841 carry the drain voltage: up to 89 V of RF.
- **Toroids** stand on the board, both winding ends on the pads under the core. A dab of neutral-cure silicone holds
  each core; silicone that cures with acetic acid attacks the copper.
- **Relay coils:** BAND80_N…BAND10_N and PAN80_N…PAN10_N from U205 are slow DC lines. Route them on In2 or B.Cu,
  away from the RF. U205 has its flyback diodes inside, to +5V at its COM pin; its pull-downs R212–R219 lie beside
  its inputs. The relays switch only while the PA is off, so no contact ever switches RF power.

## Check before ordering

- **J102:** the wire entry of the screw terminal must face the rear edge. Its footprint marks the entry on F.Fab.
- **Accessory port:** the box header J903 sits on the bottom (not fitted in the first build), its key towards the
  front edge, pin 1 at its right end seen from above. With the plug on it the ribbon reaches ≈ 15 mm below the
  board: the columns under the board need about 20 mm. The entry of the loudspeaker terminal J1006 faces the front
  edge.
- **Footprints drawn from datasheets** (`osw:L_Toroid_T68_Vertical`, `osw:L_Toroid_T106_Horizontal`,
  `osw:T_Toroid_FT37_Coupler_Vertical`, `osw:EPC2052`, the heat sink with its spacers, the Würth BNC jack, encoder
  and screw terminals and the Samtec socket J1005): print them at 1:1 and put the wound parts, the heat sink and the
  connectors on them, the box header J903 (KiCad's `IDC-Header_2x05_P2.54mm_Vertical`) and K901
  (`osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm`, since 21 December 2026) as well.
- **Jacks and USB:** fronts flush with the edges, as in the 3D view.
- **Display:** measure the first MSP4021 against its drawing: the place of its header (2.00 mm from the short edge,
  pin 1 towards the rear on this board), its four holes, the height of the parts on its back and how far the pins
  of its header reach below the plastic (5.84 mm in the drawing: 4.9 mm in the socket on the 17 mm standoffs,
  Samtec wants 3.68 to 6.35 mm). The outline on User.Comments and J1005 follow the drawing.
- **BNC J901:** its block ends 0.75 mm inside the rear edge, and the tube with the bayonet reaches 17.4 mm beyond
  it. The pads of its posts keep 0.75 mm from the edge.
- **Silkscreen:** without warnings since 15 December 2026, the owner's labels included; after a change keep it so
  (strokes of at least 0.15 mm, reference designators readable next to their parts). The label "50Ω" moved behind
  "RF OUT" on 21 December 2026, to make room for L901.
- **DRC** without errors, parity clean, zones filled.
- **No via hole in an SMD pad** (solder would run into it), except the thermal vias in the pads of U101 and U107
  (on v0.2 also one in D101's large pad, 15 December 2026). After a change of the routing, check it again.
- **Gerbers:** write them with `fab.py` after the last change and look at them in KiCad's Gerber viewer or the board
  house's preview; order the stack-up JLC04161H-7628 ([README](README.md#fabrication-files)).
- **Values:** the points critical for operation were reviewed on 5 December 2026; an expert still checks the
  schematic ([README](README.md), Open points).

## Floor plan

The floor plan of v0.2 for the 4″ display, approved by the owner on 10 December 2026; v0.3 keeps its left half
([floor plan of v0.3](#floor-plan-of-v03-proposal-21-december-2026)). The display covers the front left of
the board; under it sit its socket, the front supply that feeds it, the audio parts and the envelope buck, all at
most 7 mm high. The front buck keeps 95 mm from the receiver mixer.

| Area | Content | Reason |
|---|---|---|
| Rear left | Power | next to the DC input |
| Rear middle | The receiver (until 14 December 2026 the accessory port at the edge left of it) | the receiver as far from the front buck as the board allows |
| Rear, right of the receiver | Band-pass bank, the relay driver U205 below it | between K901 and the receiver. U205 drives the relays of all three banks |
| Rear, right of the band-pass | RF out: K901, coupler, BNC | the antenna at the rear edge. K901 between the PA, the low-pass bank and the receiver |
| Right, top | Low-pass bank, 10 m at the top, 80 m at the bottom | relays in a column next to RF out, so that LPF_IN and LPF_OUT stay short |
| Left, middle | MCU: the Pico 2 behind the display, its USB at the left edge | short ways to the display, the codec, the synthesizer and the envelope buck; the antenna end of a Pico 2 W free |
| Middle | Codec, synthesizer, port expander in a row in front of the receiver | short I/Q lines into the codec, CLK_RX ≈ 19 mm to the divider U401, I²S 29–39 mm to the Pico |
| Middle right | PA, the PA networks right of it, the 2 × 2 relay block at the transistors | a small drain node. The networks next to the low-pass bank, separated by a row of ground vias |
| Front left, under the display | The display socket J1005 at the left edge with the touch bridge at its end; front supply, loudspeaker amplifier, envelope buck; the internal microphone and the microphone, phones and key jacks at the front edge | short display lines (≈ 30 mm); the front buck far from the receiver and close to what it feeds |
| Front, right of the display | The loudspeaker terminal J1006, then the controls: encoder and two buttons | beside the display, H6 in front of the encoder |
| Front right | Accessory port: box header J903 for a ribbon cable to an external PA, U901 and its protection (14 December 2026) | one cable for +5 V, I²C and TR inside the case; the RF on its own BNC cable |

With the toroids standing, the low-pass bank (about 53 mm high) and the four PA networks (about 32 mm) fit above
each other in 120 mm: the bank adds 45 mm to the width of the single-band board (180 × 120 mm).

[`tools/schgen/board.py`](../tools/schgen/board.py) wrote this preparation, and
[`tools/schgen/floorplan.py`](../tools/schgen/floorplan.py) draws the floor plan figure from the board file.
[`tools/schgen/layoutcheck.py`](../tools/schgen/layoutcheck.py) checks what the DRC cannot: the critical ways against
their targets, the distance from the front buck to the receiver mixer and the heights under the display, the heat sink
and the front plate.

## Floor plan of v0.3 (proposal, 21 December 2026)

![Proposed floor plan of v0.3 at 25 W: the transmitter grows to the right and to the front](images/osw-v03-floorplan.png)

Approved by the owner on 21 December 2026 (points 30–34) and placed on 22 December
([below](#placement-of-v03-22-december-2026)). It was a proposal for the owner before any part moved in `board.py`.
The 25 W transmitter of v0.3 with its converter needs about 19,000 mm², that of v0.2 about 9,000: four stages under
one heat sink, a series inductor the size of a T106 in each network, T68 cores for the RF chokes and the low-pass
inductors, and the converter's Würth WE-HCI inductors, which are too tall for the room under the display. The
proposal keeps the receiver, the clocks, the MCU and the display where the owner approved them on 10 December and
lets the board grow to 275 × 150 mm (1.5 times the area).
[`tools/schgen/floorplan25.py`](../tools/schgen/floorplan25.py) draws the figure; the blocks are estimates from the
parts below, to be checked with the footprints.

| Block | On v0.3 | Size | Reason |
|---|---|---|---|
| PA | four EPC2052 with their LMG1020 under one Fischer SK 04 (97 × 37.5 mm) at the front right corner; the dies 2 mm inside its rear edge, which faces the networks, 24.25 mm apart; 40, 80, 11+10 and 20 m from left to right. The drive buffer (U802 on v0.2) and the delay of PA_EN_N next to the drivers; CLK_TX comes from the synthesizer on one line in an inner layer, about 150 mm | 97 × 37.5 mm | the hot stages of 80 m and 11 m in the middle ([heat path](../../sim/pa/README.md#heat-path-at-25-w)); the fins go up through a cutout in the lid; under the sink, which rests on spacers of 1 mm, only parts lower than 1.06 mm |
| PA networks | four lanes of 30 mm behind the heat sink: at the drain the shunt C and the RF choke (T68, standing, 18.8 mm high), then the series C, the series inductor (T106 lying flat, 14 mm high), the output C and the band's relay K11x1 at the rear end; the four relays join on PA_OUT, which runs to K901 | 120 × 56 mm | a T106 is 30 mm wide with its winding; standing it would be 30 mm high, under a plate at 20.65 mm. The relays sit on the 50 Ω side, not at the drain ([model](../../sim/pa/README.md#model-of-the-25-w-stage)) |
| Low-pass | as on v0.2: four rows, 10 m along the rear edge and 80 m in front next to the networks, the relay K12x1 at the left end of each row next to RF out; three T68 standing per row and C0G 200 V capacitors | 100 × 56 mm | the T68 and the 200 V from [parts](../../sim/pa/README.md#parts-at-25-w). The bank stays shared because the receiver takes the antenna through the low-pass of its band (K901, contacts 11 and 12) |
| RF out | as on v0.2: BNC at the rear edge, K901, coupler, measurement tap | 25 × 56 mm | R901/R902 in 2512, C906 200 pF ([coupler](../../sim/pa/README.md#coupler-at-25-w)); R908–R911 of the [measurement tap](../../sim/filters/README.md#board-v03-at-25-w) |
| Envelope | between the relay driver and the controls, next to the networks; V_ENV along the front of the lanes to the four RF chokes | 33 × 56 mm | the WE-HCI of 22 µH is about 12 mm high, that of 15 µH about 9 mm; under the display at most 7 mm ([converter](../../sim/pa/README.md#envelope-converter-and-supply-at-25-w)) |
| Power | as on v0.2, DC input at the rear edge; a P-MOSFET instead of D101, F101 for 5 A | 46 × 31 mm | [converter and supply](../../sim/pa/README.md#envelope-converter-and-supply-at-25-w) |
| Free | between the MCU row and the display, under nothing and of any height | 122 × 30 mm | a reserve for what the schematic of v0.3 adds; test points |
| Under the display | front supply, audio, display socket and the jacks move to the front with it; where the converter of v0.2 sat, 37 × 32 mm stay free | 108 × 62 mm | as approved on 10 December |
| Front | controls (encoder, two buttons) right of the speaker terminal, 48 mm as on v0.2; the accessory header J903 behind them, its ribbon to the rear inside the case as on v0.2 | | the front right corner of v0.2 now holds the heat sink |

The relays in the transmit path (K11x1, K901, K12x1) carry 0.71 A at a 25 W carrier into 50 Ω, more for the
milliseconds into a mismatch before the firmware takes V_ENV back. Omron rates the G6K for 2 A of carry current, 1 A of
switching current and 100 mΩ of contact resistance (at most 0.05 W per contact here); the carry current falls with
the ambient temperature after a curve of the data sheet
([Omron G6K](https://omronfs.omron.com/en_US/ecb/products/pdf/en-g6k.pdf)). They never switch RF: the firmware sets
them only with V_ENV at 0 ([firmware limits](../../sim/pa/README.md#firmware-limits-at-25-w)).

Proposals to the owner:

1. The board grows to 275 × 150 mm.
2. The four stages sit under the heat sink at the front right corner, with their networks behind it in lanes of
   30 mm. The relays K1101–K1131 move from the drain to the output of each network, both contacts in parallel, and
   join on PA_OUT; K901 and the low-pass bank stay as on v0.2, and the receiver keeps the low-pass of its band.
3. The envelope converter moves out from under the display, next to the networks.
4. The accessory header J903 moves behind the controls; the controls, the speaker terminal and the jacks stay.
5. After the placement: new mounting holes (the tuner of the stack takes them as well), the bending of the board
   under the encoder and the buttons again (`sim/mech/plate.py`), and a cutout of about 99 × 40 mm in the lid over
   the fins.
6. An option to compute first: air-core series inductors of a few turns for 20 m and 11+10 m (188 and 95 nH) instead
   of the T106; they would lose less, and the lanes could become narrower.

The heights stay within the case of 11 December: the tallest parts of the transmitter, the standing T68, reach
18.8 mm, under a plate whose inner face lies at 20.65 mm; the heat sink stands 26 mm high and goes through the lid.

## Placement of v0.3 (22 December 2026)

`board.py` places every part of v0.3; the blocks that v0.3 leaves as they were (receiver, codec, synthesizer, MCU,
port expander, band-pass bank, the front under the display) keep their place from the routed v0.2, read from
`tools/schgen/placement-v02.json`. Coordinates in mm from the rear left corner of the board, x to the right, y
towards the front, as in KiCad.

| Block | Where | Note |
|---|---|---|
| Heat sink HS801 | x 175–272, y 108–145.5 | Fischer SK 04, 97 × 37.5 mm, 26 mm high, its base on five WA-SMST spacers of 1 mm: MP801–MP803 between the stages (x 195.7, 226.2, 262; y 112.5), MP804 and MP805 at the front corners (x 180 and 267, y 140.5), which also stand on the case. Only parts lower than 0.9 mm under it |
| Four stages | dies at y 110, 2 mm inside the rear edge of the heat sink: 40 m x 177.67, 80 m x 208.17, 11+10 m x 238.67, 20 m x 249.63 | the hot stages of 80 m and 11+10 m in the middle; each LMG1020 2.3 mm right of its die, its gate resistors and supply capacitors around its balls |
| Clock and drive | U802 (x 158, y 110.5), U804 below it (x 159.4, y 119), U805 in front of them (x 162.5, y 128), all left of the heat sink | CK40 on F.Cu, the other three CK lines on B.Cu under the heat sink at y 117.5–119; +5VP and DRV_DIS to the drivers on B.Cu at y 108.25 and 107.25 |
| Sensor U803 | x 223.5, y 147.5 | 2 mm in front of the heat sink, in the middle of the row ([heat path](../../sim/pa/README.md#heat-path-at-25-w)) |
| Networks | four lanes of 30.5 mm behind the heat sink, from the left 40, 80, 11+10 and 20 m: the RF choke and the drain row at y ≈ 102, the relay K11x1 at y 92.7, the T106 lying flat at y 73 | each lane above its own stage; the relays join on PA_OUT, which runs to K901 |
| Low-pass bank | rear right, two bands per row: 10 m and 20 m at y ≈ 13, 40 m and 80 m at y ≈ 33; the relays K12x1 at x 180 and 226.5 | the T68 crosswise, so that two filters fit side by side |
| RF out | K901 (x 166, y 43), T901 (x 162.5, y 19), BNC J901 at the rear edge | R901 and R902 in a row under T901, their CPL_V ends meeting in the middle |
| Envelope converter | x 96–152, y 53–108: U701 and the half bridge Q701/Q702 at the top left, L701, C704, L702 and C705 down to R703 and U702 at y 105 | between the relay driver and the controls, next to the networks; V_ENV runs from R703 to the four chokes |
| Power | rear left as on v0.2; F101, Q101, D104 and R103 right of U101 | VIN_RAW from J102 to F101 on B.Cu, around the U101 copper (routing step 8) |
| Accessory port | J903 on the bottom behind the controls, x 112–134, y 111–122; U901, F901 and D904 on the top around it | not fitted in the first build; its ribbon goes straight down to the tuner under the radio (22 December 2026) |
| Holes | H1–H3 in three corners, H4 on the right edge (x 271, y 50.5), H5–H8 as on v0.2; since 27 December 2026 H9 (x 178, y 4), H10 (x 119, y 4) and H11 (x 216, y 52.5) | the bending of the board: [sim/mech](../../sim/mech/README.md) |

**Lid and case at the heat sink (decided by the owner on 22 December 2026):** the display stays on its 17 mm
standoffs, its glass flush with the flat plate of the lid at 22.65 mm. The fins go up through a cutout of about
99 × 40 mm in the plate, 1 mm around the heat sink (x 174–273, y 106.75–146.75 on the board), and stand 3.4 mm above
it; no cover and no grille over the cutout. The front wall of the case gets vent slots right in front of the heat
sink (x 175–272), at the height of the fins, about 5–20 mm above the board. The fins run from the front to the rear:
room air flows in at the front, warms up in the fin channels and leaves upwards through the cutout, like a chimney.
The heat path assumes the fins in the room air ([sim/pa](../../sim/pa/README.md#heat-path-at-25-w)); without the slots
the channels would draw the warm air of the case, and a closed case makes the junction 11 K hotter.

**When routing:**

- **Gate loops:** each LMG1020 returns on its Kelvin source SKb, a net of its own that meets GND only inside the
  EPC2052 (bump 2, next to the gate); its capacitors return to SKb as well. OUTH and OUTL reach the gate through
  their resistors right at the balls, the OUTL track under the body of the OUTH resistor, the G track 0.8 mm along
  the bottom (Tier 1, item 1). Keep each loop small and over solid ground on In1.
- **Drain nodes:** from the die to the shunt capacitors and the choke; the choke's pin 2 joins the drain strip on
  B.Cu under the capacitor block, the series node runs on F.Cu between the test point and C11x8. The targets of the
  layout check are 50 mm on 80 and 40 m and 40 mm on 20 and 11+10 m (33.3, 33.3, 33.1 and 33.3 mm as routed).
- **PA_OUT** from the four relays to K901 on B.Cu along y 89.1 and x 168, In2 only to cross; **V_ENV** from R703
  on B.Cu along y 97.5 to the chokes, 2 mm wide (about 3 A; In2 has 15 µm of copper, Tier 1, item 5). C833, the
  bypass of the 20 m choke, sits in front of its relay, about 13 mm from the choke, and joins V_ENV through a via
  ([routing of v0.3](#routing-of-v03-from-22-december-2026), step 4).
- **Clocks:** CLK_TX from the Si5351 around the envelope converter to U802, 102 mm straight against a target of
  135 mm (129.5 mm as routed, step 11 below). The CK lines leave U802 under its body: CK40 runs on F.Cu to R825,
  CK80, CK10 and CK20 change to B.Cu beside U802 and run under the heat sink at y 117.5–119, below the spacers, over
  the ground of In2, and come back to F.Cu below each R8x5, with a ground via beside every clock via. With IN they measure 72, 26, 110 and 103 mm on 80,
  40, 20 and 11+10 m (targets 75, 35, 120 and 110 mm).
- **Envelope half bridge:** the loop runs from the capacitors C703, C708–C710 and C713 on the left to the tab of
  Q701 (+VIN) and the sources of Q702 (GND). U701 sits at the top left with HB, HO and HS towards the right: HO passes
  between the pads of C711 to R707 above Q701, and GATE_H runs diagonally down to the gate. LO (14.5 mm as routed)
  runs on B.Cu over solid ground to R708 at the gate of Q702. The IN− sense track from R703 to U702 runs on B.Cu,
  apart from the current path (Kelvin; step 7 of the routing below).
- **Coupler:** the CPL_V junction carries only the detector current, so its track to C905 and C906 is not critical;
  keep the two branches from T901 to R901, D902 and to R902, D903 mirrored. As routed (step 6 below), CPL_A and
  CPL_B leave T901 on F.Cu, CPL_V passes under it on B.Cu, and LPF_OUT reaches pin 1 on B.Cu.

**Layout check of v0.3** (`layoutcheck.py`): the four drain nodes; the clock lines to the drivers (CK and IN of each
band); CLK_TX 135 mm, longer than on v0.2 because the synthesizer stayed where it was and the stages moved to the
front right; the display lines 90 mm; the envelope PWM 90 mm; once routed, the gate loops (G, OH, OL and SK of each
band on F.Cu without vias, at least 0.2 mm), the copper of each drain node (F.Cu and B.Cu, at most 50 mm² together,
about 11 pF of the 20 pF of strays in the model of `sim/pa`)
with at least three ground vias at the source bumps within 2.5 mm, the hot loop of the envelope buck at C713 and C703
and the Kelvin sense of R703 (F.Cu or B.Cu); the front buck to the receiver
mixer 114 mm (at least 80 mm); under the display 76 parts, the tallest 5.4 mm (at most 7 mm); under the heat sink
26 parts, the tallest 0.62 mm (at most 0.9 mm). `--strict` once the board is routed.

## Routing of v0.3 (from 22 December 2026)

The critical parts are routed by explicit geometry, the rest with `route.py`; tracks are not locked, so that they can
be moved in KiCad. Coordinates as in the placement above (board corner at 0, 0).

1. **The four stages** (Tier 1, items 1–3): the gate loops, the drain nodes and the source copper of each stage, all
   alike relative to the die. The gate loops on F.Cu without vias: G 0.8 mm along the bottom, SKb 0.25–0.4 mm
   straight to the driver's GND ball, IN+ and IN− leave the loop through one via each (0.56/0.3 mm) on short In2
   tracks. Six ground vias (0.6/0.3 mm) beside the source bumps, joined on F.Cu, the nearest 1.3 mm from the die;
   two ground vias at the ground pad of every shunt capacitor. The drain nodes as in Tier 1, item 2. DRC without
   errors; `layoutcheck.py` passes the drain nodes and the gate drive.
2. **The drivers' supply and enable:** +5VP (0.5 mm) and DRV_DIS (0.25 mm) run on B.Cu along y 108.25 and 107.25
   under the four stages, into each stage through the vias at its C8x2 and C8x4. They come up through two vias in
   front of the 40 m stage: +5VP from U805 below the regulator and through C803, DRV_DIS from R806 and TP802.
3. **The PA control group:** U805 with C804 and C805 moved 9.5 mm to the front, so that the region below U802 holds the
   enable delay (U804, R805, C806, C807, R806, TP802) and the clocks run straight to the right. U802 gets +5VP from
   C805 along its left side, with C802 at pin 14. The CK lines as in the quick guide above.
4. **The PA networks, PA_OUT, the relay coils and V_ENV** (Tier 1, item 5; Tier 2, item 9). In each lane PAb_O
   (0.8 mm, F.Cu) runs from L11x1 pin 2 down through C11x3 to C11x8 and along y 88.9 to the relay's two NO contacts.
   The two COM contacts are joined under the relay and go through two 0.8/0.4 mm vias to the PA_OUT bus on B.Cu,
   which runs along y 89.1 between the pads of the T106 and the relays, from the 20 m relay to x 168 and up to
   y 58.5; two 0.8/0.4 mm vias take it to F.Cu for the last 7 mm to K901 pin 14, as on v0.2, because the receive
   line RX_RF leaves the relay on B.Cu underneath (0.8 mm, about 165 mm in all). PAb_S (0.6 mm, F.Cu) runs from the series capacitors left along y 99.6 and
   up between the test point and C11x8 to L11x1 pin 1; on 20 m, whose stage is mirrored, straight up. For this
   TP811, TP821 and TP841 moved 0.55 mm to the left (to x 196.27, 165.77 and 226.77). The coil lines PAN80_N…PAN10_N
   (0.25 mm) and the coils' +5V (0.3 mm, 40 mA) leave U205 through a via at each pin and run on B.Cu down the left of
   the 40 m lane (x 153–155.6) and along y 92.5–95.15 under the relays; each relay takes its PAN line through a via
   between its contact columns and +5V through a via at A1. V_ENV (2 mm) leaves R703 on F.Cu to L821, changes to
   B.Cu through six 0.8/0.4 mm vias at x 153.5–155.5 and runs along y 97.5 to the four chokes, about 125 mm to the
   farthest (≈ 0.03 Ω, 0.09 V at 3 A); each choke's bypass C8x3 sits on F.Cu at its pin 1, C833 joins through a via.
   Ground vias at the output capacitors and at the bypass capacitors. On B.Cu the order from the rear is PA_OUT, the
   coil lines, V_ENV and the drain links, so nothing crosses on one layer; F.Cu and B.Cu cross only with both inner
   planes between them. DRC without errors; `layoutcheck.py` passes the networks and PA_OUT and reports the series
   node's copper with the drain's.
5. **Copper taken over from v0.2:** 155 parts stand where they stood on v0.2 (the receiver with the band-pass bank
   and RX_RF, the synthesizer, the MCU, the codec and most of RF out), and 89 parts moved with the front, 30 mm
   further front. Their routed v0.2 copper came over: the copper of each net was split into pieces that touch each
   other, and a piece came over, moved with its group, when every pad it touches belongs to one of the two groups
   and keeps its net; a ground via without a pad went with the group of the nearest pad, unless it lay at an edge
   of v0.2 that v0.3 does not have. 526 of the 879 pieces came over (1028 tracks, 531 vias); 18 that met copper of
   v0.3 were left out (FWD, which crossed R902 at its new place, a piece of T_DIN and 16 ground vias, six of them
   in the way of the RF out routing of step 6). So the receiver path, clocks and buses keep the routing that was
   checked on v0.2 (the receiver input in section 5 and the synthesizer in section 6 describe it). DRC without errors; `layoutcheck.py` passes the receiver band-pass and
   the receiver LO and IQ.
6. **RF out: the low-pass bank, the coupler and the tap** (Tier 2, items 7–9; sections 7 and 9 describe the result).
   The ladders on F.Cu at 0.8 mm, each shunt capacitor with two ground vias at its ground pad, each return on B.Cu
   from L12x3 to a 0.8/0.4 mm via beside pin 24 of its relay. LPF_IN and LPF_OUT as in section 7: the B.Cu runs
   keep In2 whole beneath them, so the coil lines cross the bank on In2 only between the rows and at its front,
   and the front halves of the buses run on F.Cu. CPL_A and CPL_B leave T901 on F.Cu, CPL_V passes under it on
   B.Cu; the ground vias of C907 and R903 moved below the LPF_OUT trunk. FWD now leaves the coupler to the north
   (B.Cu along y 13, down x 157) and joins its v0.2 route at x 149.97. The coil lines BAND80_N…BAND10_N and +5V come
   over from v0.2 as far as the F.Cu hops across TAP1 (x ≤ 156.7), +5V now fed from the via at U205 pin 10 east of
   the PAN vias; from there `route.py` laid them to the four relays with the filter rows closed to it (60 tracks,
   22 vias). `stitch.py` got a pass 0 that puts a ground via beside every via of a reference net (the return current
   changes between In1 and In2 there): 25 vias, inside courtyards where needed (tented). The stub of PA_OUT under
   each PA relay now leaves from the right one of its two vias: from between them it crossed the cusp between their
   openings in In2, where the fill's minimum width left a sliver without reference once the zones were filled with
   the net classes. DRC without errors; `layoutcheck.py` passes the low-pass bank (0.38–0.42 pF with the relays at
   0.2 mm panels) and the coupler and tap (mirrored, 0.029 pF from PA_OUT to the receive side).
7. **The envelope converter** (Tier 1, items 4–6; sections 3 and 4). The hot loop lies on F.Cu: +VIN (1.2 mm) runs
   along the pin 1 row of C710, C709, C708 and C703 at y 62 and through C713 (1.5 mm) into the tab of Q701. Ground
   (1.2 mm) runs along their pin 2 row at y 65 and through C713 to the sources of Q702. Each of the five capacitors
   has a ground via below it, and one more sits beside the sources. SW_ENV (F.Cu, no vias, 1.2–3 mm) runs from the
   source pins of Q701 straight down into the tab of Q702 and right into L701, with TP701 and the snubber below
   Q702. HO passes between the pads of C711 to R707, and GATE_H (0.4 mm) runs diagonally to the gate of Q701. HS
   returns from U701 and C711 to the sources of Q701 above R707 and right of the gate pin: 18 of the 36 mm of
   SW_ENV, and the gate loop encloses ≈ 25 mm². R204 leaves no room for vias beside U701, so its ground pin and LO
   get their vias under its body. LO (0.4 mm, 14.5 mm) runs on B.Cu over the In2 ground to R708, and GATE_L runs
   straight to the gate of Q702. VDD_ENV goes from pin 1 to C702, along y 58.5 below U701 to C701 and R706, and on
   B.Cu to the zener D702. In the filter, ENV1 (2.5 mm) runs from L701 straight down to L702 and on to C704.
   VENV_F (2 mm) runs from L702 down into R703 from the top, to C705, and diagonally past C705 to D701; the +VIN
   side of D701 comes with the power distribution. The Kelvin lines (0.25 mm) leave the inner halves of the R703
   lands. IN+ leaves at the bottom edge of pin 1 and comes up beside U702 to pin 3. IN− leaves low in pin 2,
   because the end cap of the 2 mm VENV track reaches 1 mm out of the land's centre; it goes through a via and on
   B.Cu under R703 to a via above pin 4. The divider R704, R705 and TP702 take VENV over 0.3 mm on B.Cu from the
   VENV vias along y 102.4, between the film capacitors. I_PA runs from U702 along y 108 on F.Cu, VENV_SENSE starts
   at the divider; both run north on B.Cu at x 122 and 123, under the half bridge over the In2 ground, to U204 (94
   and 64 mm). In1 and In2 lie between them and the switch node, and x 122.5 is kept free for TEMP_PA. `stitch.py`
   pass 0 added three ground vias beside their vias. DRC without errors; `layoutcheck.py` passes the hot loop, the
   Kelvin sense and the ADC feedback.
8. **Power distribution: the input, +VIN and its branches** (section 8; Tier 1, item 5 for D701). VIN_RAW could
   not run under U101 on B.Cu as the placement planned: the rule area `U101 thermal copper` keeps tracks out of B.Cu
   there, and on F.Cu U101 and its capacitors close the way. It leaves J102 on F.Cu to four 0.8/0.4 mm vias west of
   the rule area and runs on B.Cu around it: down x 26.85 (2 mm), along y 24.2–24.6 (1.1 mm for 5 mm between the rule
   area and the ground pad of SW201, then 1.6 mm), up x 54.5 (2 mm) under the tab of Q101, and through four vias under
   F101 into its pin 1; J101 joins it along y 13.9. That is about 76 mm before the fuse (≈ 22 mΩ, 0.2 W at 3 A),
   where the plan had about 20 mm. VIN_F runs from F101 pin 2 straight down into the tab of Q101. The input group of
   +VIN is routed as on v0.2: 1.2 mm on F.Cu from Q101 pin 3 through D104, TP101, R101, C103, C102 and C105 to U101
   pin 1, to C101 and D102, and 0.6 mm round the tab of U103 to C112 and U103 pin 3. The main way to the envelope
   converter (2 mm, ≈ 3 A, ≈ 100 mm, ≈ 25 mΩ) lies on F.Cu: from Q101 pin 3 below the tab of Q101 along y 18.3 to
   x 63.9, east of the keepout of the Pico W antenna, down x 63.9 and along y 62.3 into C710. It crosses the buses
   there over their B.Cu runs; CLK_MON, their one F.Cu line, passes under it on B.Cu along y 29.95 between REF and
   SI_SCL, with a ground via beside each of its two vias, and then runs straight to its v0.2 way (94.5 mm, at most
   95). The clamp diode D701 returns through three vias on B.Cu (2 mm) up x 130.9 and along y 63.25 to three vias
   below the tab of Q701, at C713 and C703. U805 takes +VIN from D701's cathode on B.Cu (0.8 mm) to C804. The front
   (FB103 for U107, U105 and C118) gets it from two vias at the foot of the main way, on B.Cu (1 mm) along y 61.6 and
   diagonally to x 22.8, through two vias beside FB103. The via of FWD (In2 to B.Cu) moved 3.4 mm east and the ground
   via of C201 0.6 mm up, out of VIN_RAW's run; three ground vias left the main way. DRC without errors;
   `layoutcheck.py` passes the U101 thermal copper (B.Cu 5.27 cm², 6.60 cm² in all).
9. **The supplies: +5V, +3V3, +3.3VA and the accessory supply** (Tier 4, item 20). The local +5V group at U101 is
   routed as on v0.2, whose parts did not move: U101 pin 3 through C107 and C106 to TP103 on F.Cu, from C106 down to
   In2, which branches to U202 and C201 and to D103 and FB102, and the trunk on In2 to the relay driver U205 (202 mm,
   168 mm of it on In2). `route.py` laid the rest (282 tracks, 65 vias): +5V 32 mm, ACC_5V 27 mm on F.Cu, +3.3VA
   356 mm and +3V3 569 mm, mostly on In2 (232 and 403 mm), where the router keeps 1 mm away from under the B.Cu tracks
   of the clocks and the RF and analog lines. Three pins of U1003 (4, 12 and 15), which its fan-out could not reach
   between the fine pins, are joined by hand on F.Cu. A +3V3 via beside U204 moved 0.3 mm, from (117.82, 48.5) to
   (118.0, 48.3): its opening in In2 cut into the reference of VENV_SENSE. DRC without errors; every supply is
   connected.
10. **The envelope PWM** (Tier 3, item 17). ENV_PWM_H and ENV_PWM_L (0.25 mm, Clock) leave the Pico on F.Cu, run down
    to y 64.6 and 63.9, south of the +VIN main way (y 62.3), and along them to x 104.3 and 103.7. There they pass
    under the main way on B.Cu to y 60.6 and 59.6 and come up to U701: L through R702, then on B.Cu under H to pin 6,
    H through R701 to pin 5. They measure 85.2 mm (H) and 80.8 mm (L) against 90 mm. Four ground vias of v0.2 that
    stood in their way were left out, at (112.0, 53.5), (73.75, 64.35), (75.75, 65.15) and (88.15, 64.75). R702's
    ground pad, which the two lines enclose, got its own ground via at (105.5, 58.65), so that its fill is not an
    island.
11. **CLK_TX** (Tier 2, item 8; section 6). From R303 and TP303, both in the track, it runs south-west to x 101.5 and
    down on F.Cu. It passes under the +VIN main way and the PWM lines on B.Cu (y 60.15–67.75) and continues on F.Cu
    down x 101.5, west of the mounting hole H5. From y 92.05 it runs diagonally to the row of the divider R704/R705
    and along y 108.92, between I_PA and the accessory parts. R804, the pull-down, moved into the track
    3 mm before U802 (to (147.5, 109.66), rotated by 180°, its ground via below pad 2). At x 150.4 a via takes the
    clock to B.Cu under U802. A via between pins 1 and 12 feeds both pins on F.Cu, and a second via feeds pin 4. Pin 9
    is reached by a loop on F.Cu north of the top row (y 105.75). That makes five clock vias, each with a ground via
    0.95–1.43 mm away. CLK2_RAW and CLK_TX measure 129.5 mm against 135 mm. `route.py`'s own way was 146 mm long and
    ran on B.Cu over power tracks on In2. For the 0.75 mm that v0.2 kept between the Si5351 clocks and Analog or
    RF_SIG copper (now kept by hand, see the rules above), I_PA moved to y 107.88 and its via to (121.75, 107.7):
    0.79 mm from the clock. The +VIN via at D701 moved 0.2 mm up, to (129.5, 106.9), because its opening in In1 cut
    into I_PA's reference. A +3V3 via moved from (142.61, 109.6) to (142.45, 109.8), and the ground via beside I_PA's
    via from (120.65, 108.65) to (120.3, 107.95), both out of the clock's way. DRC without errors; `layoutcheck.py`
    passes the Si5351 clocks and the ADC feedback.
12. **The remaining signals** (Tiers 3 and 4: the controls, the display, the I²C buses, the accessory port, TEMP_PA,
    the band and PAN lines). `route.py` laid them in two runs, each on the board with the copper before it: run A
    21 nets (the buttons, keys and encoder, the display lines and LCD_BL, MIC_ADC, PTT_N, PA_EN_N, SYNC_5VF, TEMP_PA,
    TR and the PAN lines), run B 15 nets (the I²C buses, DAC_IP, the touch lines, the rest of the encoder and buttons
    and the accessory port). DAC_IP starts as on v0.2. Around U203 and U204 the order of the runs closed the pins in:
    SDA, SCL, PAN10, ENC_SW and BTN2_N found no way out. Every net in x 105.5–126, y 34.6–54 was cleared there and
    the two ICs fanned out by hand after v0.2's arrangement (62 tracks, 14 vias); a third run joined the fan-out to
    the rest (10 nets, 119 tracks, 25 vias). +3V3 now comes from C204 on F.Cu diagonally to a via at
    (114.375, 44.275) and on In2 to a via at (118.95, 38.51) on R208's +3V3 track; pin 8 of U204 is fed under its
    body from the west, and the via that step 9 had moved to (118.0, 48.3) is gone. TEMP_PA leaves pin 6 through one
    via and runs on In2 along y 50.0 and down x 124.37. VENV_SENSE now leaves pin 7 on F.Cu round that via to a via
    at (118.75, 51.7) and runs on B.Cu along y 51.7 to x 123, so TEMP_PA passes under its F.Cu part and not under its
    B.Cu track (`layoutcheck.py` had found 0.27 mm² without reference). MIC_ADC's B.Cu run under the pin row of the
    Pico moved from y 36.96 to 38.2, which gives the Pico's ground pin 33 its second spoke on B.Cu; the F.Cu fill at
    pin 18, closed in by ENC_B and ENV_PWM_H, got a ground via at (47.5, 60.6). I2C_SDA ran on In2 for 30 mm right
    under MIC_ADC (B.Cu, x 17.01) and moved to x 18.3, found by a check for broadside coupling (a B.Cu track over an
    In2 track of another net, 0.21 mm apart). At the accessory port, D904's pins 1 and 6 (ACC_SDA) and 3 and 4
    (ACC_SCL) are joined under its body and pin 2 has its own ground via west of it at (138.75, 113.75), as on v0.2;
    `route.py` laid ACC_SCL, ACC_SDA, ACC_SCL_B and ACC_READY round them again (33 tracks, 7 vias), ACC_READY now
    north of D904 instead of under it. Three vias moved by 0.07–0.1 mm and ENV_PWM_H dips to y 64.75 over 1.35 mm
    beside ENV_PWM_L's via at (103.69, 63.9): the openings of these vias in In1 or In2 reached 0.01–0.03 mm under a
    neighbouring line that `layoutcheck.py --strict` checks (ENV_PWM_L now at (111.5, 54.6), +3V3F at
    (8.33, 95.33), CLK_MON at (62.33, 29.88)). Five vias and two In2 stubs that the runs had left without function
    are gone. In all 689 tracks and 175 vias, 3.56 m. DRC without errors; `layoutcheck.py` passes, also with
    `--strict`, and the Si5351 clocks keep 0.75 mm from RF_SIG and Analog copper.
13. **Ground stitching.** `stitch.py` with all four passes and the values of v0.2 (D 10, EDGE 6, TRACK 4), run once
    more after the accessory port: 257 vias, 4 beside signal vias (pass 0), 43 along the board edge, 70 along the
    clock and RF tracks and 140 in the fill. 18 signal vias have no legal spot within reach; each has a ground via
    1.7–5 mm away, and the vias of PA40_D and PA80_D carry the feed from the chokes on B.Cu, a direct current. The
    fill farther than 10 mm from a ground via (F.Cu 324 mm², B.Cu 323 mm², In2 375 mm²) lies under courtyards that
    keep vias out, above all those of the toroids L1101–L1131 and of the Pico; beside L1121 the board edge has no via
    for more than 10 mm. The board now has 2935 tracks (12.3 m) and 1366 vias, 836 of them ground. DRC without
    errors and 4 unconnected items, the bump 3 of each EPC2052 (P2 in [NEXT.md](../../NEXT.md), closed in item 14);
    `layoutcheck.py --strict` passes. The silkscreen warnings of the placement (designators
    over copper and outlines) are left for the clean-up at the end.
14. **The owner's decisions P1–P5** (23 December 2026, [NEXT.md](../../NEXT.md)). P1: R811 and R812 4.7 Ω, R821 and
    R822 3.9 Ω, values only. P2: bump 3 of each EPC2052 belongs to SKb (`symbols.py`: pin 3 stacked on SK) and joins
    the SK track at C8x1 through a link of 0.25 mm on F.Cu, 0.48 mm long (on 80 m from (208.67, 109.55) to
    (209.15, 109.55); the same on every stage). That closes the last four connections. The turn-on loop computes to
    3.08 nH through bump 2 and to 3.14 nH through bump 3, which lies farther from the G track; the two together keep
    about 3.1 nH, as does the turn-off loop (3.09 nH). P4: the trunk of PA_OUT on B.Cu, along y 89.2 from x 270.45 to
    168 and up x 168 to the vias at y 58.5, is 2.0 mm wide and 0.1 mm farther south than before, 0.6 mm from the pads
    of L1101–L1131. The rule area `PA_OUT cut-out` keeps tracks and the ground fill out of In2 within 1.6 mm of its
    centre line, so its plane is In1, 1.29 mm away, with the B.Cu fill 0.6 mm beside it. A two-dimensional field
    solution (quasi-static, with the solder mask) gives 46 Ω, against 32 Ω for the 0.8 mm over In2 before; 1.7 mm
    would give 50 Ω, but on 10 m the difference is SWR 1.03 against 1.00. The stubs to the relays and the links
    between their vias stay 0.8 mm (2 mm each), and so does the run on F.Cu to K901 (10 mm). The ground via beside
    the vias at the K901 end moved 0.4 mm west, to (166.05, 59.75). `layoutcheck.py` checks the trunk against In1 and
    finds no copper of In2 under it. P5: VIN_RAW stays as routed in step 8. The stitching ran again after these
    changes: 261 vias, 4 beside signal vias, 43 along the edge, 73 along the clock and RF tracks and 141 in the fill;
    beside L1121 and K1121 the board edge has no via for more than 10 mm, as beside L1121 before. The board now has
    2939 tracks (12.3 m) and 1370 vias, 840 of them ground. DRC without errors and without unconnected items, the
    schematic parity clean; `layoutcheck.py --strict` passes, and `ROUTED` in hardware.yml is `"true"`.
15. **Silkscreen** (23 December 2026). The 122 designators that lay on pads, on other silkscreen or over the edge
    (325 of the 369 warnings) moved to the nearest free spot beside their part, at least 0.2 mm from every other
    text: upright, or turned by 90° where that is closer, under another part's body only where nothing else is free.
    17 designators that still had their default place came as close to a neighbour's (Q821 and R825 read as
    "Q821R825") and moved the same way; the others stay where the owner placed them on v0.2. C821 keeps only 0.05 mm
    to the next text. That of C824, between C821, C822 and U821, found no spot within 3.2 mm and is hidden on the
    silkscreen; it stays on F.Fab, in the assembly drawing. 58 warnings remain, all in the four gate loops: the parts
    there sit 0.15–0.2 mm apart, closer than their silkscreen outlines allow (U8x1, Q8x1, C8x1, C8x2, R8x1–R8x4), and
    the outline of the heat sink HS801 crosses the pads of C8x2. The board house leaves silkscreen off the pads
    anyway.
16. **The gate loops' outlines and the labels** (24 December 2026, S1 in [NEXT.md](../../NEXT.md), asked by the owner).
    The parts of the gate loops use copies of their footprints without the silkscreen outlines
    (`footprints.py`, `GATE_LOOP_PARTS`: U8x1, C8x1, C8x2 and R8x1–R8x4, `..._NoOutline` in `lib/osw.pretty`; the
    schematic regenerated with `redraw.py`, only these 22 footprint fields changed). The LMG1020 keeps a pin-1 mark,
    smaller than KiCad's and beside ball A1, where C8x1 leaves room; the EPC2052 keeps its pin-1 corner and the two
    sides away from the driver; the outline of HS801 leaves 1.05 mm free on either side of each C8x2. On the board
    only the silkscreen, the library links and the descriptions of these footprints changed, not their pads or the
    copper. The labels of v0.2 came over as well, for the owner's fine placement: each at the same offset from the
    part it labels, which mostly sits where it sat on v0.2 or 30 mm farther front (the jacks, the buttons, the
    loudspeaker, the display socket, the github line at the front edge). Four found their old place taken by new
    parts and went to the nearest free spot: the info block (now "OSW v0.3" and "25 W") between the Pico and the
    display, "11m TX lock" upright beside JP203, "TFT" lower beside J1005 and "Low-pass" between the inductors;
    "ADDONS" went to the bottom side with J903, mirrored. New: the band of each stage next to its drain test point
    (40 m, 80 m, 10 m, 20 m; the stage of 10 m sends 11 m as well). The DRC finds nothing at all, not even a warning:
    no errors, no warnings, no unconnected items, the schematic parity clean; `layoutcheck.py --strict` and
    `check.py` pass.
