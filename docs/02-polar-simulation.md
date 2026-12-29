# OpenShortWave — Polar simulation: how clean can a polar SSB transmitter be?

> As of 3 December 2026 · Status: **research** · Code: [sim/polar/](../sim/polar/) · Raw numbers: [summary.md](../sim/polar/results/summary.md)
> Decision taken on this basis on 2 December 2026: **a polar transmitter**, phase from the Si5351, the hybrid phase
> path as an assembly option on the same board. Since 10 December 2026 the product board OSW v0.2 leaves the hybrid
> parts out; the development board v0.1 (tag `devboard-v0.1`) keeps them.

## Summary

- **The model is checked against limiting cases and a closed-form result** (deviation ≤ 0.5 dB). A QMX-like
  scenario (12 kS/s, calibrated) gives −34.4 dBc; the QMX measures ≈ −34 dBc (−40 dB below PEP). The PA data are
  assumptions, so this is a plausibility check, not a confirmation by measurement.
- **The bottleneck is the phase path through the Si5351.** Every doubling of the update rate gains ≈ 12 dB.
  - With I²C inside the datasheet limit only ≈ 8 kS/s are possible, which gives ≈ −34 dBc.
  - With a 1 MHz I²C clock (outside the datasheet) 16–21 kS/s are possible.
  - The Si5351 path also produces images of the update rate 20–25 kHz from the signal at ≈ −50 dBc. No filter
    can remove them.
- **Two firmware methods of our own gain 7–9 dB without extra hardware:** the updates are placed around the
  envelope nulls, and the envelope is projected onto the phase the Si5351 actually runs. With speech-like noise
  the gain is only ≈ 2 dB. At 16 kS/s this gives **−43 dBc** (S3), about 9 dB better than the QMX class.
- **The hybrid removes the bottleneck.** It produces the phase with the codec DAC, a QSE and a limiter instead of
  the Si5351; the phase path alone then reaches −78 dBc. After that the PA and the I/Q balance limit: **−51 dBc**
  well calibrated (S4), −44 dBc roughly calibrated.
- **Without self-calibration polar is not clean.** The largest single error is the AM-PM of the PA:
  - 20° of AM-PM give −39 dBc uncorrected.
  - With a model that is right to ≈ 10 % it is −58 dBc.
- **Tolerances:**
  - Delay between envelope and phase ≤ 10 µs for −60 dBc.
  - I²C jitter ≤ 0.1–0.3 µs, so the updates must be timed by the PIO.
  - Center-aligned PWM, ≥ 384 kHz, LC low-pass of order 4.
  - Si5351 PLL bandwidth uncritical from 30 kHz.
- **Real voice changes the picture.** An unprocessed voice recording has a peak-to-average ratio of 16.4 dB
  (noise model: 8.9 dB) and spends almost half of the time more than 30 dB below PEP. There the residual drive
  feedthrough of the PA dominates: the well-calibrated variants (QMX class, OSW polar, hybrid) all end up at ≈ −42 dB
  adjacent-channel power. Without feedthrough the ranking returns: QMX class ≈ −45 dB, OSW polar ≈ −50 dB, hybrid
  ≈ −54 dB. Keeping the feedthrough small, in hardware and in the calibration, becomes a main task of the PA design.
- **Supply current while transmitting (estimate):** polar needs about 40 % less than linear with FT8, about a fifth
  with the speech-like noise model and less than a seventh with the real voice recording.
- **Feedback in the hybrid** (3 December 2026): PA output that couples back into the limiter input acts like an
  AM-PM proportional to the envelope. The complete hybrid tolerates −30 dB relative to the limiter drive (≈ 1 dB
  loss), which means ≥ 63 dB of isolation between the output and the limiter input at 5 W. The Si5351 path is ≈ 35 dB
  less sensitive.
- **Decision:** a polar transmitter with the Si5351 as the standard phase source and the hybrid parts (QSE, limiter,
  multiplexer) as an assembly option on the same board. Measurements decide whether the hybrid parts stay in the
  production board.

---

## 1. Question

1. Which intermodulation (IMD) can a polar SSB transmitter reach with the parts considered for OpenShortWave?
2. Which error source limits, and how sensitive is the result to tolerances?
3. Can open firmware beat the known limit (QMX ≈ −34 dBc)?
4. What follows for the architecture?

**Yardstick:**
- Two-tone test with 700 Hz and 1900 Hz. **dBc** = relative to one of the two tones; dB below PEP are 6 dB more.
- A **speech-like signal** in addition: band-limited noise 300–2700 Hz, peak = PEP. Measured is the power in the
  3 kHz adjacent channels relative to the wanted channel.
