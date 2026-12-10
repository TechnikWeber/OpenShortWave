# Class E PA and envelope filter

Simulates the transmitter output stage of the board with its component values (the same on v0.1 and v0.2): the
class E stage with three BS170 in the time domain, with the network and the low-pass of each band (80, 40, 20 and
10 m), and the envelope filter between the buck converter and the PA in the frequency domain. Then it feeds the simulated PA into
the polar model of [sim/polar](../polar/README.md). This checks whether the PA assumptions of
[docs/02-polar-simulation.md](../../docs/02-polar-simulation.md) hold on every band.

Schematic: sheets *PA*, *PA networks*, *Low-pass*, *Envelope* and *RF out* in
[hardware/osw](../../hardware/osw/). The band filters themselves are checked in
[sim/filters](../filters/README.md).

## Files

| File | Contents |
|---|---|
| `../bands.py` | band plan and the band-dependent values (class E network, low-pass, band-pass), shared with `sim/filters` |
| `classe.py` | class E stage (time domain) and envelope filter (frequency domain) on 20 m in detail; writes `fig1`–`fig4` and `results.json` to `results/` |
| `bands_pa.py` | the stage on every band: power, efficiency and drain peak across each band, AM-AM/AM-PM, mismatch; writes `fig5`–`fig7`, `results_bands.json` and the raw runs `bands_raw.json` |
| `thermal.py` | loss in the transistors and drain peak into SWR 1–3 on every band: the voltage and thermal limits of the firmware; writes `fig8`, `thermal.json` and the raw runs `thermal_raw.json` |
| `polar_check.py` | feeds the simulated AM-AM/AM-PM curves into `sim/polar` and compares two-tone IMD, for the 20 m run of `classe.py` and for the centre of every band; writes `results/polar_check.json` |

