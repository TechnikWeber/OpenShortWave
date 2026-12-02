# Firmware

Firmware for the RP2350 (Raspberry Pi Pico 2).

| Folder | What | Status |
|---|---|---|
| [si5351-quicktest/](si5351-quicktest/) | bench test of the Si5351 phase path: I²C clock, update behaviour, phase accuracy and the IMD of the measured phase | written and tested on the PC; first hardware run pending |

The transceiver firmware starts with the development board v0.1: receiver DSP, the polar transmitter (Si5351
updates timed by the PIO, envelope PWM, predistortion), self-test and calibration, front panel, and USB audio and
CAT (see the [roadmap](../README.md#roadmap)).

Licence: [MIT](../LICENSE). Code from GPL projects is not taken over.
