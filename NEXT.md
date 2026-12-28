# Next

What is open, in the order in which it is done. What is finished, with its reasons, decisions and measurements, is in
[HISTORY.md](HISTORY.md); z8, P1 and so on name its items. A point that is done leaves this file: its result goes into
the document it belongs to, the story of it into HISTORY.md.

## The list of 27 December 2026

Approved by the owner, in this order. The owner allowed committing and pushing to `main` after every checked step of
this list. Every change of one board: check whether it concerns the other one too.

- [x] 1. to 4. The state pushed, the 25 W board changed before ordering, the GitHub issues answered, one firmware for
  both boards (z20 to z25).
- [x] 5. One repository for both boards, both always kept up (z21, z26). Only the branch `osw-5w` still stands:
  question 1 below.
- [ ] 6. [The 5 W board: a new revision](#step-6-the-5-w-board) with everything it lacks, the half bridge of the 25 W
  board included, and a hole at the rear.
- [ ] 7. [SSTV in the radio](#step-7-sstv), with the download of pySSTV.
- [ ] Before ordering, at the very end: place the texts of the silkscreen finely, together with the owner.

## Questions to the owner

1. **The branch `osw-5w`:** delete it? Its board is in `main` as `hardware/osw-5w`, the tag and the release `osw-v0.2`
   keep its files, and what its notes ask for (M1 to M3) is in step 6.
2. **The supply formula of the protection** (`sup_r_input` in txguard.c) subtracts the drop of the fuse and of the
   reverse-polarity part, but VIN_SENSE already sits behind them, on both boards: up to about 0.18 V too careful at full
   power. Take the term out?
3. **The ADS1115** (`hk_poll` in hk.c): if the start of a conversion fails on the bus, the next result counts once for the
   wrong channel. Proposal: take a result only after a start that was acknowledged.
4. **FreeDV** (codec2, LGPL 2.1): once it comes, a build variant of its own, so that the normal firmware stays with
   permissive licences? Recommended (z16).
5. **A rule for the 25 W board:** 0.75 mm between the Si5351 clocks and the RF and analog copper, as the 5 W board has it
   in `osw.kicad_dru`. The board keeps the distance already; the rule would hold later changes to it. Take it in?
6. **The 3D view on the web page** shows the 25 W board only. The 5 W board as well, with a switch, after step 6?

## Step 6: the 5 W board

A new revision that brings the board to the state of the 25 W board. v0.2 was routed on 15 December 2026 and never
built; it must not be ordered as it is. Compared part by part on 27 December 2026 (z23); the limits of the firmware
(`sim/pa/limits5.py`) are already computed for the new revision.

- [ ] **Delay of the drive** (R805 10 kΩ, C806 47 nF, U804 74LVC1G17 with C807, R806 1 kΩ) between PA_EN_N and the
  enable inputs of the 74ACT244. Necessary: if the drive stops at a V_ENV of 11 V, the drain rises to 88–276 V even into
  50 Ω, and the BS170 stands 60 V. Its 1 kΩ also cures a second fault: with USB alone the Pico drives PA_EN_N high
  straight into the unpowered 74ACT244 ([data sheet](https://www.ti.com/lit/ds/symlink/sn74act244.pdf): VCC + 0.5 V, or
  20 mA through the clamp).
- [ ] **The half bridge of the 25 W board** in small: the UCC27282 behind R706 (47 Ω) and D702 (SMAJ15A), a bootstrap
  capacitor, and an N-channel FET for Q701 too (the IRLML0030 of Q702). A surge at the input, which D102 clamps only at
  up to 26 V, then no longer reaches the driver (the TC4428 is rated 22 V) or the gate of Q701 (±20 V).
- [ ] **C906 200 pF** instead of 180 pF: directivity of the coupler 27–53 dB instead of 22–28 dB.
- [ ] **The display with USB alone:** R1031 (1 kΩ) in T_CS; and its reset from GPIO1 of U1003 through R1032 (1 kΩ).
- [ ] **The receiver's I/Q amplifiers:** R403, R404, R407 and R408 470 Ω, R405, R406, R409 and R410 47 kΩ, C413 and C414
  150 pF C0G: noise figure 14–17 dB instead of 24–27 dB ([sim/qsd](sim/qsd/README.md)).
- [ ] **A mounting hole at (119, 4) mm** on the rear edge: 20 N on the antenna jack bend the board by 0.17–0.40 mm instead
  of 1.3–2.3 mm ([sim/mech](sim/mech/README.md)).
- The board ID stays as it is: P00, P01 and P15 of U203 open mean the 5 W board.
- The rest of the differences belongs to 25 W: the input's fuse and MOSFET, the converter for 3 A, the PA, the low-pass
  on T68 and 200 V, the scales of the coupler and the tap.

Then: ERC, DRC with parity, `layoutcheck.py --strict`, the ground stitching, BOM and schematic PDF, the 3D images and
the layer pictures, the documents of the board, [hardware/README.md](hardware/README.md#the-two-boards) and the README,
the firmware's PWM polarity (the TC4428 inverted channel A), and the entries in `CHANGES` of
`hardware/tools/schgen/boards.py` with the old variants in `design.py`.

## Step 7: SSTV

The owner's wish of 25 December 2026 (z15): SSTV in the radio, both ways, also with pictures painted on the touch
screen. The plan, approved on 27 December 2026 together with the download of pySSTV:

- [ ] S1. **Modes:** Martin 1 (114 s), Scottie 1 (110 s) and Robot 36 (36 s). Martin 2 (58 s) and Scottie 2 (71 s) come
  with them, as only their times differ. Every mode is a row of one table: the VIS code at the start that names it, the
  lines, the order and the length of sync, porch and colours, after the Dayton paper (J. L. Barber, N7CXI, 2000). Not in
  this step: the PD modes (PD 120 has 640 × 496 pixels, too many for the RAM) and digital SSTV.
- [ ] S2. **Memory:** the picture lies in `gk_pool`, 320 × 256 pixels in RGB565, 163,840 of its 181,440 bytes. The other
  17,600 hold the lines being decoded, or the strokes of a painting. The rules of item z18 apply.
- [ ] S3. **Receiving**, on core 0 from the receiver's audio (`rx_audio_at`, 15.625 kHz): a frequency demodulator; the
  VIS code picks the mode, or the operator picks it and starts by hand; the leader at 1900 Hz gives the tuning error, by
  which black (1500 Hz) and white (2300 Hz) shift; the sync pulses hold the start of the lines and so take out the slant
  (100 ppm between the two clocks would be 25 pixels in Martin 1). Every line is drawn as it comes. Noise reduction and
  the automatic notch are off meanwhile, as they would take the tones away, and the filter is at least 2.7 kHz wide.
- [ ] S4. **Sending:** a source of its own in the transmit chain, beside the one of FT8: the tone follows the picture
  sample by sample and its phase runs on, so the envelope stays constant. Protection, relays, power limit and time limit
  as for every transmission (`tx_timeout` is 180 s, Martin 1 takes 115 s with its start). It needs the callsign
  (`set callsign`), which stands in the top 16 lines of every picture. Power: a setting of its own, 10 W at first, as
  FT8 has.
- [ ] S5. **Painting:** with the finger or a stylus, twelve colours, three widths, an eraser, undo, text through the
  keyboard of the CW screen; on a plain colour, a test picture or a kept picture, so that a received one can be painted
  over and sent back.
- [ ] S6. **Screen:** SSTV in MENU. The picture at full size on the left (253 of its 256 lines are free between the status
  line and the keys; the last three are kept and sent, but not shown), on the right 160 pixels for the mode, a tuning
  help, the signal and the progress. Keys: RECEIVE, PAINT, PICTURES, SEND, MODE and MENU.
- [ ] S7. **Frequencies:** one key takes the band's image centre of activity of the IARU Region 1 band plan, 3735, 7165,
  14230 or 28680 kHz, LSB below 10 MHz, USB above (from copies of the plan of 2014 to 2020; check the current edition).
- [ ] S8. **Keeping pictures:** eight places of 160 kB in the flash below the voice memories (1.3 of the 2.5 MB free
  there). A received picture is kept by itself after its last line (a setting), the oldest one without a mark goes.
  Writing one takes about 2.5 s, in which the receiver has gaps, so never during a picture and never while transmitting.
- [ ] S9. **Console and PC:** a group `sstv` (status, mode, rx, tx, stop, keep, list), and `tools/osw.py sstv get` and
  `put` carry pictures between the radio and the PC as PNG.
- [ ] S10. **Simulator:** a station in the simulated band sends test pictures in the three modes in turn; in the browser
  one can paint a picture, send it and see it arrive.
- [ ] S11. **Tests in the CI:** every mode sent and received again on the PC, clean and in noise, mistuned by 100 Hz, with
  clocks 100 ppm apart, with the start missing and broken off; the error of the picture has a limit. As sender and
  receiver share the table, a mistake in it would show in neither: recordings of pySSTV (MIT), an encoder of others,
  check the receiver, and a PC program (QSSTV or MMSSTV) checks the sender. The new screens go through `osw_tests gui`
  and the stack estimate.
- [ ] S12. **Order:** table, sender and receiver with their tests; the receive screen and the simulator's station;
  painting and keeping; sending in the simulator; at last the board, into a dummy load first. Each step goes into the
  firmware README and the browser simulator.

## Before ordering the 25 W board

- [ ] The owner's own review of the board in KiCad; after it the board is closed.
- [ ] The expert review of the schematic and the board.
- [ ] The own footprints printed at 1:1 and the parts put on them, the heat sink on its spacers, K901 and J903 as well,
  and the first display module measured against its drawing
  ([LAYOUT.md](hardware/osw-25w/LAYOUT.md#check-before-ordering)).
- [ ] The values of the PSMN7R5-30YLD and the IPD50P04P4L-11 in `sim/pa` against their data sheets: they come from
  distributor listings.
- [ ] The second sources of Würth capacitors that were built from the makers' codes: CL21B334KBFNNNE, GRM3195C2A221JA01D,
  GRM3195C2A331JA01D.
- [ ] The pad ring of the WA-SMST spacers reaches its 4.4 mm hole, as in KiCad's land pattern: the DFM check of the board
  house (D24).
- [ ] The texts of the silkscreen placed finely, together with the owner; then `render3d.py`, `layers.py` and
  `fab.py --docs` once more. To look at again: RF OUT and 50Ω, which made room for the hole H9 (z24).
- [ ] The tag `osw-25w-v0.3` when the owner asks: `release.yml` then publishes the fabrication files.
- [ ] A winding guide for all toroids (wire, turns, how far spreading or compressing them trims the inductance, mounting
  with neutral-cure silicone), promised before the first build.

## On the first board

What to measure on the board itself stands in [its README](hardware/osw-25w/README.md#open-points) (On the board, nine
points). With the firmware, in this order:

- [ ] **Start:** USB alone (+3V3F, +3.3VA and +5VF near 0 V, no light), then the 13.8 V (picture, receiver), out and in
  again, with the PC connected all the time (z25).
- [ ] **Display and controls:** the picture's orientation and colours (`lcd`), the touch calibrated with real taps.
- [ ] **Receiver:** I and Q the right way round (`codec swap`), the test tone (`codec tone`), the load of core 1 with the
  narrow CW filter, noise reduction, blanker and notch (`codec status`; if it is too much: CMSIS-DSP, or the symmetric
  taps folded), listening; `rx iqcal` and `rx smcal` per band.
- [ ] **Noise figure** of the receiver with both sets of resistors at U403 (4.7 kΩ and 470 Ω); the level of the TCXO at XA
  of the Si5351 (at most 1.3 V; R307 has room for a series resistor); an OPA1612 in place of the LT6231 (z20). If 10 m
  needs more, an instrumentation-amplifier input as planned in docs/00 (9–12 dB) or a preamplifier for 10 m.
- [ ] **The Si5351 quick test again** on the assembled board, before the update rate is chosen: 16,000 updates/s, or up to
  24,000.
- [ ] **Transmitter:** into a dummy load at rising power; the PWM word's latency, `si_lat` and `env_lead` (`tx cfg`)
  against the opposite sideband and the IMD through the tap; core 1's stack while transmitting (estimated 2064 of 4096);
  then every routine of `cal` per band.
- [ ] **Stacks:** `stack_free` and `core1_stack_free` of `info` with the display, the touch and FT8 running.
- [ ] **Analyser:** its readings at 1 W against 50 Ω and 100 Ω, and an antenna analyser of the owner's, if there is one.
- [ ] **On the air:** FT8 and FT4 beside WSJT-X (the time of the decoder per slot, DT and frequency as WSJT-X reads them,
  the first symbol of FT4), a WSPR beacon.
- [ ] **When 80 and 40 m are built** (not in the first build): the four shunt capacitors of 80 m (C1101, C1104–C1106,
  12.6 A rms, 0.3 W each in the model, an upper estimate) by touch or with a thermal camera at the first long carrier;
  the ringing at the drain of 40 m (into an open line up to 122 V in the model, 2 V above the pulse rating, an upper
  estimate) at a low V_ENV before 40 m runs into a mismatch at full power.

## Firmware, open

- [ ] On the bench Pico or on Linux: `tools/osw.py audio` with arecord and aplay (written, never run); WSJT-X itself
  through the sound card and CAT; the PIO's frames on the Si5351 module (with the owner's yes for the image).
- [ ] The front panel and the workshop in the browser with a real radio: which port Web Serial offers first on Windows and
  Linux, the sound card's names in Chrome, the delay of the headset's audio.
- [ ] Not written yet: counting CLK_MON, muting the receiver at a band change (it only waits for the PLL's lock), the
  accessory port's own I²C format (band data and the tuner).
- [ ] A USB product id from Raspberry Pi (the owner applies); until then the pico-sdk's id with the serial number `OSW-…`.
- [ ] With the pico-sdk that brings a later TinyUSB (planned for 2.3.2): the fix in `usb_audio.c` can go, and
  `tud_audio_rx_done_pre_read_cb` becomes `tud_audio_rx_done_isr`. The build stops on any other version of TinyUSB and
  says so (item y).

## Later

- **Antenna tuner** ([docs/01 §5.2](docs/01-architecture.md#52-antenna-tuner), [sim/tuner](sim/tuner/README.md)), after
  the first board: binary steps and the IM42CGR are decided. Open: the cores of the large coils for 25 W (up to 4 W of
  loss into SWR 10), how to trim the small parts (±17 nH, ±2.5 pF), the I²C addresses on the accessory bus, the search in
  the firmware (the sketch in tuner.py misses 4–7 % of the loads; about 1 W, the envelope at zero while the relays
  switch, settings kept per band and frequency range). It takes its 5 V from J903; the IM42CGR keeps its set voltage with
  only 0.03 V to spare in the worst case, so that supply must not sag.
- **The case**, with the owner, as a new object of the 3D view, parametric from the outline and the holes of the board. To
  decide first: material, front plate, how the boards stack, ventilation.
- **TCXO phase noise:** IQD gives maximum values only; typical values or a plot are requested from Würth (8 December
  2026). If the part is clearly worse, another 3.2 × 2.5 mm TCXO fits the same pads (candidates: HISTORY.md, Next, item
  4). At the maximum of −135 dBc/Hz at 1 kHz it has no great consequences.
- **A badge for the parts cost**, once a complete BOM with prices exists. The badge of the bare board's price is kept by
  hand together with the paragraph on the cost.
- **The blog post:** its links into `hardware/osw` broke with the move to two folders; the owner may rework it as a whole
  at the end, so they are no constraint.
- **A classic linear version** stays an idea: one line in the README, no folder (M7 of z21).
- **The three GitHub issues** stay open until the first board is measured (z20).

## Owner's own tasks

- Ordering: the relays first, everything for the full board (12 + 1). Two Würth samples each of 830410004801 and
  830410011101 were requested on 8 December; the CTS 525L25010ITR fits X301 as well. Keep the procurement lists
  ([25 W](hardware/osw-25w/PROCUREMENT.md), [5 W](hardware/osw-5w/PROCUREMENT.md)) up to date.
- The Samtec ESW-114-23-G-S for J1005 (Samtec had 38 ready to ship, DigiKey none) and the Würth parts the samples do not
  cover, the four standoffs 970170321, the terminals 691214110002 (2), the box header 61201021621 and the coupler choke
  74476420 among them. The rest from the current BOM.
- Display module: check its pins 10–14 and that it runs on 3.3 V at pin 1; measure the first one against its drawing.
- Front plate, flat: over the display, whose glass lies 22.65 mm above the board; a shaft extension with a knob for the
  encoder, a plunger with a cap for each button; a sound hole for the internal microphone MK1001 at x ≈ 28.5 mm, just
  above the board.
- Envelope stage measurement ([README of the board](hardware/osw-25w/README.md#open-points), On the board, point 7): check
  in the lab which oscilloscope is there (bandwidth, channels, FFT) and whether there is a load resistor of about 4 Ω
  (≥ 50 W) or an electronic load. Then we settle the method and the test firmware.
