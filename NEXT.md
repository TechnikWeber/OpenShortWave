# Next session

Handover of 5 December 2026. Everything is committed to `main` and pushed; work continues on `main`.

## State

- Dev board v0.1 is drafted for 80, 40, 20 and 10 m with an on-board relay bank: per band a class E network, a
  7th-order low-pass and a band-pass, each behind a G6K-2 (twelve relays plus K901), driven by a ULN2803A at the
  TCA9555. 11 m is received through the 10 m filters; transmitting there is locked by JP203 and the firmware.
- v0.1 is fitted for 20 m and 10 m (`FITTED` in design.py); 80 m and 40 m are placed and marked DNP.
- New on 5 December (hardware/README.md, "Front and accessory port"):
  - display header J1005 (1 × 14, pin order of the red SPI TFT modules; SPI0 on GP18/GP19, D/C GP5, backlight
    GP1 through Q1001; R209–R211 33 Ω at the Pico);
  - loudspeaker amplifier U1002 (LM4871, class AB, BTL, ≈ 0.6 W into 8 Ω), fed through the break contact of the
    headphone jack J1004; terminal J1006 DNP;
  - internal electret MK1001 on the break contact of the microphone jack J1002 (SJ1-3524N), DNP;
  - front rails +5VF and +3V3F: U105 (L78M05) and U106 (AP7361C) DNP, JP102 open. On the first board the display
    and the loudspeaker are therefore dead; for them fit U106 and close JP102 (or fit U105 instead of JP102);
  - accessory port at the rear edge: RCA jack J902 (keying, BSS138 open drain, ≤ 50 V / 0.2 A) and the 4-pin
    WR-TBL J903 (GND, SDA, SCL, +5 V) behind the TCA4307 U901, TVS D904, polyfuse F901 (≤ 50 mA);
  - TX_SRC, TR and ENC_SW moved to U203 P15–P17; R206/R207 10 kΩ against its 100 kΩ pull-ups. Every Pico GPIO
    is now in use;
  - every part carries an MPN (Würth first, the standard part as Manufacturer 2/MPN 2; elsewhere the standard
    part). Only X301 has none.
- New generator pieces: `symbols.py` (LM4871, TCA4307, +5VF, +3V3F in osw.kicad_sym), footprints and simple 3D
  models of the RCA jack and the 4-pin terminal (`footprints.py`, `parts3d.py`).
- PCB 225 × 120 mm, 380 footprints, placed, **not routed**. ERC clean, DRC without errors (320 silkscreen
  warnings, 499 unconnected items), parity clean, netlist equal to design.py (225 nets). Limiter 142 mm from the
  PA.
- README, hardware/README.md, LAYOUT.md, docs/01 and docs/de/01 and the blog post (update of 5 December)
  describe this state.

## Decided by the owner on 5 December

- Display header 1 × 14 in the pin order of the red lcdwiki modules. No touch for now.
- R206/R207 10 kΩ.
- Front supply: JP102 from +5V (or the buck); U105 and U106 DNP for the first test.
- Accessory port: RCA for keying, 4-pin WR-TBL with I²C behind a TCA4307, ESD protection and +5 V through a
  polyfuse, at the rear edge.
- Internal electret (DNP) on the switching contact of an SJ1-3524N.
- MPNs for all parts: Würth = Manufacturer/MPN with the standard part as Manufacturer 2/MPN 2; other parts carry
  the standard part as Manufacturer/MPN.
- Encoder: a shaft extension, or a printed case lowered at the encoder. Fine as it is.
- Schematic review by an expert: later, before or after the routing (the owner decides).

## Next

1. **The owner routes the board** in KiCad (LAYOUT.md has the order, the nine critical spots and the notes on the
   display lines, the loudspeaker and the accessory port). Once the owner has edited the board, the KiCad files
   are the source: never run gen.py, redraw.py or board.py with `--force` again (they refuse without it). Then I
   review the routed board: DRC, parity, the critical spots, the drain copper (≤ 40 mm²), the coupling around the
   low-pass bank, the display lines.
2. **Schematic review** by an expert, before or after the routing.
3. **X301:** choose the TCXO. A CMOS (HCMOS) part such as the ECS-TXO-3225 needs R307 = 680 Ω and R308 = 330 Ω
   (note on the Synthesizer sheet).
4. **Check before ordering:** the capacitor MPNs that were built from the makers' codes (C1812C334J5GACTU, the
   Kemet 200 V C0G codes C1206C…2GACTU, CL21B334KBFNNNE, the E24 values of GRM3195C2A); the footprints drawn from
   datasheets at 1:1, including the RCA jack (both holes on its axis carry the signal: check the part).
5. **Winding guide** for all toroids (wire, turns, mounting with neutral-cure silicone), promised before the
   first build.
6. **Firmware** (requirements, nothing implemented yet):
   - limits E3a and E3b (below) with the self-calibration;
   - display over SPI0 (ILI9341/ST7789, soft reset), backlight PWM on GP1 (low = on);
   - loudspeaker: the audio PWM (GP20) reaches it through the break contact of the headphone jack; cap the
     volume if U101 or U105 runs too hot;
   - PA keying: TR (U203 P16) first, drive only after the external PA has switched, key off after the drive;
   - accessory port: our own I²C format for band data and the PA status (to be defined with the PA25);
   - U203 has no interrupt line: poll the buttons and the encoder push.
7. **CLAUDE.md, two proposals to the owner (ask first):**
   - parts rule: it still says that generic passives stay without an MPN; since 5 December every part carries one;
   - 3D models: it says they come from the container's `/usr/share/kicad/3dmodels`, but the `kicad/kicad:10.0.8`
     image has no 3D models. They come from the host's KiCad 10.0.8 (Fedora package kicad-packages3d), as
     hardware/lib/kicad-3dmodels/README.md now says.

## Owner's own tasks

- Si5351 quick test on the bench ([firmware/si5351-quicktest](firmware/si5351-quicktest/)), once there is
  hardware.
- Routing (above).
- Encoder shaft extension or a lowered case.

## Firmware limits decided on 4 December

- **E3a, voltage:** drain peak ≤ 54 V. V_ENV,max = 11 V × 54 V / simulated drain peak at 11 V for the measured
  SWR (worst phase, table in sim/pa/README.md): full power up to SWR 2.0 (80 m), 1.82 (20 m), 1.39 (10 m),
  1.27 (40 m); above SWR 3 about 1 W and a warning.
- **E3b, heat:** stage loss P_dc − P_out ≤ 1.5 W on average (0.5 W per BS170); P_dc from U702 and VENV_SENSE,
  P_out from FWD − REF. U803 at the transistors is the backstop.

## Answered earlier

- **13.8 V supply:** the board takes 9–16 V, and 13.8 V is the best input. The envelope buck makes V_ENV from the
  input, so the full 11 V need about 12 V or more at the input. At 13.8 V the 5 V regulator dissipates up to
  1.3 W (LAYOUT.md spot 8). More power: no; the firmware caps V_ENV at 11 V. More power is the job of the PA25.
- **Other PAs on the accessory port (5 December):** the keying (contact to ground on an RCA jack) suits most
  amplifiers; older tube amplifiers with a high or negative keying voltage or a large relay current need a relay
  in between. The band data on I²C is our own format: other amplifiers use RF sensing, a manual band switch, or
  need an adapter for Yaesu BCD, Icom band voltage or Elecraft serial data, which could sit on the I²C terminal.
