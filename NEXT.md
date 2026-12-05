# Next session

Handover of 5 December 2026. Everything is committed to `main` and pushed; work continues on `main`.

## State

- Dev board v0.1 is drafted for 80, 40, 20 and 10 m with an on-board relay bank: per band a class E network, a
  7th-order low-pass and a band-pass, each behind a G6K-2 (twelve relays plus K901), driven by a ULN2803A at the
  TCA9555. 11 m is received through the 10 m filters; transmitting there is locked by JP203 and the firmware.
- v0.1 is fitted for 20 m and 10 m (`FITTED` in design.py); 80 m and 40 m are placed and marked DNP.
- New on 5 December (hardware/README.md, "Front and accessory port"):
  - display header J1005 (1 × 14, pin order of the red SPI TFT modules; SPI0 on GP18/GP19, D/C GP5, backlight
    GP1 through Q1001; R209–R211 33 Ω at the Pico). Pins 10–14 are prepared for the modules with capacitive touch
    (FT6336 on I²C at 0x38): CTP_SCL/CTP_SDA to I2C1 through R1025/R1026 (100 Ω, not fitted), CTP_RST on LCD_RST,
    CTP_INT open (polled), SD_CS held high by R1027. No GPIO needed; modules without touch or with resistive touch
    still work as displays;
  - loudspeaker amplifier U1002 (LM4871, class AB, BTL, ≈ 0.6 W into 8 Ω), fed through the break contact of the
    headphone jack J1004; terminal J1006 DNP;
  - internal electret MK1001 on the break contact of the microphone jack J1002 (SJ1-3524N), DNP;
  - front rails +5VF and +3V3F: U105 (L78M05) and U106 (AP7361C) DNP, JP102 open. On the first board the display
    and the loudspeaker are therefore dead; for them fit U106 and close JP102 (or fit U105 instead of JP102);
  - accessory port at the rear edge: RCA jack J902 (keying, BSS138 open drain, ≤ 50 V / 0.2 A) and the 4-pin
    WR-TBL J903 (GND, SDA, SCL, +5 V) behind the TCA4307 U901, TVS D904, polyfuse F901 (≤ 50 mA);
  - TX_SRC, TR and ENC_SW moved to U203 P15–P17; R206/R207 10 kΩ against its 100 kΩ pull-ups. Every Pico GPIO
    is now in use;
  - part numbers: Würth first, the standard part as Manufacturer 2/MPN 2. Every other part names a standard part,
    except the generic resistors and capacitors without a Würth part (62 parts), which carry no MPN, and X301.
- New generator pieces: `symbols.py` (LM4871, TCA4307, +5VF, +3V3F in osw.kicad_sym), footprints and simple 3D
  models of the RCA jack and the 4-pin terminal (`footprints.py`, `parts3d.py`).
- PCB 225 × 120 mm, 383 footprints, placed, **not routed**. ERC clean, DRC without errors (314 silkscreen
  warnings, 499 unconnected items), parity clean, netlist equal to design.py (228 nets). Limiter 142 mm from the
  PA.
- README, hardware/README.md, LAYOUT.md, docs/01 and docs/de/01 and the blog post (update of 5 December)
  describe this state.

## Decided by the owner on 5 December

- Display header 1 × 14 in the pin order of the red lcdwiki modules.
- R206/R207 10 kΩ.
- Front supply: JP102 from +5V (or the buck); U105 and U106 DNP for the first test.
- Accessory port: RCA for keying, 4-pin WR-TBL with I²C behind a TCA4307, ESD protection and +5 V through a
  polyfuse, at the rear edge.
- Internal electret (DNP) on the switching contact of an SJ1-3524N.
- Part numbers: Würth = Manufacturer/MPN with the standard part as Manufacturer 2/MPN 2; other parts carry the
  standard part as Manufacturer/MPN. Generic resistors and capacitors without a Würth part carry no MPN (the parts
  rule in CLAUDE.md stays): they are chosen when ordering, from LCSC for an assembly at JLCPCB, or for the first
  board from the owner's stock.
- Touch: the display header is prepared for the modules with capacitive touch on I²C (the owner found a 2.8″ one).
- Encoder: a shaft extension, or a printed case lowered at the encoder. Fine as it is.
- Schematic review by an expert: later, before or after the routing (the owner decides).

## Next

1. **X301 first:** the owner decides its size (3.2 × 2.5 mm as now, or a smaller footprint for the Würth part),
   see item 4. Until then the synthesizer area is best routed last.
2. **The owner routes the board** in KiCad (LAYOUT.md has the order, the nine critical spots and the notes on the
   display lines, the loudspeaker and the accessory port). Once the owner has edited the board, the KiCad files
   are the source: never run gen.py, redraw.py or board.py with `--force` again (they refuse without it). Then I
   review the routed board: DRC, parity, the critical spots, the drain copper (≤ 40 mm²), the coupling around the
   low-pass bank, the display lines.
