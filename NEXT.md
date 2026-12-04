# Next session

Handover of 4 December 2026. Work happens on the branch `devboard-multiband` (not merged into main yet).

## State

- Dev board v0.1 is drafted for 80, 40, 20 and 10 m with an on-board relay bank: per band a class E network, a
  7th-order low-pass and a band-pass, each behind a G6K-2 (twelve relays plus K901), driven by a ULN2803A at the
  TCA9555. 11 m is received through the 10 m filters; transmitting there is locked by JP203 and the firmware.
- v0.1 is fitted for 20 m only; the other bands are placed and marked DNP.
- PCB 250 × 130 mm, placed, not routed. ERC clean, DRC without errors, parity 0, netlist equal to design.py.
- Simulated with the component values: every band gives 5.0–6.2 W at V_ENV = 11 V. Results and figures are in
  sim/pa/README.md and sim/filters/README.md, the README, docs/01 §4.7 and the German blog (docs/de).

## Open decisions for the owner

1. **Fit 10 m on v0.1 as well?** Recommendation: yes. It is the riskiest band: the BS170 output capacitance makes
   up most of the network, AM-PM is −22.7° at 1 V, IMD3 −47.2 dBc after predistortion, and the drain peak reaches
   59.2 V at SWR 2. It costs three relays, the network, the low-pass and the band-pass.
2. **Cost:** four bands bring a radio to ≈ 60–80 € instead of 45–60 € (G6K-2F-Y ≈ 0.9–1.5 $ at LCSC, twelve of
   them). Proposal: solder-bridge pads across the relay contacts, so that a single-band build needs no relays.
3. **SWR rule:** the documents say the firmware keeps V_ENV ≤ 11 V and lowers it once the measured SWR exceeds 1.5
   (at SWR 2 only 1 V of margin is left to the 60 V of the BS170). Confirm the threshold of 1.5.
4. **Low-pass relays:** each one switches the input and the output of its filter. Less than 0.2 pF may couple
   between the two sides, or the 2nd harmonic on 10 m rises above −60 dBc. Check the G6K-2 (datasheet or a
   measurement on the first board); the alternative is a second relay per low-pass.

## Next task, asked for by the owner: toroids standing instead of lying

All toroids are drawn lying (`osw:L_Toroid_T37_Horizontal`, `_T68_Horizontal`, `_FT50_Horizontal`,
`T_Toroid_FT37_Coupler`). On the FT50 and T68 footprints the two pads sit on opposite sides of the core
(±8.3 mm and ±10.8 mm). A winding spread over the whole core ends next to where it starts, so one end has to be led
back across the core. Standing, both pads sit side by side under the core, and a T68 needs about 18 × 7 mm instead
of about 23 × 18 mm.

What it involves (present it as numbered proposals before changing anything):

- `footprints.py`: standing footprints for T37, T50/FT50 (the 80 m low-pass and L801), T68 and the FT37 coupler.
- `board.py`: new placement of the low-pass bank, the PA networks and the other toroids, then shrink the board as
  far as it goes (it grew from 180 × 120 to 250 × 130 mm only for the bank).
- Check again: the stray budget of the drain node (10 pF, LAYOUT.md spot 2), the spacing between neighbouring
  toroids (standing ones couple more along their axis; alternate their orientation by 90°), mechanical fixing
  (glue), height in a case.
- Then ERC/DRC/parity, PDF, BOM, floor plan and 3D images, LAYOUT.md, hardware/README.md, the README PCB section
  and the German blog where the board size appears.

## Answered at the end of the session: 13.8 V supply

- The board takes 9–16 V, and 13.8 V is the best input. The envelope buck makes V_ENV from the input, so V_ENV
  stays a little below it: the full 11 V need about 12 V or more at the input. At 13.8 V the 5 V regulator
  dissipates up to 1.3 W (LAYOUT.md spot 8).
- More power: no. The firmware caps V_ENV at 11 V whatever the input. The drain peak is about 4.1 × V_ENV into
  50 Ω and up to 5.4 × V_ENV into SWR 2: at V_ENV = 13.8 V that would be 57 V and 74 V, above the 60 V of the
  BS170. At V_ENV = 12 V the stage gives 6.5 W on 20 m but already reaches 60 V at SWR 2. More power is the job of
  the 25 W PA module.

## Owner's own tasks

- 3D models (STEP) of the Würth BNC jack 60711002241501, the encoder 482020514001 and the screw terminal
  691253510002: download them from Würth, check the licence, add them to `hardware/lib/osw.3dshapes/`
  (README roadmap).
- Si5351 quick test on the bench ([firmware/si5351-quicktest](firmware/si5351-quicktest/)).
