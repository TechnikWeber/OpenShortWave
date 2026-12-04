# Band filters of dev board v0.1

The board covers 80, 40, 20 and 10 m with a fixed, relay-switched filter bank; 11 m is received through the 10 m
filters. This simulation checks the filters with the component values of the schematic
([`sim/bands.py`](../bands.py), sheets *Low-pass* and *Band-pass* in [hardware/](../../hardware/)):

- **Transmit:** K901 → band relay → 7th-order Chebyshev low-pass (0.1 dB ripple) → band relay → coupler, between
  50 Ω.
- **Receive:** antenna → the same low-pass → K901 → band relay → band-pass (series LC, then shunt LC) → band relay →
  Tayloe detector, taken as 50 Ω.

```sh
.venv/bin/python sim/filters/filters.py      # about a second; figures and results.json go to results/
```

## Model

Two-port (ABCD) cascade of the real parts, not of ideal elements:

| Part | Model | Source |
|---|---|---|
| Relay contact with its pads | 10 nH in series | assumption |
| C0G capacitor | its capacitance plus 1.2 nH (1206) or 1.0 nH (0805) for the part and its via | assumption |
| Toroid of the low-pass | Q 150 (T37-6) or 120 (T50-2), 2 pF winding capacitance | assumption |
| SMD inductor of the band-pass | Q and self-resonance from the Würth datasheets (WE-RFI, WE-KI), minimum values | datasheets |

What the model does not have: coupling on the board. A filter's stopband on a real board ends where signal finds a
way around it, through the copper between its input and output, through a relay from one contact to the other, or
through a shared ground return. With 70–110 dB in the simulated stopband, that coupling and not the filter decides
the harmonics; [hardware/LAYOUT.md](../../hardware/LAYOUT.md) has the rules that keep it small.

## Low-pass of each band (transmit)

![Transmission of the four low-pass filters, with the harmonics of each band](results/fig1_tx_lowpass.png)

| Band | Cut-off | C1, C3 | L2, L4 | Loss in the band | 2nd harmonic | 3rd harmonic | 4th and 5th |
|---|---|---|---|---|---|---|---|
| 80 m | 4.45 MHz | 820 pF, 1.5 nF | 2.6 µH, 2.8 µH (T50-2, 23 and 24 turns) | 0.23–0.33 dB | 40.5–46.8 dB | 69.8–75.4 dB | ≥ 89 dB |
| 40 m | 8.1 MHz | 470 pF, 820 pF | 1.39 µH, 1.54 µH (T37-6, 22 and 23 turns) | 0.28–0.32 dB | 48.0–50.2 dB | 77.2–79.1 dB | ≥ 97 dB |
| 20 m | 17 MHz | 220 pF, 390 pF | 0.67 µH, 0.74 µH (T37-6, 15 and 16 turns) | 0.22–0.26 dB | 45.3–47.3 dB | 75.8–77.6 dB | ≥ 97 dB |
| 10 m | 33 MHz | 110 pF, 200 pF | 0.34 µH, 0.38 µH (T37-6, 11 turns each) | 0.23–0.27 dB | 48.4–53.2 dB | 81.0–85.9 dB | ≥ 106 dB |

The ranges run from the lower to the upper band edge. The class E network in front of the low-pass already
suppresses the harmonics by 25–35 dB, so the simulated stage gives the second harmonic at the antenna 70 dB or more
below the carrier on every band ([sim/pa](../pa/README.md)). The limit for spurious emissions is 50 dB below the
carrier at 5 W (ITU Radio Regulations, Appendix 3); the project aims at 60 dB.

80 m uses mix 2 (T50-2): at 3.5 MHz the flux in a T37 would be too high, and mix 2 has the better Q there. The other
bands use mix 6 on T37 cores.

## Receive path: low-pass and band-pass

![Receive path of each band: low-pass, band-pass, relays](results/fig2_rx_filters.png)

| Band | Band-pass (series L / C, shunt L / C) | Loss in the band | Tayloe response at 3f | at 5f | Medium wave (1 MHz) |
|---|---|---|---|---|---|
| 80 m | 8.2 µH / 220 pF, 820 nH / 2.2 nF | 1.31–1.38 dB | ≥ 105 dB | ≥ 152 dB | 36.9 dB |
| 40 m | 4.7 µH / 100 pF, 470 nH / 1 nF | 1.41–1.44 dB | ≥ 115 dB | ≥ 168 dB | 49.0 dB |
| 20 m | 2.2 µH / 56 pF, 220 nH / 560 pF | 1.27–1.28 dB | ≥ 112 dB | ≥ 165 dB | 60.4 dB |
| 10 m | 1 µH / 33 pF, 100 nH / 330 pF | 0.86–1.02 dB | ≥ 119 dB | ≥ 184 dB | 71.7 dB |

- A Tayloe detector also mixes at the odd harmonics of its LO: it hears 3f and 5f. The low-pass in front of the
  band-pass takes care of that; the band-pass is broad and only has to clean up below the band.
- 11 m (26.965–27.405 MHz) passes the 10 m filters with 0.84 dB loss. Transmitting there is locked (JP203 and a
  firmware setting, [hardware/README.md](../../hardware/README.md)).
- FM broadcast (87.5–108 MHz) arrives at the 10 m detector 124 dB or more down.
- The weakest point is medium wave on 80 m (37 dB). The detector's own response there is weak, and a strong local
  medium-wave transmitter is the case to test on the bench.

## Harmonics that land in other bands

| Band | Harmonics in amateur bands | Others worth a look |
|---|---|---|
| 80 m | 2f → 40 m, 4f → 20 m, 5f → 17 m | |
| 40 m | 2f → 20 m, 3f → 15 m, 4f → 10 m | |
| 20 m | 2f → 10 m | |
| 10 m | 5f → 2 m | 3f → FM broadcast, 4f → air band (112–118.8 MHz): the low-pass gives ≥ 106 dB there |

The receiver has its own set: the envelope buck switches at 384 kHz, and its harmonics fall into 20 m (37th:
14.208 MHz), 10 m (73rd–77th) and 11 m (71st: 27.264 MHz), not into 80 or 40 m. The detector's LO runs at 4f, so on
80 m its LO sits at 14–15.2 MHz in the 20 m band and on 40 m at 28–28.8 MHz in the 10 m band; it stays on the board
behind the detector and the filters, and the layout keeps it there.
