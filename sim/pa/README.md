# Class E PA and envelope filter

Simulates the transmitter output stage of dev board v0.1 with its component values: the class E stage with
three BS170 in the time domain, and the envelope filter between the buck converter and the PA in the frequency
domain. Then it feeds the simulated PA into the polar model of [sim/polar](../polar/README.md). This checks
whether the PA assumptions of [docs/02-polar-simulation.md](../../docs/02-polar-simulation.md) hold.

Schematic: sheets *PA*, *Envelope* and *RF out* in [hardware/osw-devboard](../../hardware/osw-devboard/).

## Files

| File | Contents |
|---|---|
| `classe.py` | class E stage (time domain) and envelope filter (frequency domain); writes the figures and `results.json` to `results/` |
| `polar_check.py` | feeds the simulated AM-AM/AM-PM curve into `sim/polar` and compares two-tone IMD; writes `results/polar_check.json` |

## Running

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/pa/classe.py --quick       # coarser grid, for trying out changes
.venv/bin/python sim/pa/classe.py               # full run, about 4 minutes
.venv/bin/python sim/pa/polar_check.py          # after classe.py, a few seconds
```

`--quick` writes to `results/` too. Run the full version before committing results.

## The model in short

- **Class E stage:** V_ENV → L801 (RF choke) → drain node with C805 and three BS170 in parallel → C806 + L802 →
  C807 → 7th-order low-pass (C901…C904, L901…L903) → 50 Ω. The circuit is integrated as a set of ODEs over 120 RF
  periods, and the last 8 are evaluated (steady state).
- **BS170:** a switch whose on-resistance follows the gate ramp (3 ns, an assumption). The output
  capacitance depends on the voltage as C0/√(1 + v/φ), fitted to the datasheet value at 10 V. The model includes
  the body diode and the feedthrough of the gate drive into the drain through Crss(v).
- **Losses:** inductors with Q = 150, the choke with a parallel loss resistance. Values the datasheets do not give
  are assumptions and marked in `classe.py`.
- **Sweeps:** V_ENV from 0 to 14 V in 0.5 V steps gives output power, efficiency, the drain peak, harmonics and the
  AM-AM/AM-PM curve. At 12 V the stage is also simulated at SWR 2 (12 phase angles) and with tolerances on C805
  and L802.
- **Envelope filter:** the synchronous buck as an ideal switch, L701, C704, L702 and C705 with winding resistances,
  the current shunt R703, C804 and the RF choke, loaded by the DC resistance of the class E stage (≈ 20 Ω).

## Results

### Class E stage

![Drain voltage and switch current](results/fig1_drain.png)

| At V_ENV = 12 V, 50 Ω | Value |
|---|---|
| Output power | 6.00 W |
| Drain efficiency | 82.5 % (82.5–84.5 % from 0.5 to 14 V) |
| Drain peak | 47.5 V (3.96 × V_ENV) |
| 2nd / 3rd harmonic at the load | −76.6 / −117.8 dBc |
| DC load on the envelope supply | 19.8 Ω (21.7 Ω at 2 V) |
| Feedthrough at V_ENV = 0 | −44.8 dB below the output at 12 V |

The RF choke L801 is an FT50-61 with 15 turns. With the FT37-43 planned first, and the core loss assumed for its
lossy #43 material at 14 MHz, the efficiency came out 2 points lower.

![Output power, AM-PM and efficiency against V_ENV](results/fig2_amam_ampm.png)

- **AM-AM:** the output amplitude follows V_ENV within 0.5 dB (0.5 to 14 V, relative to 12 V).
- **AM-PM:** the phase moves by −0.9° at 10 V, −4.6° at 5 V, −14.9° at 1 V and −21.0° at 0.5 V. Below 1 V the
  gate-drive feedthrough dominates. docs/02 assumed about 20° of AM-PM and −40 dB of feedthrough.
- **Tolerances at 12 V:**

  | Change | Output power | Efficiency | Drain peak |
  |---|---|---|---|
  | none | 6.00 W | 82.5 % | 47.5 V |
  | C805 −10 % | 6.15 W | 82.4 % | 49.2 V |
  | C805 +10 % | 5.87 W | 82.6 % | 45.9 V |
  | L802 −5 % | 7.19 W | 78.5 % | 42.7 V |
  | L802 +5 % | 4.22 W | 83.6 % | 47.8 V |

  L802 sets the power. On the bench it is tuned by spreading or compressing its turns.

### Mismatch

![Drain peak and output power at SWR 2](results/fig4_mismatch.png)

At SWR 2 and V_ENV = 12 V, depending on the phase of the reflection:

- the drain peak lies between 34.6 and 57.8 V (4.8 × V_ENV);
- the output power lies between 3.5 and 8.7 W;
- the efficiency lies between 73 and 86 %.

The BS170 is rated for 60 V. The firmware therefore keeps V_ENV ≤ 11 V (5.0 W into 50 Ω) and lowers it when the
measured SWR exceeds 2.

### Envelope filter

![Gain and group delay of the envelope filter](results/fig3_envelope_filter.png)

The first cut was designed for a 24 Ω load. With the simulated 19.8 Ω it lost 1.5 dB towards 20 kHz, and its group
delay varied by 3.0 µs. The values were retuned for 20 Ω.

| | First cut | Retuned (on the board) |
|---|---|---|
| L701 / C704 / L702 / C705 | 150 µH / 270 nF / 100 µH / 56 nF | 120 µH / 330 nF / 82 µH / 68 nF |
| Gain up to 20 kHz | −1.45 … 0 dB | −0.06 … +0.16 dB |
| −3 dB frequency | 39.0 kHz | 39.0 kHz |
| Group delay at DC, variation up to 20 kHz | 13.1 µs, 3.0 µs | 10.8 µs, 1.4 µs |
| Attenuation at the 384 kHz PWM frequency | −83.7 dB | −83.5 dB |
| PWM ripple at the output | −87.9 dBc | −87.6 dBc |

L701 and L702 are Würth WE-PD inductors. By their datasheets their winding resistance is at most 0.18 and 0.135 Ω,
less than the 0.27 and 0.18 Ω assumed for the Bourns parts planned first. The filter is therefore damped a little
less: up to 20 kHz the gain rises by at most 0.16 dB instead of 0.09 dB.

The firmware compensates the group delay by delaying the phase path (docs/02).

### Polar check

Two-tone IMD in dBc, relative to one tone. The phase path is ideal here, so that only the PA and the envelope path
count: PWM at 384 kHz with the ideal 4th-order Butterworth for the docs/02 model, with the simulated board filter for
the class E stage. Uncorrected, and with predistortion from a calibration with 10 % model error:

| PA | IMD3 | IMD5 | IMD7 |
|---|---|---|---|
| PA model of docs/02, uncorrected | −32.7 | −38.5 | −42.1 |
| Simulated class E, uncorrected | −32.6 | −41.2 | −46.9 |
| PA model of docs/02, predistorted | −51.9 | −57.9 | −61.6 |
| Simulated class E, predistorted | −52.6 | −60.8 | −65.9 |

The simulated stage is as good as the assumptions of docs/02 or slightly better. The conclusions of docs/02 stay
as they are.

## Limits

- The BS170 is a parametric model, not a SPICE device model. Coss(v), the switching time and the feedthrough are
  fitted or assumed. On the board the radio measures AM-AM and AM-PM itself through its receiver.
- No thermal effects: R_DS(on) rises with temperature, which lowers power and efficiency somewhat.
- Inductors with constant Q and no core saturation. The FT50-61 choke carries ≈ 0.6 A DC at 12 V, roughly 47 mT in
  the core: a fifth of the saturation flux density of #61 material.
- Layout parasitics are not included: the inductance of the drain loop and the source connections adds to the
  series inductance and shifts the tuning. hardware/LAYOUT.md describes how to keep them small.

Licence: MIT (see the file headers and [LICENSE](../../LICENSE)).