- A **real voice recording** (§4.8).
- Target from the research ([00](00-research-and-concept.md) §9): unwanted emissions at least 50 dB
  below the wanted signal.

## 2. Model

```
                    ┌── phase path ──────────────────────────────────────┐
                    │  ideal | Si5351: frequency updates over I²C        │
 SSB baseband x ───►│        | QSE: codec DAC → Tayloe exciter → limiter ├─► drive u (|u| = 1) ──┐
  (Pico, DSP)       └────────────────────────────────────────────────────┘                       ▼
                    ┌── envelope path ───────────────────────────────────┐                 ┌──────────────┐
                    │  DSP → PWM (center-aligned) → synchronous buck     ├─► supply V ─────►│ switching PA ├─► y
                    │        → LC low-pass → PA supply                   │                 │ AM-AM, AM-PM,│
                    └────────────────────────────────────────────────────┘                 │ feedthrough  │
                                                                                           └──────────────┘
```

The simulation runs in the complex baseband around the suppressed carrier. The carrier itself (14 MHz) does not have
to be simulated, because the output filter of the PA removes the harmonics.

| Block | What is modelled | Default |
|---|---|---|
| **Si5351 phase path** | For each update the firmware sets the frequency so that the phase reaches the target at the next update instant. Between updates the phase runs linearly. Optional: PLL low-pass, timing jitter, frequency resolution. | 12 kS/s, 0.5 Hz resolution |
| **QSE phase path** | Codec DAC outputs cos φ and sin φ, interpolation filter as in the PCM5102A, QSE with image and carrier errors, ideal limiter | DAC 96 kHz |
| **Envelope path** | PWM with noise shaping (RP2350, 150 MHz clock), synchronous buck, LC low-pass (Butterworth), delay compensation by the firmware | 384 kHz (≈ 195 steps, center-aligned), LC order 4, 40 kHz |
| **PA** | y = u · (g(V)·e^{jθ(V)} + feedthrough). AM-AM slightly curved, AM-PM mainly at low voltage (non-linear drain capacitance), feedthrough of the gate drive via C_rss | AM-PM 20°, feedthrough −40 dB, AM-AM 10 % |
| **Predistortion** | The firmware inverts a calibrated PA model. Its error is given as a percentage. | 10 % ("well calibrated") |
| **Delay calibration** | In the scenarios the simulation searches the best delay, as the self-calibration through the receiver would | |

**Two methods of our own** were designed and tried for the Si5351 path. Whether they already exist in the
literature has not been checked.
- **Projection of the envelope:** the firmware knows the phase the Si5351 *actually* runs between two updates
  (piecewise linear). Instead of |x| it outputs as envelope the part of x that points in this direction. The in-phase
  part of the error disappears.
- **Null-synchronous updates:** at every null of the envelope the phase jumps by up to 180°. The firmware sees the
  null in advance and places two updates symmetrically around it, so that the phase jump lies exactly in the middle
  of an update interval. In between the updates run as fast as the bus allows. The mean update rate drops slightly
  (≈ 5 %).
- A third method, **hole punching** (never let the envelope fall to zero), did not pay off: with a minimum envelope
  of 10 % the error inside the own channel is −20 dB, and the IMD improves by only 1–3 dB.

## 3. Validation

The check script [`test_polarsim.py`](../sim/polar/test_polarsim.py) compares the simulation with limiting cases
and a closed-form result. All checks pass:

| Check | Expected | Simulation |
|---|---|---|
| Ideal chain | output = input | error 5·10⁻¹⁵ |
| Delay τ between envelope and phase | IMD = 20·log(2π(Δf·τ)²) for all odd orders, derived from the kinks of the envelope at its nulls | 2 µs: −89.3 instead of −88.8 dBc; 5 µs: −73.1 instead of −72.9; 10 µs: −61.0 instead of −60.9 |
| Si5351 at 768 kS/s | approaches the ideal | −115 dBc |
| QSE path at 768 kS/s | approaches the ideal | −138 dBc |
| Si5351 hits the target phase at every update instant | exact | 1.5·10⁻¹⁴ rad |
| 0.5 Hz frequency steps of the Si5351 | irrelevant because of the closed loop | change < 0.01 dB |
| PWM + LC with a constant envelope | output = command | deviation 0.1 % |
| Predistortion with an exact model | removes the PA errors | −32.8 → −111.6 dBc |
| Signal from given coefficients (used for recordings) | identical to the built-in two-tone | difference 0 |

**Plausibility against a real radio:** at 12 kS/s (the rate of the QMX) and with an ideal envelope the simulation
gives −36 dBc. The QMX measures ≈ −34 dBc, so the model hits the order of magnitude. It also suggests that in the
QMX the phase path limits and not the PA. That is a conclusion from the model, not a measurement.

