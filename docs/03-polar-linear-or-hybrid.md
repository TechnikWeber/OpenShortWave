# Polar, linear or hybrid?

The research behind the transmitter, in short and in pictures. The question of 2 December 2026: how clean can a polar
SSB transmitter built from these parts be, which error limits it, and can open firmware beat the known limit of the QMX
class (≈ −34 dBc IMD3)? A complex-baseband simulation models the Si5351 phase path, the PWM envelope path and a
switching PA with AM-AM, AM-PM and drive feedthrough. It is checked against limiting cases and a closed-form result. The
full report with all tables is [02-polar-simulation.md](02-polar-simulation.md), the code is in
[`sim/polar`](../sim/polar/).

This research was done for 5 W with three BS170 in class E, the stage of the
[5 W board](../hardware/osw-5w/README.md). The 25 W board keeps its result, polar with the Si5351, and its method, but
transmits with one EPC2052 per band under one heat sink ([the 25 W board, explained](04-the-25w-board.md)).

## Three ways to an SSB signal

![Three ways to an SSB signal](figures/three-ways.svg)

- **Linear:** the Pico computes the SSB signal as I and Q, the codec DAC puts them out, a QSE mixes them up to RF, and
  every following stage may only make that signal bigger: a pre-amplifier, a driver with two BD139 and a push-pull class
  AB PA with two IRF510. About 50 % efficiency at full power and much less at lower levels, so the PA needs a heat sink;
  a bias current to track, two or three transformers and 40–50 dB of gain on a board that likes to oscillate. Without
  predistortion such a PA reaches −30 to −36 dBc IMD3 (research, not simulated). In return it is broadband.
- **Polar:** the Si5351 delivers a square wave whose edges sit where the sine should cross zero; three BS170 switch
  with it in class E, and a resonant network turns it back into a sine, at 80–85 % efficiency at every level. The
  output amplitude follows the PA supply, so the envelope sets the supply: a 384 kHz PWM, a buck converter and a
  4th-order LC filter make V_ENV from 0 to 11 V. Envelope and phase run apart and must meet within a few
  microseconds, and it only gets clean with a predistortion the radio measures itself.
- **Hybrid:** DAC and QSE make a small, finished SSB signal, and a fast comparator, the limiter, turns it into a
  square wave: the amplitude is gone, the phase stays. It drives the same class E stage; the envelope comes from the
  buck converter as in polar. The phase no longer goes through the Si5351.

| | linear | polar | hybrid |
|---|---|---|---|
| Phase from | QSE | Si5351 | QSE and limiter |
| PA | 2 × IRF510, class AB | 3 × BS170, class E | 3 × BS170, class E |
| Efficiency | ≈ 50 %, less when quiet | 80–85 % | 80–85 % |
| Heat sink | yes | no | no |
| Two-tone IMD3 | −30 to −36 dBc | −43 dBc | −51 dBc |
| The tricky part | oscillation, heat | the Si5351 updates | I/Q balance, feedback into the limiter |

IMD3 of linear from the research, without predistortion; polar and hybrid simulated with predistortion and assumed PA
data (S3 and S4 below). All at 5 W: at 25 W the polar stages need a heat sink too, one for the four, for at
most 7 W of heat at a 25 W carrier; a linear PA at 50 % would make about 25 W.

## The phase path and its bottleneck

The Si5351 knows no phase, only frequencies. The firmware keeps writing new frequencies over I²C, chosen so that the
output reaches the wanted phase at the next update. The standard test of an SSB transmitter shows why that is hard:
two tones of equal level, here 700 and 1900 Hz.

![A two-tone signal split into envelope and phase](figures/two-tone-envelope-phase.svg)

- The envelope falls to zero 1200 times a second, and at every null the phase jumps by 180°. Between two updates
  the Si5351 phase runs linearly, so it turns the jump into a ramp over a whole update interval.

![One envelope null enlarged, at 16 000 updates per second](figures/null-crossing.svg)

- **Null-synchronous updates** (a firmware method of our own) centre an update interval on every envelope null, and
  **projection** lets the envelope follow the phase the Si5351 actually runs. Together they make the error less than
  half as large and move it to where the envelope is smallest.

