# Roadmap

What comes next, and what is done. The tasks in detail, in their order, are in [NEXT.md](../NEXT.md); what was decided
and why is in [HISTORY.md](../HISTORY.md).

## Next

- [ ] The 25 W board: expert review, first build (transmitting on 20 m and 11+10 m first)
- [ ] Envelope stage on the bench: into a load of about 4 Ω (≥ 50 W) first, then the two-tone test with the PA
- [ ] Tune all four bands on the first board
- [ ] Receiver on the board: the DSP's load on core 1, SSB reception
- [ ] Transmitter on the board: PA measurements, the self-calibration
- [ ] Firmware: everything that so far ran on the simulated board tried on the real one
- [ ] v1.0: test builders, the case printed and tried, battery module, antenna tuner
- [ ] Later: a core module others can build on

## Done

- [x] Research: existing projects, licences, architecture options
- [x] Architecture v1 and decision log
- [x] Polar simulation: model, validation, scenarios, real voice
- [x] Transmitter principle decided: polar with the hybrid option (2 December 2026)
- [x] Si5351 quick test: firmware, analysis and report written and tested on the PC
      ([firmware/si5351-quicktest](../firmware/si5351-quicktest/)); release 0.1.0 with a
      [web flasher](https://technikweber.github.io/OpenShortWave/flash/)
- [x] Si5351 quick test on the bench: I²C clock, update behaviour, phase accuracy on all four bands
      (18–20 December 2026, [measurements](../measurements/)); to be repeated on the assembled board
- [x] Development board v0.1, schematic draft: receiver, polar transmitter and the hybrid option on one testable
      board, with separable sections and test points (decided 3 December 2026 instead of a breadboard prototype);
      ERC clean ([hardware/](../hardware/))
- [x] Development board v0.1: class E stage and envelope filter simulated ([sim/pa](../sim/pa/)), PCB prepared:
      stack-up, rules, placement and a [layout guide](../hardware/osw-25w/LAYOUT.md)
- [x] Development board v0.1 for 80, 40, 20 and 10 m: a relay-switched bank instead of plug-in band modules, every
      band simulated (4 December 2026); fitted for 20 and 10 m first
- [x] Standing toroids, board 225 × 120 mm, all 3D models in the repository; coupling around the filters and the
      heat in the PA computed, firmware limits for SWR and heat, no heat sink (4 December 2026)
- [x] Development board v0.1: display header, loudspeaker amplifier, front supply option and an accessory port
      for an external PA, part numbers, TCXO (5 December 2026); the display header prepared for capacitive and
      resistive touch, a table of the build options
- [x] Review before routing: pins, power-up states and the envelope stage, two faults fixed; PWM resolution
      corrected to ≈ 195 steps; remote operation over USB, the Pico 2 W as an experiment (5 December 2026)
- [x] Review of the whole repository: calibration level, Si5351 bus pull-ups, the 5 V regulator while transmitting,
      battery numbers, the Si5351 frequency plan for 10 m (6 December 2026)
- [x] Antenna tuner as a third module of the stack: concept, values in binary steps, stress at 25 W and the supply
      from the accessory port computed ([sim/tuner](../sim/tuner/), 8 December 2026)
- [x] OSW v0.2, the product board: every part fitted, no hybrid path, the audio from the codec DAC, a front buck
      clocked between the bands, the socket for a 4″ display (10 December 2026)
- [x] OSW v0.2: floor plan for the 4″ display, placed and checked: line lengths, heights under the display, the
      bending of the board under the touch (10 December 2026)
- [x] OSW v0.2: routed, ground stitching, DRC and layout check clean, fabrication files (15 December 2026)
- [x] OSW v0.2: the routing reviewed by hand, the vias out of the pads, the Gerbers ready to order and the four
      layers as pictures (15 December 2026)
- [x] The 25 W board, OSW v0.3: decided in 36 numbered points, every stage, the converter, the heat path and the
      firmware limits computed, the board placed (21–22 December 2026); v0.2 archived as the release `osw-v0.2`, not
      built
- [x] The 25 W board: routed, ground stitching, DRC and layout check clean, the PA computed with the inductances of its
      copper, the four layers as pictures (23 December 2026)
- [x] Firmware, milestone M0: console and CAT over USB, the transmit protection as tested logic, freely
      assignable buttons with PTT, settings in flash, a simulator on the PC and a test program
      ([firmware/osw](../firmware/osw/), 23 December 2026)
- [x] Firmware, milestones M1 to M3 and part of M4, written and tested on a simulated board: the display,
      the receiver with its DSP, the USB sound card, transmitting behind the protection, the calibrations through the
      coupler's tap, the guided self-test, voice memories, memory channels, the CW decoder and SAM; a front panel and
      a workshop in the browser ([firmware/osw](../firmware/osw/), 24 December 2026)
- [x] Firmware, FT8 and FT4 without a PC, with the QSO sequence and the log, a WSPR beacon and an antenna analyser,
      written and tested on a simulated board ([firmware/osw](../firmware/osw/README.md#ft8-in-the-radio),
      24 December 2026)
- [x] One firmware for the 25 W and the 5 W board, each with its own computed limits, found by a board ID; the display,
      the codec and the clocks start with the 13.8 V ([firmware/osw](../firmware/osw/README.md#two-boards),
      27 December 2026)
- [x] One repository for both boards, with one set of scripts that writes the shared circuits once; the CI checks both
      ([hardware](../hardware/README.md), 28 December 2026)
- [x] The 5 W board, OSW v0.3: a new revision without the faults of v0.2, with the receiver, the converter and the drive
      delay of the 25 W board, routed and checked ([what changed](../hardware/osw-5w/README.md#what-changed-from-v02),
      28 December 2026)
- [x] Firmware, SSTV in the radio: pictures received, painted on the touch screen, kept and sent, in five modes, written
      and tested on a simulated board ([firmware/osw](../firmware/osw/README.md#sstv-in-the-radio), 28 December 2026)
- [x] A case for a 3D printer for each of the two boards, a first draft, not printed yet, in one piece or in halves
      ([hardware/CASE.md](../hardware/CASE.md), 29 December 2026)
- [x] Both boards released as v0.3.1, with the parts list and the positions for an order with assembly at JLCPCB and
      with the case ([releases](../hardware/README.md#releases), 29 December 2026)
- [x] Both boards released as v0.4, the encoder in the middle between the display and the first button, a larger knob
      sunk into the lid of the case ([releases](../hardware/README.md#releases), 29 December 2026)
- [x] Firmware: the calibration follows the antenna while somebody speaks
      ([how](../firmware/osw/README.md#the-calibration-follows-the-antenna)), the power towards an antenna that is not
      50 Ω stays at the power set ([how](../firmware/osw/README.md#the-power-towards-the-antenna)), CB channels on the
      knob on 11 m, the knob at rest while the display is touched
      ([the controls](../firmware/osw/README.md#the-controls), 29 December 2026)