## 4. Results

### 4.1 The bottleneck is the phase path through the Si5351

![IMD3 and adjacent channel over the Si5351 update rate](../sim/polar/results/fig1_phase_path.png)

Envelope and PA are ideal here; only the error of the phase path is shown.

| Updates/s | Standard | + projection | + null-synchronous | Speech-like, adjacent channel: standard → null-synchronous |
|---|---|---|---|---|
| 8 k | −30.6 dBc | −33.9 dBc | −37.5 dBc | −29.9 → −31.8 dB |
| 12 k | −35.9 dBc | −38.5 dBc | −44.8 dBc | −39.5 → −41.9 dB |
| 16 k | −42.5 dBc | −46.7 dBc | −50.0 dBc | −45.2 → −47.3 dB |
| 24 k | −48.1 dBc | −50.7 dBc | −57.4 dBc | −52.7 → −54.1 dB |

- Every **doubling of the update rate gains ≈ 12 dB**. Between two updates the phase runs linearly, but the true
  phase jumps at every envelope null. The error grows with the square of the update interval.
- **12 kS/s give −36 dBc**, in line with the QMX (≈ −34 dBc measured).
- **Projection and null-synchronous updates** together gain 7–9 dB in the two-tone test, but only ≈ 2 dB with the
  speech-like signal. The two-tone envelope has ideal nulls. Speech has many shallow dips in which the phase turns
  fast, but not in a jump.
- Below ≈ 6 kS/s the phase path cannot represent a 2.7 kHz wide speech band at all (Nyquist).
- **QSE phase path:** −65 dBc with a 48 kHz DAC, −78 dBc with 96 kHz. The phase path is then no longer a bottleneck.

**Which update rate can the Si5351 do?** An update writes at least 3 data bytes plus address and register number,
so ≈ 47 I²C clocks:

| I²C clock | Time per update | Update rate |
|---|---|---|
| 400 kHz (datasheet limit) | ≈ 118 µs | ≈ 8 kS/s |
| 1 MHz (outside the datasheet, often run in practice, but not guaranteed) | ≈ 47 µs | ≈ 16–21 kS/s |

### 4.2 Delay between envelope and phase

![IMD over the delay](../sim/polar/results/fig2_delay.png)

- A delay τ produces products of **all odd orders with the same strength**: IMD = 20·log(2π(Δf·τ)²). These
  broadband splatters are typical for polar. In a linear transmitter the higher orders fall off quickly instead.
- −50 dBc need τ ≤ 19 µs, −60 dBc need τ ≤ 10 µs. Every doubling of the delay costs 12 dB.
- That is easy: the firmware shifts the envelope in 96 kHz steps (10.4 µs) or finer, and the self-calibration finds
  the best value.

### 4.3 Envelope path: PWM and LC filter

![Envelope path](../sim/polar/results/fig3_envelope.png)

- **With delay compensation the filter bandwidth hardly matters.** LC order 4: −57 dBc at 10 kHz cut-off, −80 dBc at
  40 kHz.
- **The cut-off frequency is a compromise** (fig. 3 right, strongest line more than 20 kHz from the signal):
  - Too low, and the distortion of the slow envelope reaches far out. At 5 kHz it is −52 dBc.
  - Too high, and the PWM residue gets through as a spur at ±384 kHz. LC order 2 at 40 kHz: −52 dBc.
  - LC order 4 at 30–40 kHz lies in between: −75 to −80 dBc.
- **Center-aligned PWM is a must.** Trailing-edge PWM reaches only −53 dBc, center-aligned −80 dBc. The RP2350 can do
  it ("phase-correct" mode).
- At 384 kHz the RP2350 PWM has ≈ 195 steps: center-aligned, its counter counts up and down (phase-correct mode),
  which halves the 391 steps of trailing-edge PWM. First-order noise shaping is enough: −80.5 dBc, as with 391
  steps (−80.7 dBc).
- If a bad SWR changes the PA load, the Q of the LC filter shifts. For a factor of 0.5 to 2 the result stays at
  −72 dBc or better. That is uncritical.

### 4.4 PA: AM-PM and feedthrough

![PA errors](../sim/polar/results/fig4_pa.png)

| PA error | uncorrected | model 25 % off | model 10 % off | exact model |
|---|---|---|---|---|
| AM-PM 10° | −44.7 dBc | −56.4 dBc | −63.6 dBc | −78 dBc |
| AM-PM 20° | −38.7 dBc | −50.6 dBc | −58.2 dBc | −78 dBc |
| AM-PM 40° | −32.7 dBc | −44.7 dBc | −52.5 dBc | −78 dBc |
| Feedthrough −40 dB | −47.3 dBc | | −64.5 dBc | |
| Feedthrough −30 dB | −37.4 dBc | | −55.0 dBc | |