![IMD3 and adjacent channel over the Si5351 update rate](../sim/polar/results/fig1_phase_path.png)

- Every doubling of the update rate gains ≈ 12 dB.
- One update is ≈ 47 I²C clocks: ≈ 8 kS/s at 400 kHz (the datasheet limit), 16–21 kS/s at 1 MHz.
- Projection and null-synchronous updates gain 7–9 dB in the two-tone test and ≈ 2 dB with noise.
- The QSE phase path of the hybrid reaches −78 dBc with a 96 kHz DAC: no longer a bottleneck.

## Tolerances

![IMD over the delay between envelope and phase](../sim/polar/results/fig2_delay.png)

- A delay τ between envelope and phase produces all odd orders with the same strength:
  IMD = 20·log(2π(Δf·τ)²), with Δf the tone spacing (1.2 kHz). −60 dBc need τ ≤ 10 µs, which the
  self-calibration finds easily.

![Envelope path: LC low-pass order and cut-off](../sim/polar/results/fig3_envelope.png)

- Envelope path: an LC low-pass of order 4 at 30–40 kHz keeps both the envelope distortion and the PWM residue at
  ±384 kHz below −75 dBc. Center-aligned PWM is a must (−80 dBc instead of −53 dBc).

![Si5351 PLL bandwidth and I²C timing jitter](../sim/polar/results/fig5_si5351.png)

- The Si5351 PLL bandwidth is uncritical above 30 kHz. The I²C updates need a timing jitter of 0.1–0.3 µs or less,
  so they are clocked by the PIO, not by an interrupt.

## What the calibration has to do

![PA errors: AM-PM and feedthrough](../sim/polar/results/fig4_pa.png)

- AM-PM of the PA is the largest single error in the two-tone test: 20° give −39 dBc uncorrected and −58 dBc with a
  PA model that is right to 10 %.
