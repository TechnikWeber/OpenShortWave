# Next session

Handover of 4 December 2026, late evening. Everything is merged into `main` and pushed; work continues on `main`.

## State

- Dev board v0.1 is drafted for 80, 40, 20 and 10 m with an on-board relay bank: per band a class E network, a
  7th-order low-pass and a band-pass, each behind a G6K-2 (twelve relays plus K901), driven by a ULN2803A at the
  TCA9555. 11 m is received through the 10 m filters; transmitting there is locked by JP203 and the firmware.
- v0.1 is fitted for 20 m and 10 m (`FITTED` in design.py); 80 m and 40 m are placed and marked DNP.
- All toroids stand on the board (`osw:L_Toroid_T37_Vertical`, `_T50_Vertical`, `_T68_Vertical`,
  `osw:T_Toroid_FT37_Coupler_Vertical`), both winding pads under the core.
- PCB 225 × 120 mm, placed, **not routed**. ERC clean, DRC without errors (250 silkscreen warnings, 499 unconnected
  items), parity 0, netlist equal to design.py. Drain pads within 22.3 mm, limiter 142 mm from the PA. Net class
  PA_HV 0.6 / 0.6 mm.
- Every 3D model is in the repository: `hardware/lib/kicad-3dmodels` (copies of the KiCad 10.0.8 models),
  `hardware/lib/osw.3dshapes` (toroids from toroid3d.py, fuse and TCXO from parts3d.py, Würth STEP files of the BNC
  jack, encoder, screw terminal, DC jack, SMA socket and shield frame). `render3d.py` draws both 3D images.
- Computed today: coupling around the low-pass (sim/filters, fig3: budget ≈ 1 pF, the relays take ≈ 0.35 pF, outer
  toroids |k| < 0.015), K901 leakage (7–8 dB below the tap on 20 m, 1.5–2 dB on 10 m, linear), heat and SWR limits
  of the class E stage (sim/pa/thermal.py, fig8).
- Documents, README, docs/01 and docs/de/01 and the blog post (update of 4 December) describe this state.

## Decided by the owner on 4 December

- Fit 10 m on v0.1. Relays, no solder-bridge pads for single-band builds. One relay per low-pass.
- No heat sink. Firmware limits (requirements for the firmware, nothing implemented yet):
  - **E3a, voltage:** drain peak ≤ 54 V. V_ENV,max = 11 V × 54 V / simulated drain peak at 11 V for the measured
    SWR (worst phase, table in sim/pa/README.md): full power up to SWR 2.0 (80 m), 1.82 (20 m), 1.39 (10 m),
    1.27 (40 m); above SWR 3 about 1 W and a warning.
  - **E3b, heat:** stage loss P_dc − P_out ≤ 1.5 W on average (0.5 W per BS170); P_dc from U702 and VENV_SENSE,
    P_out from FWD − REF. U803 at the transistors is the backstop.
- Standing toroids, 3D models in the repository, merge into main.

## Next

1. **The owner routes the board** in KiCad (LAYOUT.md has the order and the nine critical spots). Once the owner
   has edited the board, the KiCad files are the source: never run gen.py, redraw.py or board.py with `--force`
   again (they refuse without it). Then I review the routed board: DRC, parity, the critical spots, the drain
   copper (≤ 40 mm²), the coupling around the low-pass bank.
2. **Schematic review:** nobody has checked the values yet (hardware/README.md, open points).
3. **Winding guide** for all toroids (wire, turns, mounting with neutral-cure silicone), promised before the
   first build.
4. **Firmware:** the limits E3a and E3b go into the transmitter firmware with the self-calibration.

## Owner's own tasks

- Si5351 quick test on the bench ([firmware/si5351-quicktest](firmware/si5351-quicktest/)), once there is
  hardware.
- Routing (above).

## Answered earlier: 13.8 V supply

- The board takes 9–16 V, and 13.8 V is the best input. The envelope buck makes V_ENV from the input, so V_ENV
  stays a little below it: the full 11 V need about 12 V or more at the input. At 13.8 V the 5 V regulator
  dissipates up to 1.3 W (LAYOUT.md spot 8).
- More power: no. The firmware caps V_ENV at 11 V whatever the input. More power is the job of the 25 W PA module.