- **AM-PM is the largest single error.** The drain capacitance of the MOSFETs depends on the voltage, so the phase
  of the PA turns when the supply drops.
- **Without self-calibration polar is not clean.** The radio has to measure amplitude and phase of its own output
  through its receiver and build the predistortion from that. A model that is right to ≈ 10 % is enough for −58 dBc.
- The real values of our PA are not known yet. Measuring them is the first hardware task (§6).

### 4.5 Si5351: PLL bandwidth and timing jitter

![Si5351](../sim/polar/results/fig5_si5351.png)

- **PLL bandwidth:** uncritical from ≈ 30 kHz. Between 30 and 50 kHz the PLL even smooths the corners of the phase
  curve and improves the result slightly. Below 20 kHz it hurts. The real value has to be measured; it is probably
  much higher.
- **Timing jitter of the updates:** the firmware does not know the actual update instants, so timing errors add up
  in the phase.
  - With the speech-like signal 0.3 µs of jitter cost less than 0.3 dB, 1 µs costs ≈ 2 dB, 3 µs ≈ 7 dB.
  - In the two-tone spectrum a noise pedestal around the tones shows up from 0.2 µs.
  - **The I²C transfers therefore belong in the PIO or to DMA with a timer,** not in a software interrupt. Timed by
    the PIO, ≈ 20 ns are realistic; S3 is computed that way. A faint pedestal around −60 dBc inside the own channel
    remains even then (fig. 6, S3).

### 4.6 Hybrid: the I/Q balance matters more

![Hybrid and I/Q balance](../sim/polar/results/fig8_hybrid_iq.png)

- In a linear transmitter an I/Q imbalance only creates an image in the opposite sideband. In the hybrid the limiter
  also turns it into **broadband distortion**, and the carrier leak acts the same way.
- For ≈ −55 dBc the hybrid needs **≥ 50 dB image rejection and ≤ −50 dB carrier leak**. The automatic I/Q
  calibration that was planned for the linear design delivers that. At 40 dB it stays at −46 dBc.
- Even with a perfect balance a line around ±45 kHz remains at −60 dBc with a 96 kHz DAC rate. It lies in the
  transition band of the DAC's interpolation filter (43–53 kHz). **With a 192 kHz DAC rate it drops to −77 dBc.** For
  the hybrid the codec DAC should therefore run at 192 kHz. The PCM5102A can, the WM8731 cannot (96 kHz at most).

### 4.7 Overall scenarios

All scenarios contain the assumed PA (AM-PM 20°, feedthrough −40 dB, AM-AM 10 %), the PWM envelope (384 kHz,
LC order 4 at 40 kHz) and a delay calibration.

| | Scenario | IMD3 | IMD5 | IMD9–13 | IMD3, worst position | strongest line > 20 kHz away | opposite sideband | speech-like: adjacent channel | speech-like: in-channel error |
|---|---|---|---|---|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | −29.6 | −33.6 | −35.2 | −28.0 | −49.1 | < −90 | −31.7 | −25.9 |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | −34.4 | −35.8 | −36.8 | −30.3 | −49.5 | < −90 | −38.7 | −35.7 |
| S3 | **OSW polar:** Si5351 16 kS/s, null-synchronous | **−43.3** | −45.4 | −47.7 | −43.2 | −49.4 | −90 | **−43.9** | −40.2 |
| S3b | as S3, but 8 kS/s (I²C within the datasheet) | −34.1 | −36.3 | −39.1 | −34.1 | −51.2 | < −90 | −31.4 | −29.7 |
| S4 | **OSW hybrid:** QSE phase path, well calibrated (I/Q 50 dB, PA model 10 %) | **−51.4** | −57.2 | −63.3 | −51.1 | −56.1 | −56.0 | **−50.7** | −45.9 |
| S4b | OSW hybrid, roughly calibrated (I/Q 40 dB, PA model 25 %) | −43.9 | −50.1 | −57.3 | −43.7 | −56.1 | −46.0 | −42.3 | −37.6 |

All values in dBc, averaged over 8 signal positions. "Adjacent channel" is the worse of the two sides. "In-channel
error" is the distortion inside the own 3 kHz channel (it only affects the own modulation). The Si5351 path has
practically no opposite sideband, because it produces the phase directly.

**Sampling images:** the strongest lines far from the signal come from the phase path itself on the Si5351 path.
They are images of the update rate (S2 around ±24 kHz, S3 around −20 kHz) at ≈ −50 dBc, which is ≈ −56 dB below PEP.
That meets the 50 dB target, but without much margin. The band filter cannot remove them; they are too close to the
signal. In the hybrid the corresponding lines lie around ±45 kHz at −56 dBc.

