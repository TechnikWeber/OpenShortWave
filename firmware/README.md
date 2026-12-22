# Firmware

Firmware for the RP2350 (Raspberry Pi Pico 2).

| Folder | What | Status |
|---|---|---|
| [si5351-quicktest/](si5351-quicktest/) | bench test of the Si5351 phase path: I²C clock, update behaviour, phase accuracy and the IMD of the measured phase | run on the bench on 18–20 December 2026 with two modules ([reports](../measurements/)); to be repeated on the assembled board |

The transceiver firmware starts with the first board, OSW v0.3: receiver DSP, the polar transmitter (Si5351
updates timed by the PIO, envelope PWM, predistortion), self-test and calibration, the display with touch, the audio
from the codec DAC, the clock of the front supply, and USB audio and CAT (see the [roadmap](../README.md#roadmap)).

Licence: [MIT](../LICENSE). Code from GPL projects is not taken over.
