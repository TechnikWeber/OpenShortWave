# Next

What is open, in the order in which it is done. What is finished, with its reasons, decisions and measurements, is in
[HISTORY.md](HISTORY.md); z8, P1 and so on name its items. A point that is done leaves this file: its result goes into
the document it belongs to, the story of it into HISTORY.md.

## Next session: Sunday, 3 January 2027

- [ ] **Cutting JP203 alone unlocks transmitting on 11 m** (the owner, 29 December 2026; decided, nothing of it is
  written yet). Until now the setting `tx11` is needed as well (`set tx11 1`); it goes. With JP203 cut the radio then
  transmits on the CB channels 1 to 80, with JP203 closed, as delivered, on none; it receives on all of them either way.
  One firmware, so both boards; neither board changes, their schematics speak of the jumper only.
  - **Firmware:** the reason `TXR_11M_SETTING` in `txg_check` (`txguard.c`), the lock on the display (`gk_band_locked`
    in `gui.c`) and the setting itself (`cmds.c`). Its byte in the settings stays, reserved: fields are only appended
    (`settings.h`).
  - **The lock kept safe:** the setting was the second safety as well. After it a single reading of the port expander
    decides (`inputs_read` in `hk.c`, every 10 ms). So JP203 counts as cut only after several readings in a row, and as
    closed at once.
  - **What shows it:** the help of `sim jp203`, the tests `knob` and `txguard`, the pictures of the settings screen,
    where `tx11` stands (`ui_tour.py`, then the copies in the blog post), and the documents that name the setting:
    firmware/osw/README.md, docs/01 and docs/04, README and BUILD-OPTIONS of both boards, `sim/bands.py`, `sim/filters`
    and `sim/pa`. `git grep -n -i "tx11\|JP203"` finds them.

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
  board](hardware/osw-5w/PROCUREMENT.md#the-order-list), each for one board. The owner builds one 25 W board; the same
  list in German, with the files for the dealers and for JLCPCB, lies outside the repository, in the folder
  `OpenShortWave-Bestellung` next to it.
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
- [x] **Five proposals and two wishes of the owner** (28 December 2026, z31): 25 W up to 29.7 MHz by the firmware, wider
  copper at the drain bumps, a test of the soldering of the GaN stages, an air coil in place of the scarce T106-17, second
  sources in the parts lists; J903 of the 5 W board on the bottom, the internal microphone of both boards not fitted. The
  transistors and drivers of 80 and 40 m stay unfitted in the first build of the 25 W board.
- [x] **Plain mounting holes, and no loudspeaker at first** (28 December 2026, z32): both boards lie flat in the case
  and are screwed down from above, the 25 W board with three more holes and 5 mm wider, the 5 W board with one more; the
  loudspeaker amplifier stays out until the first board has shown that it works.
- [x] **The accessory port not fitted on the 5 W board either, and one board to build** (28 December 2026, z33): the
  order list is for one 25 W board now, with its shipping limits, and the air coil L1131 needs no meter.
- [x] **Labels on both boards** (28 December 2026, z34): the areas, the band at every coil, the nets at the test points.

## The list of 29 December 2026

- [x] **Both boards released as v0.3** (z35), so that everyone has the BOM and the files for JLCPCB that belong
  together.
- [x] **A first draft of the case** for a 3D printer for both boards (z36): [hardware/CASE.md](hardware/CASE.md), with
  the files, the pictures and the 3D view ([25 W](https://technikweber.github.io/OpenShortWave/3d/?case),
  [5 W](https://technikweber.github.io/OpenShortWave/3d/?board=5w&case)). Neither board needed a change for it.
- [x] **The owner's word on the draft** (z37): the look, the colours and the texts stay, bottom and lid in one piece
  with the halves as an option, a hole each for BOOTSEL and the internal microphone, flat rubber feet.
- [x] **The documents tidied up and the releases v0.3.1 with the case** (z37): a short main page, the rest behind links
  ([all documents](docs/README.md), [all pictures](docs/06-pictures.md), [all calculations](sim/README.md)).
- [x] **Every screen of the radio on the main page,** with an animation, the 3D view tidied up (Full or Light, the case
  and its halves, every screen), both output stages in the drawing of the transmitter (z38).
- [x] **The blog post written anew** (z38): the complete radio and the links at the top, then the project day by day
  ([the post](https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/), in German).
- [x] **The encoder moved, a larger knob, sunk into the lid** (z39): the encoder in the middle between the display and
  the first button, the terminal of the loudspeaker behind or beside the display, on both boards; a raised knob in two
  heights with a lid of its own as an option.
- [x] **Both boards released as v0.4** (z40), with the case that fits them; the case of the releases v0.3.1 fits only
  the boards v0.3. Three more ground vias on the 25 W board.
- [ ] **The first print:** a button and the knob first, then the lid and the bottom
  ([what it has to show](hardware/CASE.md#what-is-open)); the material and the loudspeakers Visaton K 64 WP (25 W) and
  K 50 WP (5 W) are proposals until then.
- [x] **The calibration follows the antenna, CB channels on the knob, the knob at rest while the display is touched**
  (z42): written and tried in the simulator, both boards.
- [x] **CB channels 41 to 80 under the lock of 1 to 40, the power into a mismatch held at the power set** (z43): both
  boards, computed from channel 41 on and tried in the simulator.

## Before ordering the 25 W board

- [ ] The owner's own review of the board in KiCad, along the
  [walk through the board](hardware/osw-25w/REVIEW.md#a-walk-through-the-board-in-kicad); after it the board is closed.
- [ ] The reviews by others, with the [paper for them](hardware/osw-25w/REVIEW.md); every answer goes point by point to
  the owner. Offered and not decided: the paper as a German PDF for the local clubs, outside the repository.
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
  `fab.py --docs` once more. To look at again: RF OUT and 50Ω, which made room for the hole H9 (z24), and the GitHub
  line at the front edge, which made room for H13 (z32), and the labels of the areas and bands (z34).
- [ ] **A change after the release** `osw-25w-v0.4` (29 December 2026, z40), out of the reviews or the fine placement of
  the texts: the board gets a new version (the title block of the schematic and of the board, the silkscreen;
  `boards.py` finds a place that still names the old one), its tag when the owner asks, and `fab.py` writes the files
  for JLCPCB anew, also those in the owner's folder. The order goes out with the files of the last release. JLCPCB
  makes five boards at least and assembles two of them at least.

## Before ordering the 5 W board

The owner builds the 25 W board only (28 December 2026); this one is kept up all the same, and nobody has built it yet.
Before somebody orders it: the review, the prints of the footprints and the first display module as
[above](#before-ordering-the-25-w-board), besides:

- [ ] The owner's own review of the changes of v0.3 in KiCad: the half bridge, the parts behind U802, H9 beside the
  jack, H10 between the jacks at the front ([LAYOUT.md](hardware/osw-5w/LAYOUT.md#v03-28-december-2026)).
- [ ] The texts of the silkscreen placed finely, together with the owner, then `render3d.py`, `layers.py` and
  `fab.py --docs` once more.
- [ ] A change after the release `osw-5w-v0.4` (29 December 2026, z40) makes a new version, as with the 25 W board.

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
- [ ] **The PA stage before its heat sink goes on** (25 W board): `cal stage` per fitted band into a dummy load, at most
  1.9 V at the drain, with a thermal camera over the transistor if there is one. It tells an open joint or a short of
  the EPC2052 and its driver from a fault behind them ([order of the
  parts](hardware/README.md#the-parts-soldered-by-hand), step 8).
- [ ] **Transmitter:** into a dummy load at rising power; the PWM word's latency, `si_lat` and `env_lead` (`tx cfg`)
  against the opposite sideband and the IMD through the tap; core 1's stack while transmitting (estimated 2072 of 4096);
  then every routine of `cal` per band.
- [ ] **The calibration that follows the antenna** (z42): two tones into 75 and 100 Ω with the calibration from 50 Ω,
  first with `set follow 0`, then after some speech with `set follow 1`. While somebody speaks `cal follow` should say
  `left_db` −30 or lower: what the tap brings besides the own signal, how clean the receiver hears it, is the one thing
  the simulator cannot tell.
- [ ] **What stayed out:** once the board works, the loudspeaker amplifier (ten parts), the internal microphone (two) if
  it is wanted, and the accessory port (15) with the antenna tuner
  ([build options](hardware/osw-25w/BUILD-OPTIONS.md#options)).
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

- [ ] **The power into a mismatch, to be cleared up in more detail** (the owner, 29 December 2026). For the moment the
  firmware holds the power towards the antenna at the power set
  ([how](firmware/osw/README.md#the-power-towards-the-antenna), z43). Open:
  - **Which power is meant.** Now it is the forward power. What stays in the antenna is that less the reflected power,
    11 % less at SWR 2.
  - **Whether V_ENV may rise** into an antenna that takes less than 50 Ω. Now it does not, and into SWR 2 the 25 W
    board then gives 11 to 25 W, the 5 W board 2.3 to 5 W. The drain, the heat and the supply would have to allow it.
  - **How right FWD is** on the real board. In the model of the coupler the angle of an SWR of 2 moves it by ±1.6 %,
    that is 3 % of the power; the parts of the coupler and its calibration (`cal pwr`, per band, into 50 Ω) come on
    top. To be measured with a wattmeter at 25, 50 and 100 Ω.
  - **The first word** into an antenna not known yet goes out with up to 1.9 times the power for some milliseconds. A
    transmission that begins with less V_ENV would avoid that, but its first word would be softer.
  - **With the antenna tuner:** the coupler then sees the input of the tuner.
- [ ] **The SWR trip on the first board:** does loud speech into SWR 2 set it off? In the simulator it did at some
  angles (z42). Since the power is held it no longer does, except for a few first words into an antenna not known yet,
  on 80 and 40 m at the worst angle (z43); the next transmission begins with less. So the check of every sample stays
  as it is. A proposal in case the board needs it stands in z43.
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
- **The case and what goes under it:** how the box of the antenna tuner or of a PA joins the case from below. The floor
  has an opening for the ribbon of the accessory port, to be cut out, whose plug ends about 4 mm below it
  ([hardware/CASE.md](hardware/CASE.md#what-is-where)).
- **TCXO phase noise:** IQD gives maximum values only; typical values or a plot are requested from Würth (8 December
  2026). If the part is clearly worse, another 3.2 × 2.5 mm TCXO fits the same pads (candidates: HISTORY.md, Next, item
  4). At the maximum of −135 dBc/Hz at 1 kHz it has no great consequences.
- **FreeDV,** if it comes: as a build variant of its own, since codec2 is under the LGPL 2.1, so that the normal firmware
  keeps to permissive licences (the owner's decision of 28 December 2026; what it needs: z16 in HISTORY.md).
- **Murata** discontinues a part of its GRM series (notice D10149-A, last order 31 March 2028). Whether the 10 µF
  GRM31CR71E106KA12L and the GRM31C5C1H683JA01L are on its list has to be looked up by hand; both have a second source.
- **A badge for the parts cost**, once a complete BOM with prices exists. The badge of the bare board's price is kept by
  hand together with the paragraph on the cost.
- **Ideas,** offered on 29 December 2026 and not decided: a table of what is computed against what is measured, which
  fills line by line with the first board, with photographs; the simulator live on the display of the 3D model; a short
  English version of the blog post.
- **A classic linear version** stays an idea: one line in the README, no folder (M7 of z21).
- **The three GitHub issues** stay open until the first board is measured (z20).

## Owner's own tasks

- **Measuring the first coils,** once the cores are there: 3 turns of 1.0 mm wire on a T106-6, which is L1121 of the
  25 W board, against the computation ([winding guide](hardware/WINDING.md#try-the-numbers-on-one-coil-first)), with the
  calibrated meter in the lab. Then the coils of the first board. When the values fit, photographs of the wound cores,
  for the winding guide and the blog post: so that everyone sees exactly how they are wound. The readings go into
  `sim/toroids` as measurements beside those of QRP Labs and DK3BA.
- Ordering: JLCPCB places the band relays, so the relay K901 (G6K-2P-Y DC5) is left to buy, and for the stages of 80 and
  40 m later two G6K-2F-Y DC5. X301 is the CTS 525L25010ITR; two Würth samples each of 830410004801 and 830410011101 were
  requested on 8 December. Keep the procurement lists
  ([25 W](hardware/osw-25w/PROCUREMENT.md), [5 W](hardware/osw-5w/PROCUREMENT.md)) up to date.
- **Ordering now** what the [list of the 25 W board](hardware/osw-25w/PROCUREMENT.md#order-now) names: the cores and the
  wire for the first coil, the parts that lie on the 1:1 print, and the ICs that are scarce. The T106-17 is no longer
  needed: [three turns of wire](hardware/WINDING.md#l1131-without-the-t106-17) take its place. From Würth the few parts
  that the samples do not cover, the four standoffs 970170321 and the terminal 691214110002 among them. The rest comes
  with the board.
- Display module: check its pins 10–14 and that it runs on 3.3 V at pin 1; measure the first one against its drawing.
- The [printed case](hardware/CASE.md): print the small parts first and try their play. It has the holes for the
  internal microphone MK1001 already, should that be fitted later.
- Envelope stage measurement ([README of the board](hardware/osw-25w/README.md#open-points), On the board, point 7): check
  in the lab which oscilloscope is there (bandwidth, channels, FFT) and whether there is a load resistor of about 4 Ω
  (≥ 50 W) or an electronic load. Then we settle the method and the test firmware.