![Two-tone spectra](../sim/polar/results/fig6_spectra_twotone.png)

![Speech-like spectra](../sim/polar/results/fig7_spectra_speech.png)

- **S1 → S2:** calibrating the PA gains ≈ 5 dB in the two-tone test and ≈ 7 dB with the speech-like signal. After
  that, at 12 kS/s, the phase path limits.
- **S2 → S3:** null-synchronous updates and 16 kS/s gain another 9 dB (two-tone) or 5 dB (speech-like).
- **S3b** shows: with I²C inside the datasheet limit (≈ 8 kS/s) the Si5351 path stays at QMX level.
- **S4:** the hybrid falls off fastest outside the channel (fig. 7). It is the only one with an opposite sideband,
  because it runs through the QSE.
- **S4b:** roughly calibrated, the hybrid loses 8 dB and ends up at the level of S3.
- **The board's codec rate:** the PCM3060 on the dev board runs at 93.75 kS/s instead of 96 (docs/01 §4.3). A check
  on 6 December 2026 with a 20 ms signal period (93.75 kHz does not fit the 10 ms of the two-tone into whole
  samples): S4 −51.0 instead of −51.4 dBc, S4b −43.7 instead of −43.9 dBc; the QSE path alone −84.0 instead of
  −78.3 dBc, its adjacent channel −92.9 instead of −92.4 dB. Practically no difference for the hybrid.

### 4.8 Real voice

![Envelope statistics and spectra with a real voice recording](../sim/polar/results/fig9_voice.png)

A 6.8 s recording of unprocessed speech (no compression), cut into 0.25 s segments. 17 segments contain speech; pauses
are dropped. All segments share one scale, so the loudest peak is PEP and quieter words stay quieter. The table is the
long-term average over all segments, the way an averaging spectrum analyser shows it. The recording is not part of the
repository.

| | Scenario | adjacent channel lower / upper | second channel lower / upper | in-channel error |
|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | −36.7 / −43.8 | −49.6 / −53.1 | −21.0 |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | −41.6 / −46.9 | −48.9 / −53.2 | −34.4 |
| S3 | OSW polar: Si5351 16 kS/s, null-synchronous | −42.6 / −47.7 | −50.4 / −55.1 | −34.7 |
| S3b | as S3, but 8 kS/s | −38.0 / −44.2 | −44.2 / −48.3 | −33.4 |
| S4 | OSW hybrid, well calibrated | −42.9 / −47.6 | −51.6 / −54.0 | −34.8 |
| S4b | OSW hybrid, roughly calibrated | −40.2 / −46.5 | −51.2 / −53.6 | −31.4 |

All values in dB relative to the wanted channel.

- **Real speech is much quieter on average than the noise model:** 16.4 dB peak-to-average instead of 8.9 dB. Almost
  half of the time the envelope is more than 30 dB below PEP (fig. 9 left); for the noise model it is about 1 %.
- **That is where the drive feedthrough of the PA dominates.** It is a fixed fraction of the drive and does not follow
  the envelope. Relative to PEP it is −40 dB; relative to the mean power of quiet, unprocessed speech it is only
  −24 dB. A model error of 10 % leaves ≈ −44 dB, about the plateau on which S2, S3 and S4 end up.
- **Check:** the same runs (every third segment) with the feedthrough removed:

  | Lower adjacent channel | PA of the scenarios | without feedthrough | ideal PA |
  |---|---|---|---|
  | S2 (QMX class) | −41.5 dB | −45.5 dB | −45.2 dB |
  | S3 (OSW polar) | −43.3 dB | −50.5 dB | −50.1 dB |
  | S4 (OSW hybrid) | −44.0 dB | −54.0 dB | −54.7 dB |

  Without feedthrough the ranking of the two-tone test returns, and the PA's AM-PM is no longer the limit.
- The lower adjacent channel is ≈ 5 dB worse than the upper one: the feedthrough carries the spectrum of the phase
  signal, which spreads below the carrier.
- **Consequences:**
  - Keep the feedthrough small in hardware: MOSFETs with a low C_rss, a tidy gate-drive layout, possibly a gate drive
    that is reduced when the envelope is low.
  - Measure it precisely: at 0 V supply the PA output is pure feedthrough, and the receiver can measure it directly.
    A calibration better than 10 % is plausible but has to be shown (§6).
  - Speech processing (compression) raises the mean level and with it the distance to the feedthrough. SSB
    transmitters use it anyway for talk power.

### 4.9 Supply current (estimate, not a simulation)