- The radio therefore measures its own PA through the receiver and predistorts. Without that, polar is not clean.
- The result fits only the antenna it was measured with. A calibration made into the dummy load leaves the 25 W board
  with −29 to −35 dBc at the worst angle of SWR 2, one made at the antenna with −43 dBc or better
  ([the calculation](../sim/pa/README.md#the-calibration-and-the-antenna)). So the firmware learns the antenna from the
  speech itself, in about a second ([how](../firmware/osw/README.md#the-calibration-follows-the-antenna)).

## What the hybrid needs

![Hybrid: image rejection and carrier leak of the QSE](../sim/polar/results/fig8_hybrid_iq.png)

- In the hybrid the limiter turns I/Q imbalance and carrier leak into broadband distortion: ≥ 50 dB image rejection
  and ≤ −50 dB carrier leak are needed for ≈ −55 dBc. With a 96 kHz DAC rate a line at ±45 kHz remains at −60 dBc;
  at 192 kHz it drops to −77 dBc.

![Hybrid: feedback from the PA into the limiter input](../sim/polar/results/fig10_feedback.png)

- PA output that couples back into the hybrid's limiter acts like an AM-PM proportional to the envelope. The complete
  hybrid tolerates −30 dB relative to the limiter drive (≈ 1 dB loss): at 5 W the limiter input needs ≥ 63 dB of
  isolation from the output. The Si5351 path is ≈ 35 dB less sensitive ([report §4.10](02-polar-simulation.md)).

## Six transmitters compared

All scenarios contain the assumed PA (AM-PM 20°, feedthrough −40 dB, AM-AM 10 %), the PWM envelope and a delay
calibration. dBc are relative to one of the two tones; adjacent-channel power is the worse side, relative to the
wanted channel.

| | Scenario | Two-tone IMD3 | Speech-like noise: adjacent channel | Real voice: adjacent channel |
|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | −29.6 dBc | −31.7 dB | −36.7 dB |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | −34.4 dBc | −38.7 dB | −41.6 dB |
| S3 | **OSW polar:** Si5351 16 kS/s, null-synchronous | **−43.3 dBc** | **−43.9 dB** | −42.6 dB |
| S3b | as S3, but 8 kS/s (I²C within the datasheet) | −34.1 dBc | −31.4 dB | −38.0 dB |
| S4 | **OSW hybrid:** QSE phase path, well calibrated | **−51.4 dBc** | **−50.7 dB** | −42.9 dB |
| S4b | OSW hybrid, roughly calibrated | −43.9 dBc | −42.3 dB | −40.2 dB |

![Two-tone IMD3 of the six scenarios](figures/scenarios-imd3.svg)

- The QMX-like scenario S2 gives −34.4 dBc; the QMX measures ≈ −34 dBc. The PA data are assumptions, so this is a
  plausibility check, not a confirmation.
- Null-synchronous updates and 16 kS/s (S3) gain about 9 dB over the QMX class without extra hardware. 16 kS/s need
  the I²C bus at 1 MHz, above the datasheet limit; inside it (S3b, 8 kS/s) the Si5351 path stays at QMX level.
- The hybrid (S4) removes the Si5351 bottleneck and reaches −51 dBc.
- With real, unprocessed speech the well-calibrated variants S2, S3 and S4 all end up at ≈ −42 dB. The reason is
  below.

![Two-tone spectra of four scenarios](../sim/polar/results/fig6_spectra_twotone.png)

![Spectra with the speech-like signal](../sim/polar/results/fig7_spectra_speech.png)

## Real voice: the PA feedthrough takes over

![Envelope statistics and spectra with a real voice recording](../sim/polar/results/fig9_voice.png)

- A 6.8 s recording of unprocessed speech has a peak-to-average ratio of 16.4 dB; the noise model has 8.9 dB. Almost
  half of the time the voice is more than 30 dB below PEP.
- At that level the drive feedthrough of the switching PA dominates. It does not follow the envelope: −40 dB below
  PEP is only −24 dB below the mean power of quiet speech, and a 10 % calibration error leaves ≈ −44 dB.
- With the feedthrough removed, the ranking of the two-tone test returns: QMX class ≈ −45 dB, OSW polar ≈ −50 dB,
  hybrid ≈ −54 dB. Keeping the feedthrough small, in hardware and in the calibration, is therefore a main task for
  the PA. Speech compression helps too.

## Supply current and cost

Estimate for 5 W PEP at 12 V (assumptions in the report, not a simulation):

![Supply current of the transmitter, linear against polar](figures/supply-current.svg)

| Signal | mean output power | linear (class AB) | polar | factor |
|---|---|---|---|---|
| FT8 / CW (constant envelope) | 5.0 W | 0.91 A | 0.56 A | 1.6 |
| Two-tone | 2.5 W | 0.67 A | 0.30 A | 2.3 |
| Speech-like noise, unprocessed | 0.64 W | 0.46 A | 0.10 A | 4.7 |
| Real voice recording, unprocessed | 0.12 W | 0.31 A | 0.04 A | 7.5 |

Parts cost of the transmitter section (rough, ±30 %): linear 7–11 €, polar with Si5351 3–5 €, polar with the hybrid
option 5–9 €. The rest of the radio costs the same in every variant. On 2 December a standalone single-band radio came
to ≈ 43–58 € with the chosen variant; with the four-band bank, the front panel and the assembly the estimate is now
≈ 60–80 € ([architecture §11](01-architecture.md#11-cost-updated-rough-estimate-when-buying-from-lcscjlc)).

## The decision

**Polar, with the Si5351 as the phase source.** Fewer parts, no heat sink at 5 W, less winding and less RF routing than
a linear transmitter, and a battery lasts longer. Instead of a breadboard prototype, the next step was a development
board with test points and cut points (3 December 2026), with the hybrid parts as an assembly option. The product board
OSW v0.2 (10 December 2026) leaves them out: with real speech the calibrated Si5351 path ends up where the hybrid does
(≈ −42 dB, above), and the DAC is free for the audio. If the Si5351 disappoints on the assembled board, the tag
`devboard-v0.1` has the hybrid. The 25 W board (21 December 2026) takes the transmitter to 25 W, still polar: one GaN
transistor per band, and now one heat sink for the four ([the 25 W board, explained](04-the-25w-board.md)).

What happened next: the Si5351 followed the updates on the bench on 18 to 20 December 2026
([the quick test](../firmware/si5351-quicktest/README.md#the-result)).

![IMD3 of the phase over the update rate, computed and measured, and on all four bands](../measurements/phase-path.png)
