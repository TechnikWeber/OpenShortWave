# Firmware

Firmware for the RP2350 (Raspberry Pi Pico 2).

| Folder | What | Status |
|---|---|---|
| [osw/](osw/) | the transceiver firmware of OSW, for the 25 W and the 5 W board: operation, tests, calibration and diagnosis in one firmware, a console and CAT over USB, the transmit protection, a simulator on the PC | receive and transmit paths implemented and tested in simulation. Full board tests are pending |
| [si5351-quicktest/](si5351-quicktest/) | bench test of the Si5351 phase path: I²C clock, update behaviour, phase accuracy and the IMD of the measured phase | run on the bench on 18–20 December 2026 with two modules ([reports](../measurements/)); to be repeated on the assembled board |

The firmware supports SSB (USB/LSB), CW, AM and FM on receive and transmit, plus synchronous AM reception.
FT8, FT4, WSPR beaconing and SSTV run on the radio. USB audio and CAT support computer-based operation.

The [firmware milestones](osw/README.md) distinguish simulator tests from bench measurements.
See the [roadmap](../docs/05-roadmap.md) for the remaining hardware work.

Licence: [MIT](../LICENSE). Code from GPL projects is not taken over.