3. **Schematic review** by an expert, before or after the routing.
4. **X301, the candidates (5 December):** wanted 25 MHz, clipped sine, ±0.5 ppm, 3.3 V.
   - **Würth (IQD):** IQD belongs to the Würth Elektronik eiSos group. Its new IQXT-601 (2.5 × 2.0 mm) and
     IQXT-602 (2.0 × 1.6 mm), November 2026, carry Würth order numbers: clipped sine, 10–55 MHz, 1.71–3.63 V,
     ≤ 2 mA, ±0.5 ppm over −40…+85 °C. The 25 MHz part found is **Würth 830410004801**, an IQXT-602: 25.0 MHz,
     ±1.5 ppm at 25 °C, ±0.5 ppm over temperature (its datasheet at Farnell, seen only in search excerpts). The
     IQXT-601 has several Würth numbers (830410002001, 830410002401, 830410002501 = IQD LFTCXO100020/24/25);
     which one is 25 MHz was not found. Check the frequency, the outline and pin 1 in the datasheet. Würth itself
     has 3.2 × 2.5 mm crystals, but no TCXO in that size. Either part needs a new footprint before routing;
     2.0 × 1.6 mm is hard to solder by hand.
   - **IQD:** IQXT-220, 3.2 × 2.5 mm, clipped sine, 10–40 MHz, 3.3 V, ±0.28–1 ppm. Fits the footprint, but the
     distributors only list 40 MHz (LFTCXO075801); a 25 MHz part number was not found.
   - **Generic: TAITIEN TXEAADSANF-25.000000** (LCSC C7371779, out of stock there on 5 December; DigiKey had
     stock): 3.2 × 2.5 mm, clipped sine ≥ 0.8 Vpp, 2.8–3.3 V, ≤ 1.5 mA, ±0.5 ppm over −30…+85 °C, pins 1 Vcon,
     2 GND, 3 out, 4 VDD (TAITIEN XO-0076). By TAITIEN's numbering guide (XO-0131) the fourth letter A means
     ±5 ppm pulling: it is a VCTCXO, and pin 1 must sit at ≈ 1.5 V (control range 0.5–2.5 V, input ≥ 500 kΩ).
     The board has only R306 (to VDD) there: that needs a second resistor from pin 1 to ground (proposal R309).
     The TCXO version without Vcon (fourth letter T) was not found at ±0.5 ppm; TXETCLSANF-25.000000 is ±2 ppm.
   - Also seen, all 3.2 × 2.5 mm: CTS 525L25010ITR (clipped sine, ±1 ppm in one listing), Jauch
     O 25,0-JT33-B-K-3,3-LF (clipped sine, ±2 ppm), ECS-TXO-3225 (CMOS, ±2.5 ppm: then R307 = 680 Ω,
     R308 = 330 Ω).
5. **Check before ordering:** the second sources of Würth capacitors that were built from the makers' codes
   (CL21B334KBFNNNE, GRM3195C2A221JA01D, GRM3195C2A331JA01D); the footprints drawn from datasheets at 1:1,
   including the RCA jack (both holes on its axis carry the signal: check the part).
6. **Winding guide** for all toroids (wire, turns, mounting with neutral-cure silicone), promised before the
   first build.
7. **Firmware** (requirements, nothing implemented yet):
   - limits E3a and E3b (below) with the self-calibration;
   - display over SPI0 (ILI9341/ST7789, soft reset), backlight PWM on GP1 (low = on);
   - loudspeaker: the audio PWM (GP20) reaches it through the break contact of the headphone jack; cap the
     volume if U101 or U105 runs too hot;
   - PA keying: TR (U203 P16) first, drive only after the external PA has switched, key off after the drive;
   - accessory port: our own I²C format for band data and the PA status (to be defined with the PA25);
   - U203 has no interrupt line: poll the buttons and the encoder push;
   - touch, once a capacitive module is fitted: FT6336 at 0x38 on I2C1, polled about 30 times a second together
     with U203; ignore touches while transmitting; with the module on the bus, I2C1 may need 100 kHz.
8. **CLAUDE.md, one proposal to the owner (ask first):** 3D models: it says they come from the container's
   `/usr/share/kicad/3dmodels`, but the `kicad/kicad:10.0.8` image has no 3D models. They come from the host's
   KiCad 10.0.8 (Fedora package kicad-packages3d), as hardware/lib/kicad-3dmodels/README.md now says. (The other
   proposal, on the parts rule, is answered: the rule stays.)

## Owner's own tasks

- Si5351 quick test on the bench ([firmware/si5351-quicktest](firmware/si5351-quicktest/)), once there is
  hardware.
- X301: choose the size and the part (Next, item 4).
- Routing (above).
- Display module: check its pins 10–14 and that it runs on 3.3 V at pin 1.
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
- **U101 with JP102 closed (5 December):** U101 is linear; at 13.8 V every 0.1 A on +5V costs ≈ 0.9 W. With the
  front on JP102 it carries ≈ 2.0 W (display dimmed, room volume), ≈ 2.8 W (bright display, loud speech; the limit
  for 4 cm² of copper) or ≈ 4.6 W (steady tone or noise at full volume: thermal shutdown, the radio restarts).
  U105 makes the same heat in its own package, and an overheated U105 only darkens the front.
- **Other PAs on the accessory port (5 December):** the keying (contact to ground on an RCA jack) suits most
  amplifiers; older tube amplifiers with a high or negative keying voltage or a large relay current need a relay
  in between. The band data on I²C is our own format: other amplifiers use RF sensing, a manual band switch, or
  need an adapter for Yaesu BCD, Icom band voltage or Elecraft serial data, which could sit on the I²C terminal.
