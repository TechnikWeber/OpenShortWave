# Firmware

Firmware for the RP2350 (Raspberry Pi Pico 2).

| Folder | What | Status |
|---|---|---|
| [osw/](osw/) | the transceiver firmware of OSW, for the 25 W and the 5 W board: operation, tests, calibration and diagnosis in one firmware, a console and CAT over USB, the transmit protection, a simulator on the PC | milestone M0 (23 December 2026): everything but the transmitter; runs on the bench Pico 2 with the Si5351 module |
| [si5351-quicktest/](si5351-quicktest/) | bench test of the Si5351 phase path: I²C clock, update behaviour, phase accuracy and the IMD of the measured phase | run on the bench on 18–20 December 2026 with two modules ([reports](../measurements/)); to be repeated on the assembled board |

The transceiver firmware grows with the board in milestones ([osw/README.md](osw/README.md)): M1 the receiver (codec,
I/Q DSP, display and touch, USB audio), M2 the polar transmitter (Si5351 updates timed by the PIO, envelope PWM,
predistortion) with its protection on the hardware, M3 version 1.0 with all calibrations, M4 FT8/FT4, CW decoder and
AM/FM in the radio (see the [roadmap](../docs/05-roadmap.md)).

Licence: [MIT](../LICENSE). Code from GPL projects is not taken over.