## Running

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/pa/classe.py --quick       # coarser grid, for trying out changes
.venv/bin/python sim/pa/classe.py               # full run, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py             # all bands, about 20 minutes on 3 cores
.venv/bin/python sim/pa/bands_pa.py --only 80m  # one band again, merged into the runs on disk
.venv/bin/python sim/pa/bands_pa.py --plot      # figures again from results/bands_raw.json
.venv/bin/python sim/pa/thermal.py              # heat and SWR limits, about half an hour on 3 cores
.venv/bin/python sim/pa/thermal.py --plot       # figure again from results/thermal_raw.json
.venv/bin/python sim/pa/polar_check.py          # after classe.py and bands_pa.py, a few minutes
```

`--quick` writes to `results/` too. Run the full version before committing results.

## The model in short

- **Class E stage:** V_ENV → L801 (RF choke) → drain node with three BS170 in parallel → band relay → the network
  of the band → its 7th-order low-pass → 50 Ω.
  - At the drain node sit C805 (6.8 pF, shared by all bands), the shunt capacitor of the band behind its relay
    (C11x1), 7 pF of strays and the output capacitance of the transistors. The strays are an assumption: the drain
    track, the commons of the four relays, TP801 and the pad of the choke.
  - Behind them: series capacitor C11x2 and inductor L11x1 on a T68-6, output capacitor C11x3, then the low-pass
    of the band (C12x1…, L12x1…).
  - The circuit is integrated as a set of ODEs over at least 60 RF periods (120 in `classe.py`), and the last 8
    are evaluated (steady state).
- **BS170:** a switch whose on-resistance follows the gate ramp (3 ns, an assumption). The output capacitance
  depends on the voltage as C0/√(1 + v/φ), fitted to the datasheet value at 10 V. The model includes the body diode
  and the feedthrough of the gate drive into the drain through Crss(v).
- **Losses:** inductors with Q = 150 (120 on 80 m, whose low-pass uses T50-2 cores), the choke with a parallel
  loss resistance. Values the datasheets do not give are assumptions and marked in `classe.py`.
- **Sweeps:** V_ENV from 0 to 14 V gives output power, efficiency, the drain peak, harmonics and the AM-AM/AM-PM
  curve. `classe.py` also simulates 20 m at 12 V into SWR 2 (12 phase angles) and with tolerances.
  `bands_pa.py` runs every band at five frequencies from edge to edge, and into SWR 2 at both edges and the centre.
- **Envelope filter:** the synchronous buck as an ideal switch, L701, C704, L702 and C705 with winding resistances,
  the current shunt R703, C804 and the RF choke, loaded by the DC resistance of the class E stage (16–19 Ω,
  depending on the band).

## How the band networks were chosen

Every band presents the same load to the transistors, R_E = 16.6 Ω, so that the envelope filter sees about the
same DC load on every band. Per band, the design frequency f0 and the reactance X_L of the series inductor were
searched so that the stage gives at least 5 W at V_ENV = 11 V across the whole band, with E12 capacitors and whole
turns. f0 sits above the band centre, because the power falls faster above f0 than below it.

| Band | f0 | C11x1 | C11x2 | L11x1 | C11x3 | X_L |
|---|---|---|---|---|---|---|
| 80 m | 3.80 MHz | 470 pF | 2.7 nF | 2.27 µH, 22 turns | 1.2 nF | 54 Ω |
| 40 m | 7.15 MHz | 180 pF | 1.0 nF | 1.36 µH, 17 turns | 680 pF | 61 Ω |
| 20 m | 14.26 MHz | 68 pF | 270 pF | 0.89 µH, 14 turns | 330 pF | 80 Ω |
| 10 m | 29.7 MHz | 3.3 pF | 180 pF | 0.37 µH, 9 turns | 150 pF | 69 Ω |

- **80 m** is the widest band, 8 % of its frequency. With the nominal shunt capacitance (C1101 = 390 pF) it gave
  only 4.9 W at 3.5 MHz. 470 pF lifts the lower edge to 5.0 W and lowers the drain peak by 4 V.
- **10 m:** the transistors bring most of the shunt capacitance. C1131 adds only 3.3 pF and is the trimmer: if the
  strays come out 3 pF higher than assumed, it is left out.
- The inductances are the tuned values. On the bench, each inductor is tuned to the output power by spreading or
  compressing its turns.

## Results on every band

![Output power and drain efficiency across each band](results/fig5_bands_power.png)

At V_ENV = 11 V into 50 Ω, from the lower to the upper band edge:

| Band | Output power | Drain efficiency | Drain peak | Drain peak at SWR 2, worst case | 2nd / 3rd harmonic at the load | AM-PM at 1 V | Feedthrough at 0 V |
|---|---|---|---|---|---|---|---|
| 80 m | 5.02–5.62 W | 79.7–82.7 % | 38.1–45.6 V | 54.0 V | ≤ −67 / ≤ −103 dBc | −4.5° | −51.6 dB |
| 40 m | 5.02–5.98 W | 82.3–83.1 % | 49.6–51.3 V | 59.0 V | ≤ −72 / ≤ −110 dBc | −6.2° | −49.0 dB |
| 20 m | 5.17–5.61 W | 83.5–84.0 % | 43.4–46.4 V | 55.2 V | ≤ −72 / ≤ −112 dBc | −15.5° | −44.7 dB |
| 10 m | 5.36–6.18 W | 81.0–83.6 % | 40.9–48.3 V | 59.2 V | ≤ −73 / ≤ −112 dBc | −22.7° | −42.1 dB |
| 11 m, 10 m network | 5.75–5.93 W | 78.6–79.6 % | 36.4–38.1 V | 55.7 V | ≤ −72 / ≤ −110 dBc | −17.0° | −42.5 dB |

- Every band reaches 5 W at 11 V. The harmonics at the load are those of the stage with its own network and
  low-pass; the low-pass alone adds 40–53 dB on the 2nd harmonic ([sim/filters](../filters/README.md)).
- 11 m is receive only, and transmitting there is locked. The row shows what the stage would do on the 10 m
  network, for the countries where 27 MHz is allowed and for tests into a dummy load.

![AM-AM and AM-PM at the centre of each band](results/fig6_bands_amam_ampm.png)

- **AM-PM grows with frequency.** The output capacitance of the BS170 changes with the drain voltage. On 80 m it
  is a small part of the shunt capacitance, on 10 m almost all of it.
- **Feedthrough** of the gate drive, likewise: 52 dB below full power on 80 m, 42 dB on 10 m.

![Drain peak into SWR 2 on each band](results/fig7_bands_mismatch.png)

- **Mismatch:** at SWR 2 the drain peak depends on the phase of the reflection, that is on the cable length. The
  worst case at 11 V is 59.2 V on 10 m and 59.0 V on 40 m, 1 V below the 60 V rating of the BS170. The firmware
  therefore lowers V_ENV per band as the measured SWR rises ([below](#heat-and-the-firmware-limits)).

## Heat and the firmware limits

![Drain peak, loss per BS170 and allowed V_ENV against the SWR](results/fig8_thermal.png)

`thermal.py` runs the stage of every band at its lower edge, centre and upper edge with V_ENV = 11 V, into a matched
load and into SWR 1.25, 1.5, 2 and 3 at 12 phase angles of the reflection. The loss is the mean of drain voltage
times switch current (channel, body diode, hard switching), shared by the three BS170, with R_on = 2.2 Ω and with
3.3 Ω for a hot junction. With R_θJA ≈ 150 K/W (TO-92 on the board; onsemi's datasheet allows 830 mW at 25 °C)
that gives the junction temperature of a continuous carrier. BS170 from makers that rate it at 350 mW (≈ 357 K/W)
would run far hotter: the limits hold for the onsemi part or one with the same rating. The table holds the worst case over frequency and phase.

| Band | Drain peak at 11 V, 50 Ω / SWR 2 | Loss per BS170 (hot), 50 Ω / SWR 2 | Full V_ENV up to SWR | Voltage limit: V_ENV at SWR 2 / 3 | Thermal limit: V_ENV at SWR 2 / 3 |
|---|---|---|---|---|---|
| 80 m | 45.6 / 54.0 V | 0.35 / 0.97 W | 2.0 | 11.0 / 10.3 V | 7.9 / 6.3 V |
| 40 m | 51.3 / 59.0 V | 0.34 / 0.85 W | 1.27 | 10.1 / 9.4 V | 8.5 / 6.8 V |
| 20 m | 46.4 / 55.2 V | 0.28 / 0.79 W | 1.82 | 10.8 / 10.0 V | 8.7 / 6.8 V |
| 10 m | 48.3 / 59.2 V | 0.40 / 1.08 W | 1.39 | 10.0 / 9.2 V | 7.5 / 6.0 V |

- **No heat sink.** Into a matched antenna each BS170 loses at most 0.40 W (10 m, hot): the junction reaches
  ≈ 85 °C at 25 °C ambient and ≈ 100 °C at 40 °C, against 150 °C allowed. SSB speech averages far less.
- **Voltage limit, always:** the firmware keeps the drain peak ≤ 54 V, 90 % of the 60 V rating. The drain peak
  follows V_ENV in proportion (the runs at 8 V agree within 4 %, on the safe side), so
  V_ENV,max = 11 V × 54 V / drain peak at 11 V, taken at the worst phase for the measured SWR. Full power goes into
  an SWR of up to 2.0 on 80 m, 1.8 on 20 m, 1.4 on 10 m and 1.3 on 40 m; at SWR 3, V_ENV is 9.2–10.3 V. Above
  SWR 3 the firmware goes down to ≈ 1 W and warns.
- **Thermal limit, for long carriers:** a continuous carrier into SWR 1.5 already takes the junction to 135 °C on
  10 m (25 °C ambient), into SWR 2 beyond 150 °C. The firmware therefore holds the stage loss P_dc − P_out at
  ≤ 1.5 W on average, 0.5 W per BS170 (100 °C at 25 °C, 115 °C at 40 °C ambient). It measures P_dc with the current
  sense U702 and VENV_SENSE, and P_out from FWD − REF of the coupler. The loss goes with V_ENV² (within 2 % at 8 V),
  so the limit lowers V_ENV gradually: at SWR 2 a continuous carrier keeps 7.5–8.7 V. SSB stays below the average,
  CW, FT8, AM and FM into a mismatch reach it.
- **U803** (MCP9700A at the transistors, read by the ADS1115) is the backstop: it lags the junction, but it catches
  what the computed loss misses, such as a hot case.

## Results on 20 m in detail

### Class E stage

![Drain voltage and switch current](results/fig1_drain.png)

| At V_ENV = 12 V, 14.175 MHz, 50 Ω | Value |
|---|---|
| Output power | 6.54 W (5.47 W at 11 V) |
| Drain efficiency | 83.9 % (83.8–86.2 % from 0.5 to 14 V) |
| Drain peak | 49.4 V (4.1 × V_ENV) |
| 2nd / 3rd harmonic at the load | −72.7 / −112.8 dBc |
| DC load on the envelope supply | 18.5 Ω (20.4 Ω at 2 V) |
| Feedthrough at V_ENV = 0 | −45.0 dB below the output at 12 V |

The RF choke L801 is an FT50-61 with 15 turns. With the FT37-43 planned first, and the core loss assumed for its
lossy #43 material at 14 MHz, the efficiency came out 2 points lower.

![Output power, AM-PM and efficiency against V_ENV](results/fig2_amam_ampm.png)

- **AM-AM:** the output amplitude follows V_ENV within 0.5 dB (0.5 to 14 V, relative to 12 V).
- **AM-PM:** the phase moves by −0.9° at 10 V, −4.7° at 5 V, −15.3° at 1 V and −21.5° at 0.5 V. Below 1 V the
  gate-drive feedthrough dominates. docs/02 assumed about 20° of AM-PM and −40 dB of feedthrough.
- **Tolerances at 12 V:**

  | Change | Output power | Efficiency | Drain peak |
  |---|---|---|---|
  | none | 6.54 W | 83.9 % | 49.4 V |
  | shunt capacitance −10 % | 6.69 W | 83.7 % | 51.4 V |
  | shunt capacitance +10 % | 6.39 W | 84.0 % | 47.7 V |
  | L1121 −5 % | 7.32 W | 81.3 % | 46.3 V |
  | L1121 +5 % | 5.32 W | 84.8 % | 50.3 V |

  L1121 sets the power. On the bench it is tuned by spreading or compressing its turns.

### Mismatch

![Drain peak and output power at SWR 2](results/fig4_mismatch.png)

At SWR 2 and V_ENV = 12 V, depending on the phase of the reflection:

- the drain peak lies between 34.7 and 60.2 V (5.0 × V_ENV);
- the output power lies between 3.8 and 9.5 W;
- the efficiency lies between 73 and 87 %.

At 12 V the worst case reaches the 60 V rating: hence V_ENV ≤ 11 V, and less as the SWR rises (above).

### Envelope filter

![Gain and group delay of the envelope filter](results/fig3_envelope_filter.png)

The first cut was designed for a 24 Ω load. The single-band stage simulated first loaded it with 19.8 Ω, and the
values were retuned for 20 Ω. The band networks now load it with 18.5 Ω on 20 m (12 V) and with 16.5–18.6 Ω across
the bands (11 V).

| | First cut | Retuned (on the board) |
|---|---|---|
| L701 / C704 / L702 / C705 | 150 µH / 270 nF / 100 µH / 56 nF | 120 µH / 330 nF / 82 µH / 68 nF |
| Gain up to 20 kHz, 18.5 Ω | −2.0 … 0 dB | −0.46 … 0 dB |
| −3 dB frequency | 39.0 kHz | 39.0 kHz |
| Group delay at DC, variation up to 20 kHz | 14.0 µs, 4.4 µs | 11.6 µs, 0.9 µs |
| Attenuation at the 384 kHz PWM frequency | −84.1 dB | −83.9 dB |
| PWM ripple at the output | −88.3 dBc | −88.0 dBc |

Across the bands the retuned filter loses 0.43 dB (20 m) to 1.35 dB (10 m) towards 20 kHz, and its group delay
varies by 0.9 to 3.0 µs. That costs at most 0.5 dB of IMD3 (polar check below), so the filter stays as it is.

L701 and L702 are Würth WE-PD inductors. By their datasheets their winding resistance is at most 0.18 and 0.135 Ω.
The firmware compensates the group delay by delaying the phase path (docs/02).

## Polar check

Two-tone IMD in dBc, relative to one tone. The phase path is ideal here, so that only the PA and the envelope path
count: PWM at 384 kHz with the ideal 4th-order Butterworth for the docs/02 model, with the simulated board filter and
the DC load of the stage for the class E runs. Uncorrected, and with predistortion from a calibration with 10 % model
error:

| PA | IMD3 | IMD5 | IMD7 |
|---|---|---|---|
| PA model of docs/02, uncorrected | −32.7 | −38.5 | −42.1 |
| Simulated class E, 20 m (`classe.py`), uncorrected | −32.4 | −40.9 | −46.6 |
| PA model of docs/02, predistorted | −52.0 | −57.9 | −61.6 |
| Simulated class E, 20 m (`classe.py`), predistorted | −52.2 | −60.0 | −64.9 |

At the centre of every band (`bands_pa.py`), each with the envelope filter loaded by its own stage:

| Band | DC load at 12 V | IMD3 / IMD5 / IMD7, uncorrected | IMD3 / IMD5 / IMD7, predistorted |
|---|---|---|---|
| 80 m (3.65 MHz) | 18.0 Ω | −44.4 / −51.8 / −56.6 | −62.9 / −68.7 / −71.8 |
| 40 m (7.1 MHz) | 18.0 Ω | −42.2 / −49.9 / −54.6 | −61.0 / −67.4 / −70.8 |
| 20 m (14.175 MHz) | 18.5 Ω | −32.3 / −40.9 / −46.5 | −52.1 / −60.0 / −64.9 |
| 10 m (28.85 MHz) | 16.4 Ω | −27.6 / −37.3 / −43.6 | −47.2 / −55.4 / −60.1 |

- On 80, 40 and 20 m the simulated stage is as good as the assumptions of docs/02 or better. The conclusions of
  docs/02 stay as they are.
- **10 m is the weakest band:** 5 dB above the docs/02 model after predistortion, still 53 dB below PEP. The cause
  is the AM-PM of the transistors, not the envelope filter. On 10 m the filter loaded with 20 Ω gives −47.7 dBc,
  the ideal Butterworth −47.6 dBc, and the same stage without its AM-PM −61.2 dBc.
- A more accurate calibration helps most here: the residual after predistortion scales with the model error.

## Limits

- The BS170 is a parametric model, not a SPICE device model. Coss(v), the switching time and the feedthrough are
  fitted or assumed. On the board the radio measures AM-AM and AM-PM itself through its receiver.
- Power and efficiency are computed with R_on = 2.2 Ω. A hot junction raises R_on, which lowers both somewhat;
  `thermal.py` takes 3.3 Ω for the loss.
- Inductors with constant Q and no core saturation. The FT50-61 choke carries ≈ 0.6 A DC at 12 V, roughly 47 mT in
  the core: a fifth of the saturation flux density of #61 material.
- **Strays at the drain node** are assumed to be 7 pF. On 10 m that is an eighth of the whole shunt capacitance.
  The layout keeps them small (hardware/LAYOUT.md), and C1131 trims them.
- **Relay contacts** are not in this model: about 10 nH each, on 10 m 1.9 Ω in series with the network. Tuning
  L1131 takes that up (its turns spread by about 3 % more).
- Other layout parasitics are not included: the inductance of the drain loop and the source connections adds to
  the series inductance and shifts the tuning. hardware/LAYOUT.md describes how to keep them small.

Licence: MIT (see the file headers and [LICENSE](../../LICENSE)).
