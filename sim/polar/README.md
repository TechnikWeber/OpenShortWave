# Polar SSB simulation

Simulates a polar SSB transmitter (Kahn EER) in the complex baseband and measures two-tone IMD, adjacent-channel
power with a speech-like signal and with real voice, spurs, and the error inside the own channel.
Results and assessment: [docs/02-polar-simulation.md](../../docs/02-polar-simulation.md).

## Files

| File | Contents |
|---|---|
| `polarsim.py` | model: test signals, phase paths (ideal, Si5351, QSE + limiter), envelope path (ideal, DAC, PWM + LC), PA, metrics |
| `test_polarsim.py` | validation against limiting cases and the closed-form result for the delay |
| `study.py` | all experiments; writes figures, `results.json` and `summary.md` to `results/` |

## Running

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py              # validation, about 1 s
.venv/bin/python sim/polar/study.py --quick              # quick check, about 1 min
.venv/bin/python sim/polar/study.py                      # full run, a few minutes
.venv/bin/python sim/polar/study.py --voice talk.m4a     # plus a voice recording (needs ffmpeg)
.venv/bin/python sim/polar/study.py --scenarios          # only the scenarios, the rest from results.json
.venv/bin/python sim/polar/study.py --replot             # only redraw figures and summary
```

Tested with Python 3.15, numpy 2.5 and matplotlib 3.11; CI runs Python 3.12.

## The model in short

- All signals are periodic (two-tone: 10 ms, speech-like noise and voice segments: 250 ms), and linear filters act in
  the frequency domain. Every run gives the exact steady state, and the two-tone products fall exactly on FFT lines
  (no window, no leakage).
- Simulation rate 6.144 MHz. Every rate used (Si5351 updates, DAC, PWM) divides it.
- Results are averaged over 8 positions of the signal against the sample grids (power mean), because the position
  of the envelope nulls relative to the update grid affects the result strongly.
- Si5351: frequency constant per update interval, so the phase is piecewise linear. Optional: PLL low-pass (type 2),
  timing jitter, frequency resolution, null-synchronous update instants.
- QSE path: codec DAC (interpolation filter as in the PCM5102A) → image and carrier errors → ideal limiter.
- Envelope: center-aligned or trailing-edge PWM with noise shaping, synchronous buck, Butterworth LC low-pass, delay
  compensation.
- PA: y = u · (g(V)·e^{jθ(V)} + feedthrough) with AM-AM, AM-PM and drive feedthrough, optionally with predistortion
  from a calibrated model with a given error.
- Voice: the recording is cut into 250 ms segments, and only 300–2700 Hz on the upper side is kept (USB). All
  segments share one scale, so the loudest peak is PEP. Results are long-term averages over all segments.
  Recordings are not part of the repository.

Licence: MIT (see the file headers and [LICENSE](../../LICENSE)).
