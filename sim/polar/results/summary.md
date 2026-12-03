# Polar simulation: results

Written by `sim/polar/study.py` on 2026-12-03 09:14.
dBc = relative to one of the two tones (dB below PEP = dBc − 6).

## Scenarios

| | Scenario | IMD3 | IMD5 | IMD7 | IMD9–13 | IMD3, worst position | Opposite sideband | Strongest line outside the channel | Lines > 20 kHz away | Speech-like: adjacent channel lower / upper | Speech-like: in-channel error |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | -29.6 | -33.6 | -34.8 | -35.2 | -28.0 | -120.1 | -29.6 | -49.1 | -34.8 / -31.7 | -25.9 |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | -34.4 | -35.8 | -37.1 | -36.8 | -30.3 | -113.9 | -34.3 | -49.5 | -39.3 / -38.6 | -35.5 |
| S3 | OSW polar: Si5351 16 kS/s, null-synchronous | -43.3 | -45.4 | -46.6 | -47.7 | -43.2 | -90.1 | -43.3 | -49.4 | -46.2 / -43.9 | -40.2 |
| S3b | as S3, but 8 kS/s (I²C within 400 kHz) | -34.1 | -36.3 | -38.0 | -39.1 | -34.1 | -96.5 | -34.1 | -51.2 | -32.8 / -31.4 | -29.7 |
| S4 | OSW hybrid: QSE phase path, well calibrated | -51.4 | -57.2 | -60.5 | -63.3 | -51.1 | -56.0 | -51.4 | -56.1 | -52.2 / -50.7 | -45.9 |
| S4b | OSW hybrid, roughly calibrated | -43.9 | -50.1 | -53.8 | -57.3 | -43.7 | -46.0 | -43.9 | -56.1 | -42.7 / -42.3 | -37.6 |

## Real voice recording

6.8 s recording, 17 active segments of 0.25 s, PAPR 16.4 dB (speech-like noise model: 8.9 dB). Long-term average over all segments.

| | Scenario | Adjacent channel lower / upper [dB] | Second channel lower / upper [dB] | In-channel error [dB] |
|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | -36.7 / -43.8 | -49.6 / -53.1 | -21.0 |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | -41.6 / -46.9 | -48.9 / -53.2 | -34.4 |
| S3 | OSW polar: Si5351 16 kS/s, null-synchronous | -42.6 / -47.7 | -50.4 / -55.1 | -34.7 |
| S3b | as S3, but 8 kS/s (I²C within 400 kHz) | -38.0 / -44.2 | -44.2 / -48.3 | -33.4 |
| S4 | OSW hybrid: QSE phase path, well calibrated | -42.9 / -47.6 | -51.6 / -54.0 | -34.8 |
| S4b | OSW hybrid, roughly calibrated | -40.2 / -46.5 | -51.2 / -53.6 | -31.4 |

## Phase path (ideal envelope and PA)

| kS/s | Standard: envelope |x| | + envelope projected on the actual phase | + null-synchronous updates |
|---|---|---|---|
| 4.8 | -20.2 dBc / -13.6 dB | -22.4 dBc / -19.1 dB | -28.6 dBc / -15.9 dB |
| 6 | -23.9 dBc / -22.0 dB | -26.3 dBc / -25.5 dB | -32.4 dBc / -23.9 dB |
| 8 | -30.6 dBc / -29.9 dB | -33.9 dBc / -32.2 dB | -37.5 dBc / -31.8 dB |
| 9.6 | -32.0 dBc / -34.4 dB | -34.5 dBc / -35.9 dB | -40.8 dBc / -36.7 dB |
| 12 | -35.9 dBc / -39.5 dB | -38.5 dBc / -40.7 dB | -44.8 dBc / -41.9 dB |
| 16 | -42.5 dBc / -45.2 dB | -46.7 dBc / -46.0 dB | -50.0 dBc / -47.3 dB |
| 19.2 | -44.1 dBc / -48.8 dB | -46.8 dBc / -49.5 dB | -53.3 dBc / -50.4 dB |
| 24 | -48.1 dBc / -52.7 dB | -50.7 dBc / -53.3 dB | -57.4 dBc / -54.1 dB |
| 32 | -54.7 dBc / -57.2 dB | -59.5 dBc / -57.9 dB | -62.5 dBc / -58.8 dB |
| 48 | -60.2 dBc / -64.6 dB | -62.8 dBc / -65.0 dB | -69.7 dBc / -65.4 dB |

Values: two-tone IMD3 / speech-like adjacent channel.

QSE path, DAC 48 kHz: IMD3 -65.4 dBc, adjacent channel -78.2 dB  
QSE path, DAC 96 kHz: IMD3 -78.3 dBc, adjacent channel -92.5 dB  

## Envelope path

PWM 384 kHz, LC order 4 at 40 kHz: center-aligned -80.5 dBc, trailing-edge -52.9 dBc (IMD3).  
Load mismatch (Q of the LC filter × factor): ×0.5: -71.9 dBc, ×0.7: -96.0 dBc, ×1.0: -80.5 dBc, ×1.4: -77.4 dBc, ×2.0: -76.7 dBc

## Hybrid: PA output coupled back into the limiter input

Two-tone IMD3 in the worst loop phase; feedback at PEP relative to the limiter drive.

| Feedback | uncorrected | calibrated, model error 10 % | complete hybrid (S4) |
|---|---|---|---|
| -50 dB | -64.1 dBc | -75.8 dBc | -51.3 dBc |
| -40 dB | -55.0 dBc | -71.5 dBc | -51.0 dBc |
| -30 dB | -45.3 dBc | -64.1 dBc | -50.2 dBc |
| -25 dB | -40.3 dBc | -59.6 dBc | -49.3 dBc |
| -20 dB | -35.3 dBc | -55.0 dBc | -47.9 dBc |
| -15 dB | -30.3 dBc | -50.1 dBc | -45.6 dBc |
| -10 dB | -25.1 dBc | -45.0 dBc | -42.3 dBc |
| -6 dB | -20.7 dBc | -40.6 dBc | – |

Envelope delay of the coupling path, −20 dB: 0 ns -35.3 dBc, 100 ns -35.3 dBc.

## Estimated supply current (5 W PEP, 12 V)

| Signal | Mean output power | Linear (class AB) | Polar | Ratio |
|---|---|---|---|---|
| FT8 / CW (constant envelope) | 5.00 W | 0.91 A | 0.56 A | 1.6 |
| Two-tone | 2.50 W | 0.67 A | 0.30 A | 2.3 |
| Speech-like noise, unprocessed | 0.64 W | 0.46 A | 0.10 A | 4.7 |
| Real voice recording, unprocessed | 0.12 W | 0.31 A | 0.04 A | 7.5 |
