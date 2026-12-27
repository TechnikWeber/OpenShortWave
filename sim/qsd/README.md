# Receive detector: noise figure and image

The Tayloe detector with its difference amplifiers (sheets *Band-pass* and *Receiver*), the same on v0.2 (5 W) and
v0.3 (25 W). KL7NA raised three points in issues 2 and 3: the difference amplifiers load the four sampling capacitors
unequally, which can spoil the image rejection; lower resistors at their inputs would give a better noise figure; and
an OPA1612 could replace the LT6231. `qsd.py` computes all three.

```sh
.venv/bin/python sim/qsd/qsd.py      # a few seconds; results.json goes to results/
```

## Results

- **The receiver is less sensitive than assumed.** With the resistors of the board, 4.7 kΩ and 470 kΩ, the noise
  figure at the antenna comes out at 24–27 dB instead of the ≈ 20 dB of the review of 6 December 2026.
- **Eight resistors decide it.** The same circuit with 470 Ω and 47 kΩ (R403–R410, and C413/C414 150 pF instead of
  15 pF for the same bandwidth) gains 10 dB, on the same pads. A buffer or another op-amp gains nothing there: the
  4.7 kΩ make the noise. An instrumentation amplifier, every capacitor at the input of an op-amp, gains 15 dB, but
  needs more op-amps and a new layout of this corner.
- **The image does not depend on the unequal load** in this model. I and Q are loaded alike, so ideal parts give no
  image worth mentioning. The tolerances make it: the 5 % of the four capacitors and the edges of the switch. The
  firmware's I/Q correction takes it down to about −62 to −65 dB.
- **The OPA1612 does as well as the LT6231**, 1.5 dB behind it with 4.7 kΩ and 0.3 dB with 470 Ω.

| Noise figure at the antenna, LT6231 | 80 m | 40 m | 20 m | 10 m |
|---|---|---|---|---|
| **4.7 kΩ / 470 kΩ, the board** | 23.6 dB | 24.0 dB | 25.1 dB | 27.1 dB |
| 1 kΩ / 100 kΩ | 16.5 dB | 16.9 dB | 18.0 dB | 19.9 dB |
| **470 Ω / 47 kΩ** | 13.7 dB | 14.1 dB | 15.1 dB | 16.9 dB |
| 4.7 kΩ with a buffer at each inverting input | 23.5 dB | 23.9 dB | 25.0 dB | 27.0 dB |
| Instrumentation amplifier | 9.1 dB | 9.6 dB | 10.4 dB | 12.0 dB |

What it costs on the air, against the external noise of ITU-R P.372 and with a good antenna (a short antenna picks up
less noise, so there the receiver counts more):

| Sensitivity lost | 20 m, quiet rural | 20 m, residential | 10 m, quiet rural | 10 m, rural | 10 m, residential |
|---|---|---|---|---|---|
| **4.7 kΩ / 470 kΩ, the board** | 2.3 dB | 0.1 dB | 8.5 dB | 2.9 dB | 1.2 dB |
| **470 Ω / 47 kΩ** | 0.3 dB | 0.0 dB | 1.9 dB | 0.4 dB | 0.1 dB |

| Image, 100 boards, median / worst 5 % | 20 m as built | 20 m corrected | 10 m as built | 10 m corrected |
|---|---|---|---|---|
| 4.7 kΩ / 470 kΩ, the board | −42 / −35 dB | −64 / −57 dB | −29 / −21 dB | −62 / −53 dB |
| 470 Ω / 47 kΩ | −42 / −34 dB | −65 / −58 dB | −30 / −21 dB | −64 / −54 dB |
| 4.7 kΩ with a buffer at each inverting input | −42 / −35 dB | −64 / −57 dB | −29 / −21 dB | −61 / −52 dB |

*Corrected:* gain and phase set at 12 kHz beside the LO, the image then taken at 9 and 15 kHz.

## Why it is less sensitive than assumed

The earlier estimate, and the full scale in [sim/filters](../filters/README.md#level-during-the-self-calibration), gave
every capacitor 0.9 times the open-circuit voltage of the source. That holds behind a plain 50 Ω source. Behind the
band-pass its last capacitor shorts the harmonics of the LO, which the switch sends back into the source, and the
detector shows about 36 Ω instead of a high impedance: a capacitor gets 0.41 V per volt of EMF, and 0.26–0.39 V with
1 ns of overlap between the switches. Two independent calculations agree on it (`check()`: within 2 %).

The same factor moves the level that drives the codec to full scale: −26 to −30 dBm at the antenna with the board's
resistors, not the −36 dBm the firmware's S-meter starts from (`RX_DBM_FS` in `firmware/osw/src/app/rx.h`). Until it is
calibrated (`rx smcal`) the S-meter would read 6–10 dB too low. The self-calibration through the tap has that much more
headroom than sim/filters computed.

## Model

| What | Value | Source |
|---|---|---|
| Band-pass | values and inductor Q as in `sim/bands.py` and `sim/filters`; relay contact 10 nH | sim/filters |
| Switch SN74CBT3253C | 5 Ω, four quarters of an LO period with 1 ns of overlap | typical; overlap: assumption |
| Sampling capacitors | 33 nF, ±5 % | sheet Receiver |
| Resistors | ±1 % | |
| Edges of the four quarters | ±0.5 ns each | assumption |
| LT6231 | 1.1 nV/√Hz, 1.0 pA/√Hz with equal resistances at both inputs | data sheet |
| OPA1612 | 1.1 nV/√Hz, 1.7 pA/√Hz | TI SBOS450C |

The steady state is exact: each quarter and each overlap is a linear system. The noise of everything before the
amplifier follows from the impedance between two opposite capacitors (Nyquist).

**Left out:** the bandwidth and slewing of the op-amps, the charge the switch injects, the codec's noise. KL7NA went
from about 20 dB of image rejection to 50–60 dB on real boards by adding the buffers; this model does not show that,
so what makes the difference there may be among the effects left out. The overlap counts most on 10 m: with 0, 1 and
2 ns the board's noise figure is 22.9, 27.1 and 29.7 dB there. Both need a measurement on the first board:
`rx iqcal` shows the image before and after the correction.