5 W PEP at 12 V. Assumed:
- **Linear:** class AB, 55 % efficiency at PEP, 0.10 A quiescent current, 0.15 A driver.
- **Polar:** switching PA 85 %, envelope modulator 92 %, 0.35 W for the drive.

| Signal | mean output power | linear | polar | factor |
|---|---|---|---|---|
| FT8 / CW (constant envelope) | 5.0 W | 0.91 A | 0.56 A | 1.6 |
| Two-tone | 2.5 W | 0.67 A | 0.30 A | 2.3 |
| Speech-like noise, unprocessed (≈ 9 dB peak-to-average) | 0.64 W | 0.46 A | 0.10 A | 4.7 |
| Real voice recording, unprocessed (16.4 dB peak-to-average) | 0.12 W | 0.31 A | 0.04 A | 7.5 |

An example with a 50 Wh battery, ≈ 2.4 W receive power (≈ 0.2 A at 12 V, without the display and the loudspeaker)
and 20 % transmit time in SSB: linear ≈ 14 h, polar ≈ 19 h. (Corrected on 6 December 2026: the first estimate
assumed 1.5 W for receiving and gave 19 and 29 h.)

### 4.10 Hybrid: feedback from the PA into the limiter

![Feedback from the PA into the limiter input](../sim/polar/results/fig10_feedback.png)

In the hybrid a small signal from the QSE drives the limiter, and behind it come ≈ 40–50 dB of gain up to the
antenna. Output that couples back into the limiter input adds to the drive: z = r + k·y(t − d). The model solves this
loop over the whole period as a fixed point. k is the feedback at PEP relative to the limiter drive; its phase
includes the carrier phase of the loop.

| Feedback at PEP | uncorrected | calibrated, model error 10 % | complete hybrid (S4) |
|---|---|---|---|
| −50 dB | −64.1 dBc | −75.8 dBc | −51.3 dBc |
| −40 dB | −55.0 dBc | −71.5 dBc | −51.0 dBc |
| −30 dB | −45.3 dBc | −64.1 dBc | −50.2 dBc |
| −20 dB | −35.3 dBc | −55.0 dBc | −47.9 dBc |
| −10 dB | −25.1 dBc | −45.0 dBc | −42.3 dBc |

Two-tone IMD3 in the worst loop phase. Without feedback S4 reaches −51.4 dBc.

- **In phase (0° or 180°) the feedback only changes the drive amplitude,** and the limiter removes that. **In
  quadrature (90° or 270°) it bends the phase** in proportion to the envelope, like an AM-PM that is largest at PEP.
  Uncorrected, IMD3 ≈ 20·log k − 15 dB.
- **The error is static.** An envelope delay of 100 ns in the coupling path changes nothing (−35.3 dBc either way). The
  self-calibration measures it together with the PA; with a model error of 10 % it is ≈ 20 dB smaller.
- **The complete hybrid (S4)** loses less than 1.5 dB up to −30 dB of feedback, 3.5 dB at −20 dB and 9 dB at −10 dB.
- **The loop phase depends on the antenna and the frequency.** A static error that changes with the load means a new
  calibration whenever the antenna changes. Better keep the feedback at −30 dB or less in hardware:
  - At 5 W into 50 Ω the output carries 22 V peak. With 0.5 V of drive at the limiter that is 33 dB more, so the
    limiter input needs at least ≈ 63 dB of isolation from the output, ≈ 70 dB with the 25 W module. The drain of the
    PA carries even higher RF voltages.
  - Layout: the limiter far from the PA and the low-pass filter, behind ground fill or a shield; a comparator with a
    differential input; the drive at the limiter as high as the QSE allows.
- **The Si5351 path is ≈ 35 dB less sensitive.** Its gate driver sees a logic edge: a 3.3 V edge with ≈ 1 ns rise time
  shifts in time as little as a sine of ≈ 30 V amplitude would (slope / ω). Feedback into the drive is not an issue
  there.

## 5. Assessment: what does this mean for OpenShortWave?

**1. Polar is feasible, and open firmware can beat the QMX class.** With the Si5351 and null-synchronous updates
the simulation gives −43 dBc (with I²C above the datasheet clock), with the hybrid −51 dBc. The QMX reaches
≈ −34 dBc.

**2. What polar needs for that:**

| Area | Requirement |
|---|---|
| Self-calibration | through the receiver: delay (±10 µs), AM-AM, AM-PM and feedthrough (model right to ≈ 10 %), for the hybrid also I/Q (≥ 50 dB) |
| Envelope modulator | center-aligned PWM ≥ 384 kHz, synchronous buck, LC order 4 around 40 kHz |
| Si5351 path | I²C timed by the PIO (jitter ≤ 0.1–0.3 µs), ≥ 16 kS/s for −43 dBc. Inside the datasheet limit only ≈ −34 dBc |

