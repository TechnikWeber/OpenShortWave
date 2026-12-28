# Next

What is open, in the order in which it is done. What is finished, with its reasons, decisions and measurements, is in
[HISTORY.md](HISTORY.md); z8, P1 and so on name its items. A point that is done leaves this file: its result goes into
the document it belongs to, the story of it into HISTORY.md.

## The list of 27 December 2026

Approved by the owner, in this order. The owner allowed committing and pushing to `main` after every checked step of
this list. Every change of one board: check whether it concerns the other one too.

- [x] 1. to 4. The state pushed, the 25 W board changed before ordering, the GitHub issues answered, one firmware for
  both boards (z20 to z25).
- [x] 5. One repository for both boards, both always kept up (z21, z26).
- [x] 6. The 5 W board: a new revision with everything it lacked, the half bridge of the 25 W board included, and a hole
  at the rear (z27).
- [x] 7. SSTV in the radio, with the download of pySSTV (z28): written and tried in the simulator. On the board it begins
  in a dummy load ([below](#on-the-first-board)).
- [ ] Before ordering, at the very end: place the texts of the silkscreen finely, together with the owner.

## The list of 28 December 2026

Twelve questions, all approved by the owner that day. Eleven are done (z29 of HISTORY.md), one waits for the first coil:

- [ ] 12. **The blog post:** a paragraph on the turns of the toroids, once the first coil is measured
  ([Owner's own tasks](#owners-own-tasks)).

## The parts lists, 28 December 2026

The owner asked for cheaper standard parts and for files that can go to JLCPCB as they are, and approved the proposal of
twelve points, the 10 m low-pass with 120 and 220 pF included; done: z30 of HISTORY.md.

Then, for the order, A to C first for the 25 W board and then for the 5 W board, D for both:

- [x] A. **The order lists** in two parts, what to buy now and what with the board, with the stock and the prices of
  28 December 2026: [25 W board](hardware/osw-25w/PROCUREMENT.md#the-order-list), [5 W
  board](hardware/osw-5w/PROCUREMENT.md#the-order-list). Two sets of the first cover most of the second.
- [x] B. **A print of the board at 1:1**, for putting the parts on: `osw-print-1to1.pdf` of the
  [25 W board](hardware/osw-25w/osw-print-1to1.pdf) and of the [5 W board](hardware/osw-5w/osw-print-1to1.pdf), one A4
  sheet each, with two scales and a list to tick off (28 December 2026).
- [x] C. **The papers for the reviews,** `REVIEW.md` of the [25 W board](hardware/osw-25w/REVIEW.md) and of the
  [5 W board](hardware/osw-5w/REVIEW.md): for the experts what the board is, ten critical points with numbers and
  questions; for the owner a walk through the board in KiCad, to tick off. The owner has asked many people, on LinkedIn
  and in several local clubs (28 December 2026).
- [x] D. **The way of soldering** in the [ordering instructions](hardware/README.md#the-parts-soldered-by-hand), for both
  boards: JLCPCB places the small parts and the relays, the rest comes by dispenser, iron and the hot air of the rework
  station, without an oven and a stencil.

## Waiting for the owner's answer

Five proposals of 28 December 2026:

1. **25 W up to 29.7 MHz, with the firmware alone.** The 25 W board gives 25 W up to 28.75 MHz, then 23.3 W at 29.0 and
   18.9 W at 29.7 MHz: V_ENV ends at 11 V on every band, so that 25 W come from a 12 V battery too, and one fixed network
   covers 26.965 to 29.7 MHz. The transistor has room there (0.16 W of loss at 29.7 MHz, 3.6 W at 26.965 MHz). Computed
   with `pa25.py`: 25 W need 11.5 V at 29.0, 12.0 V at 29.3 and 12.6 V at 29.7 MHz, and a supply of 12.5, 13.0 and
   13.65 V at the jack. At 12.6 V and 29.7 MHz an open line brings the drain to about 105 V and 68 W for 45 µs, less than
   what 11 V allow today (122 V on 40 m, 76 W on 11 m). To do: the ceiling by frequency above 28.7 MHz (`txguard.c`,
   `paheat.c`, `limits25.py` with its table), the tests, the documents. The 5 W board would need 11.2 V for 5.0 instead of
   4.85 W at 29.7 MHz.
2. **Q101 of the 25 W board as IPD50P04P4L11ATMA2** in the schematic and the BOM. Infineon has discontinued the number
   …ATMA1 (PD_219_24); …ATMA2 is the same part under a new number. The 5 W board has no such part.
3. **The drain neck of the four GaN stages wider** (25 W board, only copper). Between the bumps of the die and the wide
   strip the drain runs on 0.3 mm. Estimated in two dimensions, with the currents of `pa25.py` and the skin effect: with a
   25 W carrier the copper up to the first capacitor loses about 1.3 W at 3.5 MHz, its hottest point 57 K above the board;
   0.5 W and 23 K at 7.0 MHz; 0.1 W and 3 K on 20, 11 and 10 m. Widened to the left right behind the outer bump: 0.9 W and
   27 K, 0.4 W and 11 K. It does not matter for the first build, but 80 and 40 m come onto the same board later. To do: a
   small area on F.Cu at each die, the ground keeping its 0.3 mm; then the checks and the pictures. The 5 W board has no
   such place.
4. **The transistors and drivers of 80 and 40 m soldered with the first build** (25 W board): Q811, Q821, U811 and U821
   with the small parts of their gate loops. Then nobody has to heat a finished board to 150 °C under its heat sink
   later; the networks, relays and chokes of the two bands can wait. The ten EPC2052 of the order list are enough, the
   LMG1020 would be four instead of two (about 10 €).
5. **A second source for three parts DigiKey does not have now,** only in the parts list: F101 of the 5 W board (Bourns
   MF-MSMF150/24X-2, none until 12 March) as Littelfuse 1812L150/24MR, 1.5 A at up to 24 V in the same package too; R703
   of the 5 W board (Yageo PT1206FR-7W0R1L, none until 8 March) as Yageo RL1206FR-7W0R1L, 0.1 Ω 1 % 0.5 W; R901 and R902
   of the 25 W board (Yageo RC2512FK-0724RL, overdue) as Bourns CRM2512-FX-24R0ELF, 24 Ω 1 % 2 W, thick film. Each had
   more than 4,000 in stock.

## Before ordering the 25 W board

- [ ] The owner's own review of the board in KiCad, along the
  [walk through the board](hardware/osw-25w/REVIEW.md#a-walk-through-the-board-in-kicad); after it the board is closed.
- [ ] The reviews by others, with the [paper for them](hardware/osw-25w/REVIEW.md); every answer goes point by point to
  the owner.
- [ ] The parts put on the [print at 1:1](hardware/osw-25w/osw-print-1to1.pdf), the heat sink on its spacers, K901 and
  J903 as well, and the first display module measured against its drawing
  ([LAYOUT.md](hardware/osw-25w/LAYOUT.md#check-before-ordering)).
- [ ] The values of the PSMN7R5-30YLD and the IPD50P04P4L-11 in `sim/pa` against their data sheets: they come from
  distributor listings. The IPD50P04P4L-11 is checked and right (Infineon, Rev. 1.1). For the PSMN7R5-30YLD the listings
  agree with the model, only its gate charge of 11.3 nC is the typical value, not the largest (no matter for the
  result); Nexperia's server refuses scripts, so the owner opens the data sheet once.
- [ ] The pad ring of the WA-SMST spacers reaches its 4.4 mm hole, as in KiCad's land pattern: the DFM check of the board
  house (D24).
- [ ] The texts of the silkscreen placed finely, together with the owner; then `render3d.py`, `layers.py` and
  `fab.py --docs` once more. To look at again: RF OUT and 50Ω, which made room for the hole H9 (z24).
- [ ] The tag `osw-25w-v0.3` when the owner asks: `release.yml` then publishes the fabrication files.

## Before ordering the 5 W board

It comes after the 25 W board. Its review, the prints of the footprints and the first display module are the same as
[above](#before-ordering-the-25-w-board), besides:

- [ ] The owner's own review of the changes of v0.3 in KiCad: the half bridge, the parts behind U802, H9 beside the jack
  ([LAYOUT.md](hardware/osw-5w/LAYOUT.md#v03-28-december-2026)).
- [ ] The texts of the silkscreen placed finely, together with the owner, then `render3d.py`, `layers.py` and
  `fab.py --docs` once more.
- [ ] The tag `osw-5w-v0.3` when the owner asks.

## On the first board

What to measure on the board itself stands in [its README](hardware/osw-25w/README.md#open-points) (On the board, nine
points). With the firmware, in this order:

- [ ] **Start:** USB alone (+3V3F, +3.3VA and +5VF near 0 V, no light), then the 13.8 V (picture, receiver), out and in
  again, with the PC connected all the time (z25).
- [ ] **Toroids:** the first coil measured before the others are wound (Owner's own tasks, below).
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
- [ ] **SSTV:** the first pictures into the dummy load, read by QSSTV or MMSSTV on a PC with another receiver: the
  colours, the last pixels of a picture, no slant; the load of core 1 while one is sent; how long the receiver is
  silent while one is written into the flash (2.5 s by the data sheet). Then a picture of another station, and one sent
  on the air.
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
- [ ] The SSTV sender in an SSTV program on a PC (QSSTV or MMSSTV): `OSW_WAV_DIR=<folder> osw_tests sstv` writes a
  transmission of every mode as a WAV file. So far pySSTV's tones check it.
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
- **FreeDV,** if it comes: as a build variant of its own, since codec2 is under the LGPL 2.1, so that the normal firmware
  keeps to permissive licences (the owner's decision of 28 December 2026; what it needs: z16 in HISTORY.md).
- **Murata** discontinues a part of its GRM series (notice D10149-A, last order 31 March 2028). Whether the 10 µF
  GRM31CR71E106KA12L and the GRM31C5C1H683JA01L are on its list has to be looked up by hand; both have a second source.
- **A badge for the parts cost**, once a complete BOM with prices exists. The badge of the bare board's price is kept by
  hand together with the paragraph on the cost.
- **The blog post:** its links into `hardware/osw` broke with the move to two folders; the owner may rework it as a whole
  at the end, so they are no constraint.
- **A classic linear version** stays an idea: one line in the README, no folder (M7 of z21).
- **The three GitHub issues** stay open until the first board is measured (z20).

## Owner's own tasks

- **Measuring the first coils,** once the cores are there: 4 turns of 1 mm wire on a T106-17 against the computation
  ([winding guide](hardware/WINDING.md#try-the-numbers-on-one-coil-first)), with the calibrated meter in the lab. Then the
  coils of the first board. When the values fit, photographs of the wound cores, for the winding guide and the blog post:
  so that everyone sees exactly how they are wound. The readings go into `sim/toroids` as measurements beside those of
  QRP Labs and DK3BA.
- Ordering: JLCPCB places the band relays, so the relay K901 (G6K-2P-Y DC5) is left to buy, and for the stages of 80 and
  40 m later two G6K-2F-Y DC5. X301 is the CTS 525L25010ITR; two Würth samples each of 830410004801 and 830410011101 were
  requested on 8 December. Keep the procurement lists
  ([25 W](hardware/osw-25w/PROCUREMENT.md), [5 W](hardware/osw-5w/PROCUREMENT.md)) up to date.
- **Ordering now** what the [list of the 25 W board](hardware/osw-25w/PROCUREMENT.md#order-now) names: the cores and the
  wire for the first coil, the T106-17 first of all, the parts that lie on the 1:1 print, and the ICs that are scarce.
  From Würth the few parts that the samples do not cover, the four standoffs 970170321 and the two terminals
  691214110002 among them. The rest comes with the board.
- Display module: check its pins 10–14 and that it runs on 3.3 V at pin 1; measure the first one against its drawing.
- Front plate, flat: over the display, whose glass lies 22.65 mm above the board; a shaft extension with a knob for the
  encoder, a plunger with a cap for each button; a sound hole for the internal microphone MK1001 at x ≈ 28.5 mm, just
  above the board.
- Envelope stage measurement ([README of the board](hardware/osw-25w/README.md#open-points), On the board, point 7): check
  in the lab which oscilloscope is there (bandwidth, channels, FFT) and whether there is a load resistor of about 4 Ω
  (≥ 50 W) or an electronic load. Then we settle the method and the test firmware.