**3. Error sources, counted honestly.**
- **Polar** has more error sources than linear: delay, AM-PM, feedthrough and, for the hybrid, the I/Q balance. The
  simulation puts a number and a tolerance on each of them, and the radio can measure each one itself.
- **Linear** has fewer error sources. Its main error, the non-linearity of the class AB PA, is hard to get better
  than −30 to −36 dBc without digital predistortion.
- The linear path was not simulated. A PA model without measured data would only be a guess here. The numbers come
  from the research (e.g. KX2: −36 dBc).

**4. The hybrid is a polar transmitter.** It only takes the QSE from the linear design to produce the phase. A board
with the hybrid parts can therefore also feed a linear PA from the QSE output.

**5. Parts cost of the transmitter section** (rough estimate at LCSC/JLC prices for 10–50 pieces, not checked
against today's prices, ±30 %):

| Block | Linear | Polar with Si5351 | Hybrid | Polar + hybrid option |
|---|---|---|---|---|
| Exciter: QSE, 2 dual op-amps, low-pass | 1–2 € | – | 1–2 € | 1–2 € |
| Pre-amplifier and driver (2 × BD139, transformers) | 2–3 € | – | – | – |
| PA | 3–4 € (2 × IRF510 class AB, auto-bias, 2 transformers) | 1–1.5 € (3 × BS170 class E, gate driver, tank) | 1–1.5 € | 1–1.5 € |
| Heat sink | 1–2 € | – | – | – |
| Envelope modulator (synchronous buck, LC order 4) | – | 1.5–3 € | 1.5–3 € | 1.5–3 € |
| Limiter (gate chain or fast comparator) | – | – | 0.3–2 € | 0.3–2 € |
| Multiplexer and a connector for a linear PA | – | – | – | 0.5–1.5 € |
| **Transmitter section** | **7–11 €** | **3–5 €** | **4–8 €** | **5–9 €** |
| **Complete 5 W radio, standalone** | **≈ 45–60 €** | **≈ 40–55 €** | **≈ 42–57 €** | **≈ 43–58 €** |

- Everything else (Pico 2, synthesizer, receiver, codec, front panel, PCB, assembly) is the same in all variants
  and is the bulk of the cost.
- In small batches JLC charges a loading fee for every additional part type (≈ 3 $ per type and order, except basic
  parts). Polar and hybrid add 3–5 new types: buck driver, MOSFETs, power inductors and, for the hybrid, the
  comparator. The linear transmitter reuses the QSE and op-amps of the receiver. For 5–10 boards this shrinks the
  advantage of polar by 1–3 €.
- Polar needs less winding: two simple toroids instead of 2–3 transformers.
- The 25 W PA module (≈ 25–40 €) costs the same in all variants as long as it stays linear.
- Indirectly polar saves on the battery: with the same battery the radio runs ≈ 50 % longer in the example of §4.9.

**6. RF layout.** Receiver, synthesizer and output filter need careful RF layout in every variant: the receiver input
works at µV level, the mixers get square-wave clocks at four times the frequency (≈ 57 MHz), and 5 W leave the
output. The variants differ only in the transmitter section:

| Variant | additional RF paths in the transmitter | most delicate spot |
|---|---|---|
| Polar with Si5351 | one clock line from the Si5351 through the gate driver to the PA | current and drive loops of the class E PA, distance to the Si5351 |
| Hybrid | QSE with its own LO → small low-pass → limiter → gate driver → PA | limiter input: low level with ≈ 40–50 dB of gain behind it up to the antenna. Feedback from the PA bends the phase or makes the loop oscillate |
| Polar + hybrid option | as hybrid, plus the second drive path from the Si5351, the multiplexer and a 50 Ω output for a linear PA | as hybrid, with more lines |
| Linear | QSE with its own LO → low-pass → pre-amplifier → push-pull driver and PA | ≈ 40–50 dB of linear gain on one board: tendency to oscillate (MOSFET PAs also parasitically at VHF), symmetry of the push-pull stages, 2–3 transformers |

- Polar and hybrid have the envelope modulator instead: a switching converter at 384 kHz with edges in the ns
  range. Its layout is power electronics: small loop areas and short paths, otherwise its noise ends up on HF (§6,
  question 7).
- At 14 MHz PCB traces are electrically short (wavelength on FR4 ≈ 11 m). 50 Ω lines are only needed at connectors
  and on longer runs. What matters is a continuous ground plane, short return paths and distance between high and
  low levels. A 4-layer board makes this easier in every variant.
- For several bands the class E PA has to be tuned per band. Its tank then moves into the band module, and more RF
  crosses the connector. The linear PA is broadband. *Update 4 December 2026:* the networks of 80, 40, 20 and 10 m
  sit on the board behind relays, so no RF crosses a connector ([01-architecture.md](01-architecture.md) §4.7).

**Decision (2 December 2026): polar, with the Si5351 as the standard phase source and the hybrid parts as an
assembly option on the same board.** Fewer parts, no heat sink, less winding and less RF routing; the quality comes
mostly from the firmware. If the Si5351 turns out worse in reality than simulated, the hybrid path is switched on by
software without a new board. (10 December 2026: the product board OSW v0.2 leaves the hybrid parts out; should
the Si5351 disappoint, the development board v0.1, tag `devboard-v0.1`, has them.)

## 6. Open research questions for the hardware phase

1. **Si5351 or MS5351M updates:**
   - From which byte does an update take effect?
   - How large are the intermediate states of multi-byte updates?
   - Which I²C clock runs reliably?
   - What does the step response of the PLL look like?

   Measurable with the own receiver. This is the biggest risk of the Si5351 path.
2. **AM-AM, AM-PM and feedthrough** of the real switching PA (BS170 or IRF510): over supply voltage, temperature
   and load.
3. **Limiter in the hybrid:** amplitude-dependent delay at 14 MHz.
4. **Stability of the calibration** over temperature, battery voltage and antenna: how often must it be repeated?
   For the antenna it is computed since 29 December 2026
   ([sim/pa](../sim/pa/README.md#the-calibration-and-the-antenna)): made into the dummy load, it leaves the 25 W board
   with −29 to −35 dBc at the worst angle of SWR 2. So the firmware
   [follows the antenna](../firmware/osw/README.md#the-calibration-follows-the-antenna) while the radio sends speech, in
   the simulator back to −42 dBc or better. What temperature and battery voltage change it follows in the same way; how
   much that is, the first board will tell.
5. **Accuracy of the self-test:** does the receive path measure −50 to −60 dBc reliably? The coupler and the
   attenuator must be linear enough for that.
6. ~~Real speech instead of noise~~ → done with a real voice recording (§4.8).
7. **Envelope modulator in practice:** saturation and losses of the inductors, efficiency, interference. The
   switching edges of the buck reach into HF and must be filtered well.
8. ~~Feedback in the hybrid~~ → simulated (§4.10): the limiter input needs ≥ 63 dB of isolation from the output at
   5 W. Still to measure on the board: the actual coupling and its phase. The self-calibration sees it as an AM-PM
   that grows with the envelope.
9. **Feedthrough with real speech:** how large is it on the real PA, how precisely can the self-calibration measure
   it at 0 V supply, and does a reduced gate drive at low envelope help? With unprocessed speech it limits every
   variant (§4.8).

## 7. Limits of the simulation

- **PA:** a parametric model, not a device model. The numbers for AM-PM and feedthrough are reasoned assumptions.
  They have to be measured on the real PA (the radio can do that itself through its receiver). Thermal memory
  effects and drift of the calibration are not included. A circuit simulation of the class E stage of dev board v0.1
  ([sim/pa](../sim/pa/README.md)) gives the same two-tone IMD3 as these assumptions on 20 m, uncorrected and
  predistorted (−32.4 and −52.2 dBc against −32.7 and −52.0 dBc). On 80 and 40 m it is 10 dB better, on 10 m 5 dB
  worse (−47.1 dBc predistorted), because the output capacitance of the BS170 makes up most of the 10 m network.
- **Si5351:** modelled as an ideal part whose frequency updates take effect at once or through a PLL. Not included:
  intermediate states when an update consists of several register bytes. In reality that may be the larger error
  (see §6).
- **Limiter:** ideal, without amplitude-dependent delay (AM-PM of the comparator). In the feedback model (§4.10) the
  loop is memoryless apart from an envelope delay; a loop that oscillates (feedback at or above the drive) is not
  modelled.
- **Noise:** no phase noise of the Si5351, no DAC noise. Both are irrelevant for IMD, but they set the noise floor far
  from the signal.
- **Speech-like signal:** band-limited Gaussian noise. It has many deep envelope dips and is a rather unfavourable
  case. Compressed speech has fewer deep nulls; unprocessed real speech has a higher peak-to-average ratio (§4.8).

## 8. Reproduce

```sh
python3 -m venv .venv && .venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py
.venv/bin/python sim/polar/study.py                       # everything, writes sim/polar/results/
.venv/bin/python sim/polar/study.py --voice my_voice.m4a  # plus a voice recording (needs ffmpeg)
.venv/bin/python sim/polar/study.py --scenarios           # only the scenarios, the rest from results.json
.venv/bin/python sim/polar/study.py --replot              # only redraw the figures
```

The voice recording used in §4.8 is not part of the repository.
