# Class E PA and envelope filter

Simulates the transmitter output stages of both boards with their component values:

- **The 25 W board:** one EPC2052 with an LMG1020 on every band, its parts, the coupler, the
  envelope converter and the supply, the heat path to the heat sink and the limits of the firmware. From
  [25 W for board v0.3](#25-w-for-board-v03) on, with `pa25.py` and the scripts after it.
- **The 5 W board:** the class E stage with three BS170 in the time domain,
  with the network and the low-pass of each band (80, 40, 20 and 10 m), and the envelope filter between the buck
  converter and the PA in the frequency domain; then the simulated PA in the polar model of
  [sim/polar](../polar/README.md), which checks whether the PA assumptions of
  [docs/02-polar-simulation.md](../../docs/02-polar-simulation.md) hold on every band. The sections from
  [The model in short](#the-model-in-short) to [Limits](#limits), with `classe.py`, `bands_pa.py`, `thermal.py`,
  `limits5.py` and `polar_check.py`. Their method carries over to 25 W; their numbers are those of the 5 W stage. The
  stage is the same since v0.1.

Schematics: sheets *PA*, *PA networks*, *Low-pass*, *Envelope* and *RF out* in
[hardware/osw-25w](../../hardware/osw-25w/) and [hardware/osw-5w](../../hardware/osw-5w/). The band filters themselves are checked in
[sim/filters](../filters/README.md).

## Files

| File | Contents |
|---|---|
| `../bands.py` | band plan and the band-dependent values of the 5 W board (class E network, low-pass, band-pass), shared with `sim/filters`; the 25 W board has the same low-pass and band-pass values, its networks are `NET` in `pa25.py` |
| `classe.py` | 5 W board (three BS170): class E stage (time domain) and envelope filter (frequency domain) on 20 m in detail; writes `fig1`–`fig4` and `results.json` to `results/` |
| `bands_pa.py` | 5 W board: the stage on every band: power, efficiency and drain peak across each band, AM-AM/AM-PM, mismatch; writes `fig5`–`fig7`, `results_bands.json` and the raw runs `bands_raw.json` |
| `thermal.py` | 5 W board: loss in the transistors and drain peak into SWR 1–3 on every band: the voltage and thermal limits of the firmware; writes `fig8`, `thermal.json` and the raw runs `thermal_raw.json` |
| `limits5.py` | 5 W board: what the firmware must hold against mismatch, heat and a low supply, in the form of `limits25.py`, and the drain when the drive stops ([below](#firmware-limits-at-5-w)); writes `limits5.json` and the raw runs `limits5_raw.json` |
| `polar_check.py` | 5 W board: feeds the simulated AM-AM/AM-PM curves into `sim/polar` and compares two-tone IMD, for the 20 m run of `classe.py` and for the centre of every band; writes `results/polar_check.json` |
| `antenna.py` | both boards: what the predistortion is worth when the antenna is not the 50 Ω it was calibrated into: the stage into SWR 1.5 and 2, then two tones through the complete chain ([below](#the-calibration-and-the-antenna)); writes `antenna.json` and `fig18_antenna.png` |
| `pa25.py` | 25 W board: the class E stage for 25 W with one EPC2052 and an LMG1020 on every band, two CSD19538Q3A for comparison, with its driver, envelope converter, heat, mismatch and IMD, and a class AB stage for comparison ([below](#25-w-for-board-v03)); writes `fig9`–`fig12` and `pa25.json` |
| `parts25.py` | 25 W board: current, voltage and loss of the RF choke, the network and the low-pass of every band at 25 W, and the toroids they need ([below](#parts-at-25-w)); after `pa25.py`, writes `fig13` and `parts25.json` |
| `coupler25.py` | 25 W board: the coupler at 25 W in ngspice, the divider to the ADC, the balance of the bridge and the load on its parts ([below](#coupler-at-25-w)); writes `fig14` and `coupler25.json` |
| `supply25.py` | 25 W board: the envelope converter and the input path at 25 W with the parts of the board ([below](#envelope-converter-and-supply-at-25-w)); after `parts25.py`, writes `supply25.json` |
| `heat25.py` | 25 W board: the heat path from each transistor through the pad and the board into the heat sink and the air, over time, and the sensor for the firmware ([below](#heat-path-at-25-w)); after `pa25.py`, writes `fig15` and `heat25.json` |
| `limits25.py` | 25 W board: what the firmware must hold against mismatch, heat and a low supply, and how fast; the stage into SWR 1.2 and 30, the drain when the drive stops, a trip through the converter ([below](#firmware-limits-at-25-w)); after the four above, writes `fig16`, `limits25.json` and the raw runs `limits25_raw.json` |
| `aircoil25.py` | 25 W board: air-core coils in place of the T106 as the series inductors of 20 m and of 11 m and 10 m: winding, Q, loss, warming and coupling, and what the stage does while the coil is not trimmed yet ([below](#air-core-series-inductors-at-25-w)); after `parts25.py`, writes `aircoil25.json` and `fig17_aircoil.png` (`--plot` only the figure) |
| `clamp25.py` | 25 W board: a clamp at the drain (a fast diode and a TVS) for when the drive stops while V_ENV is up ([below](#clamp-at-the-drain-at-25-w)); after `limits25.py`, writes `clamp25.json` |

## Running

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
# 5 W board, one stage of three BS170
.venv/bin/python sim/pa/classe.py --quick       # coarser grid, for trying out changes
.venv/bin/python sim/pa/classe.py               # full run, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py             # all bands, about 20 minutes on 3 cores
.venv/bin/python sim/pa/bands_pa.py --only 80m  # one band again, merged into the runs on disk
.venv/bin/python sim/pa/bands_pa.py --plot      # figures again from results/bands_raw.json
.venv/bin/python sim/pa/thermal.py              # heat and SWR limits, about half an hour on 3 cores
.venv/bin/python sim/pa/thermal.py --plot       # figure again from results/thermal_raw.json
.venv/bin/python sim/pa/polar_check.py          # after classe.py and bands_pa.py, a few minutes
.venv/bin/python sim/pa/limits5.py              # firmware limits at 5 W, about 15 minutes on 10 cores (ngspice)
.venv/bin/python sim/pa/limits5.py --summary    # all again from results/limits5_raw.json, a second
# 25 W board, one EPC2052 per band
.venv/bin/python sim/pa/pa25.py                 # the four stages at 25 W, about 4.5 minutes on 10 cores
.venv/bin/python sim/pa/pa25.py --plot          # figures again from results/pa25.json
.venv/bin/python sim/pa/pa25.py --design        # search the 80 m and 11+10 m networks again, about 10 minutes
.venv/bin/python sim/pa/parts25.py              # after pa25.py: the parts at 25 W, about 7 minutes on 10 cores
.venv/bin/python sim/pa/coupler25.py            # the coupler at 25 W, about a minute on 10 cores (ngspice)
.venv/bin/python sim/pa/coupler25.py --plot     # figure again from results/coupler25.json
.venv/bin/python sim/pa/supply25.py             # after parts25.py: converter and supply at 25 W, a second
.venv/bin/python sim/pa/heat25.py               # after pa25.py: heat path at 25 W, about 15 s on 6 cores
.venv/bin/python sim/pa/heat25.py --plot        # figure again from results/heat25.json
.venv/bin/python sim/pa/limits25.py             # after all of these: firmware limits, about 25 minutes on 10 cores
.venv/bin/python sim/pa/limits25.py --summary   # all again from results/limits25_raw.json, a second
.venv/bin/python sim/pa/aircoil25.py            # after parts25.py: air-core series inductors, about 25 s on 3 cores
.venv/bin/python sim/pa/clamp25.py              # after limits25.py: a clamp at the drain, about 9 minutes on 10 cores
.venv/bin/python sim/pa/clamp25.py --report     # the table again from results/clamp25.json
# both boards
.venv/bin/python sim/pa/antenna.py              # the calibration and the antenna, about 6 minutes on 8 cores
.venv/bin/python sim/pa/antenna.py --plot       # table and figure again from results/antenna.json
.venv/bin/python sim/pa/antenna.py --curves     # the stages at every load for the firmware's simulator, 4 minutes
```

`--quick` writes to `results/` too. Run the full version before committing results. After `limits25.py` or `limits5.py`
run `firmware/osw/tools/gen_limits.py`: it writes both boards' limits into the firmware, and the CI checks that they
are current. The same goes for `antenna.py --curves` and `firmware/osw/tools/gen_simpa.py`, which gives the simulator
the stages. `coupler25.py` and `limits5.py` load ngspice as a shared library: the `ngspice.dll` of KiCad 10 on
Windows, `libngspice` on Linux (package `libngspice0` or `ngspice`), or the file that `NGSPICE_LIB` names.

## The model in short

The stage of the 5 W board; the model of the 25 W board is in [Model of the 25 W stage](#model-of-the-25-w-stage).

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
turns. f0 sits above the band centre, because the power falls faster above f0 than below it. The search used the
low-pass of 10 m with 110 and 200 pF; since 28 December 2026 it has 120 and 220 pF, values that are easy to buy
([sim/filters](../filters/README.md#low-pass-of-each-band-transmit)), and the top of 10 m gives a little less.

| Band | f0 | C11x1 | C11x2 | L11x1 | C11x3 | X_L |
|---|---|---|---|---|---|---|
| 80 m | 3.80 MHz | 470 pF | 2.7 nF | 2.27 µH, 20 turns | 1.2 nF | 54 Ω |
| 40 m | 7.15 MHz | 180 pF | 1.0 nF | 1.36 µH, 15 turns | 680 pF | 61 Ω |
| 20 m | 14.26 MHz | 68 pF | 270 pF | 0.89 µH, 12 turns | 330 pF | 80 Ω |
| 10 m | 29.7 MHz | 3.3 pF | 180 pF | 0.37 µH, 7 turns | 150 pF | 69 Ω |

- **80 m** is the widest band, 8 % of its frequency. With the nominal shunt capacitance (C1101 = 390 pF) it gave
  only 4.9 W at 3.5 MHz. 470 pF lifts the lower edge to 5.0 W and lowers the drain peak by 4 V.
- **10 m:** the transistors bring most of the shunt capacitance. C1131 adds only 3.3 pF and is the trimmer: if the
  strays come out 3 pF higher than assumed, it is left out.
- The inductances are the tuned values. On the bench, each inductor is tuned to the output power by spreading or
  compressing its turns ([winding guide](../../hardware/WINDING.md)). The turns come from
  [sim/toroids](../toroids/README.md): two fewer than A_L × turns² gives, which until 28 December 2026 stood here.

## Results on every band

![Output power and drain efficiency across each band](results/fig5_bands_power.png)

At V_ENV = 11 V into 50 Ω, from the lower to the upper band edge:

| Band | Output power | Drain efficiency | Drain peak | Drain peak at SWR 2, worst case | 2nd / 3rd harmonic at the load | AM-PM at 1 V | Feedthrough at 0 V |
|---|---|---|---|---|---|---|---|
| 80 m | 5.02–5.62 W | 79.7–82.7 % | 38.1–45.6 V | 54.0 V | ≤ −67 / ≤ −103 dBc | −4.5° | −51.6 dB |
| 40 m | 5.02–5.98 W | 82.3–83.1 % | 49.6–51.3 V | 59.0 V | ≤ −72 / ≤ −110 dBc | −6.2° | −49.0 dB |
| 20 m | 5.17–5.61 W | 83.5–84.0 % | 43.4–46.4 V | 55.2 V | ≤ −72 / ≤ −112 dBc | −15.5° | −44.7 dB |
| 10 m | 4.85–6.11 W | 81.2–83.7 % | 42.0–46.5 V | 58.8 V | ≤ −76 / ≤ −114 dBc | −23.4° | −42.0 dB |
| 11 m, 10 m network | 5.62–6.00 W | 77.3–79.5 % | 35.2–38.8 V | 55.3 V | ≤ −75 / ≤ −112 dBc | −16.7° | −42.4 dB |

- Every band reaches 5 W at 11 V, 10 m up to 29.5 MHz: 6.1 W at 28.0 MHz, 5.3 W at 29.275 MHz and 4.85 W at
  29.7 MHz. The harmonics at the load are those of the stage with its own network and low-pass; the low-pass alone
  adds 40–57 dB on the 2nd harmonic ([sim/filters](../filters/README.md)).
- 11 m is receive only, and transmitting there is locked. The row shows what the stage would do on the 10 m
  network, for the countries where 27 MHz is allowed and for tests into a dummy load, from CB channel 41
  (26.565 MHz) to channel 40 (27.405 MHz).

![AM-AM and AM-PM at the centre of each band](results/fig6_bands_amam_ampm.png)

- **AM-PM grows with frequency.** The output capacitance of the BS170 changes with the drain voltage. On 80 m it
  is a small part of the shunt capacitance, on 10 m almost all of it.
- **Feedthrough** of the gate drive, likewise: 52 dB below full power on 80 m, 42 dB on 10 m.

![Drain peak into SWR 2 on each band](results/fig7_bands_mismatch.png)

- **Mismatch:** at SWR 2 the drain peak depends on the phase of the reflection, that is on the cable length. The
  worst case at 11 V is 59.0 V on 40 m and 58.8 V on 10 m, 1 V below the 60 V rating of the BS170. The firmware
  therefore lowers V_ENV per band as the measured SWR rises ([below](#heat-and-the-firmware-limits)).

## Heat and the firmware limits

The stage of the 5 W board, where its limits come from. The numbers the firmware uses are in
[Firmware limits at 5 W](#firmware-limits-at-5-w), those of the 25 W board in
[Firmware limits at 25 W](#firmware-limits-at-25-w).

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
| 10 m | 46.5 / 58.8 V | 0.38 / 1.03 W | 1.47 | 10.1 / 9.2 V | 7.7 / 6.1 V |

- **No heat sink.** Into a matched antenna each BS170 loses at most 0.38 W (10 m, hot): the junction reaches
  ≈ 82 °C at 25 °C ambient and ≈ 97 °C at 40 °C, against 150 °C allowed. SSB speech averages far less.
- **Voltage limit, always:** the firmware keeps the drain peak ≤ 54 V, 90 % of the 60 V rating. The drain peak
  follows V_ENV in proportion (the runs at 8 V agree within 4 %, on the safe side), so
  V_ENV,max = 11 V × 54 V / drain peak at 11 V, taken at the worst phase for the measured SWR. Full power goes into
  an SWR of up to 2.0 on 80 m, 1.8 on 20 m, 1.5 on 10 m and 1.3 on 40 m; at SWR 3, V_ENV is 9.2–10.3 V. Above
  SWR 3 the firmware goes down to ≈ 1 W and warns.
- **Thermal limit, for long carriers:** a continuous carrier into SWR 1.5 already takes the junction to 130 °C on
  10 m (25 °C ambient), into SWR 2 beyond 150 °C. The firmware therefore holds the stage loss P_dc − P_out at
  ≤ 1.5 W on average, 0.5 W per BS170 (100 °C at 25 °C, 115 °C at 40 °C ambient). It measures P_dc with the current
  sense U702 and VENV_SENSE, and P_out from FWD − REF of the coupler. The loss goes with V_ENV² (within 2 % at 8 V),
  so the limit lowers V_ENV gradually: at SWR 2 a continuous carrier keeps 7.7–8.7 V. SSB stays below the average,
  CW, FT8, AM and FM into a mismatch reach it.
- **U803** (MCP9700A at the transistors, read by the ADS1115) is the backstop: it lags the junction, but it catches
  what the computed loss misses, such as a hot case.

## Firmware limits at 5 W

`limits5.py` gives for the 5 W board what [`limits25.py`](#firmware-limits-at-25-w) gives for the 25 W board, so that
the one firmware protects both by the same rules: the stage at V_ENV = 11 V into 50 Ω, into SWR 1.2, 1.5, 2 and 3 at 12
phases and into SWR 30 (an open or a shorted line) at 36, at the lower edge, the centre and the upper edge of each band,
the 10 m stage from 26.565 MHz on (CB channel 41, into a dummy load) and for the loss at five more frequencies up to the
middle of 10 m, as for the 25 W board. R_on is 2.2 or 3.3 Ω, whichever is worse. Up to SWR 3 the runs agree with those
of `thermal.py`. The firmware does not know the phase of the load, so every number is the worst phase, and the worst
frequency of the band.

| | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| Drain peak at 11 V, SWR 1 / 2 / 3 / 30 | 46 / 54 / 58 / 99 V | 51 / 59 / 63 / 100 V | 46 / 55 / 60 / 104 V | 47 / 59 / 74 / 136 V |
| V_ENV that keeps the drain at 54 V, SWR 2 / 3 / 30 | 11.0 / 10.3 / 6.0 V | 10.1 / 9.4 / 6.0 V | 10.8 / 10.0 / 5.7 V | 10.1 / 8.0 / 4.4 V |
| Loss per BS170 at 11 V, SWR 1 / 2 / 3 / 30 | 0.35 / 0.97 / 1.5 / 4.7 W | 0.34 / 0.85 / 1.3 / 4.1 W | 0.28 / 0.79 / 1.3 / 4.8 W | 0.48 / 1.2 / 1.9 / 6.4 W |
| Long carrier (0.5 W per BS170), SWR 1 / 1.5 / 2 / 3 | 4.7 / 2.7 / 1.5 / 0.7 W | 4.7 / 3.3 / 2.1 / 0.9 W | 4.8 / 3.6 / 2.0 / 0.8 W | 4.5 / 2.3 / 1.3 / 0.6 W |
| 1 W into SWR 30: drain peak, loss per BS170 | 44 V, 0.9 W | 44 V, 0.8 W | 46 V, 0.9 W | 62 V, 1.3 W |
| The drive stops: drain from 50 Ω at 11 V / from SWR 30 at 11, 2 and 0.5 V | 88 / 228 / 42 / 11 V | 142 / 343 / 64 / 17 V | 201 / 497 / 97 / 26 V | 276 / 692 / 129 / 32 V |
| V_ENV below 0.5 V after D = 0, from 50 Ω / SWR 30 | 17 / 112 µs | 17 / 96 µs | 17 / 116 µs | 17 / 141 µs |

- **Drain:** it stays at 54 V or below, 90 % of the BS170's 60 V; the table's V_ENV for the SWR read is the ceiling.
  At 11 V an open or a shorted line would take it to 99–136 V, so REF sets the converter to D = 0 as on the 25 W
  board. A tuning carrier up to 0.75 W does not trip: even on CB channel 41 an open line then stays at 53 V (0.8 W until
  11 m began there, 29 December 2026). The tuning carrier is 1 W, 2 W at most, and above 0.75 W it trips beyond SWR 3.
- **Heat:** the BS170 stand free on the board, with 150 K/W and no heat sink. The firmware estimates their junction as
  T(U803) + 31.7 K/W × LP50ms(P) + 64.1 K/W × LP1s(P) + 54.3 K/W × LP30s(P), which follows the curve of the data
  sheet for a single pulse (onsemi MMBF170/D, figure 15) within −2.5 to +2.9 K/W, and holds it at 125 °C. A long
  carrier is held at 0.5 W per transistor. The loss comes from a table as on the 25 W board; on 10 m it begins up to
  18 % higher than computed at channel 41, so that the firmware's straight line lies nowhere below the loss.
- **The drive must not stop while V_ENV is up,** here either: from 5 W into 50 Ω the drain would rise to 88–283 V (the
  highest on CB channel 1), and the BS170 stands 60 V. With D = 0 first V_ENV is below 0.5 V after at most 0.14 ms,
  whatever the load. On v0.2 a reset of the Pico stopped the drive at once, with V_ENV still up; since v0.3 (28
  December 2026) the board has the delay of the drive of the 25 W board (R805, C806, U804: at least 0.38 ms).
- **Current:** at the V_ENV the drain allows, the stage draws at most 1.1–1.2 A, whatever the load; the firmware
  takes more than 1.5 A for a fault. The full scale of the sensor is 1.65 A (R703 = 0.1 Ω).
- **Coupler,** with C906 = 200 pF as on the 25 W board: FWD reads 0.15–0.17 V at 0.25 W, 0.53–0.57 V at 1 W and
  1.58–1.65 V at 5 W; REF/FWD tells SWR 2 from SWR 3 at 0.10, 0.20 and 0.31 there.
- **Supply,** with the half bridge of v0.3 (UCC27282, two IRLML0030): 5 W on 80, 40 and 20 m from 12.5 V on,
  4.6–4.7 W at 12 V and 3.5–3.6 W at 10.5 V; at the top of 10 m 4.8, 4.4 and 3.35 W. Below 10.5 V the firmware does
  not transmit.
- **5 W on 10 m:** the firmware takes 11 V as the V_ENV of 5 W there, since 28 December 2026 (before, 10.63 V). At
  11 V 29.7 MHz gives 4.85 W and 28.0 MHz 6.1 W.
- **Limits:** as those of `limits25.py` (one frequency grid, phases 10 to 30° apart, nothing computed between SWR 3 and
  30, the stage as a resistor for the converter's filter). The 10 m network rings long into SWR 30: 700 periods until
  it has settled.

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
values were retuned for 20 Ω. The band networks now load it with 18.5 Ω on 20 m (12 V) and with 17.5–18.6 Ω across
the bands (11 V), 16.3 Ω on 11 m.

| | First cut | Retuned (on the board) |
|---|---|---|
| L701 / C704 / L702 / C705 | 150 µH / 270 nF / 100 µH / 56 nF | 120 µH / 330 nF / 82 µH / 68 nF |
| Gain up to 20 kHz, 18.5 Ω | −2.0 … 0 dB | −0.46 … 0 dB |
| −3 dB frequency | 39.0 kHz | 39.0 kHz |
| Group delay at DC, variation up to 20 kHz | 14.0 µs, 4.4 µs | 11.6 µs, 0.9 µs |
| Attenuation at the 384 kHz PWM frequency | −84.1 dB | −83.9 dB |
| PWM ripple at the output | −88.3 dBc | −88.0 dBc |

Across the bands the retuned filter loses 0.43 dB (20 m) to 0.88 dB (10 m) towards 20 kHz, and its group delay
varies by 0.9 to 1.9 µs (11 m: 1.4 dB, 3.2 µs). That costs at most 0.3 dB of IMD3 (polar check below), so the filter
stays as it is.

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
| 10 m (28.85 MHz) | 17.3 Ω | −27.3 / −37.1 / −43.5 | −47.1 / −55.7 / −60.9 |

- On 80, 40 and 20 m the simulated stage is as good as the assumptions of docs/02 or better. The conclusions of
  docs/02 stay as they are.
- **10 m is the weakest band:** 5 dB above the docs/02 model after predistortion, still 53 dB below PEP. The cause
  is the AM-PM of the transistors, not the envelope filter. On 10 m the filter loaded with 20 Ω gives −47.4 dBc,
  the ideal Butterworth −47.3 dBc, and the same stage without its AM-PM −60.8 dBc.
- A more accurate calibration helps most here: the residual after predistortion scales with the model error.

## The calibration and the antenna

The self-calibration measures AM-AM and AM-PM into a dummy load. `antenna.py` computes, for both boards, what its
predistortion is worth when the antenna is not 50 Ω. The stage runs into SWR 1.5 and 2 at eight angles of the
reflection, with the V_ENV that gives 25 W into 50 Ω (5 W board: 11 V). Two tones then go through the complete chain,
with the Si5351 at 16 000 null-synchronous updates per second (S3 of docs/02). Every calibration is wrong by 10 %. IMD3
in dBc, from the best angle to the worst:

| Board, band | Dummy load | SWR 1.5 | SWR 2 | Calibrated at the antenna, SWR 1.5 | SWR 2 |
|---|---|---|---|---|---|
| 25 W, 80 m | −49 | −50 to −37 | −49 to −35 | −51 to −47 | −52 to −45 |
| 25 W, 40 m | −50 | −48 to −35 | −45 to −34 | −51 to −47 | −50 to −46 |
| 25 W, 20 m | −48 | −52 to −35 | −49 to −33 | −49 to −47 | −49 to −46 |
| 25 W, 10 m | −45 | −46 to −33 | −45 to −29 | −47 to −44 | −48 to −43 |
| 5 W, 80 m | −49 | −50 to −42 | −49 to −40 | −50 to −47 | −50 to −46 |
| 5 W, 40 m | −48 | −48 to −41 | −48 to −38 | −50 to −46 | −50 to −46 |
| 5 W, 20 m | −46 | −48 to −38 | −50 to −36 | −47 to −45 | −47 to −44 |
| 5 W, 10 m | −43 | −46 to −34 | −46 to −31 | −45 to −42 | −46 to −41 |

![IMD3 on every band into the dummy load, into SWR 1.5 and 2, and calibrated again at the antenna](results/fig18_antenna.png)

Every point is one angle.

- **A calibration made into the dummy load fits only there.** At the worst angle the 25 W board is left with −33 to
  −37 dBc into SWR 1.5 and −29 to −35 dBc into SWR 2, instead of −45 to −50 dBc. That is about what ordinary
  transceivers do (an Elecraft KX2 −36 dBc, a QMX −34 dBc), and not what this radio is after.
- **Why:** the antenna bends the phase of the stage. On 28.25 MHz it turns by 6 to 20° between the peak and
  V_ENV = 1 V, instead of 15°, and the firmware takes off the 15° of the dummy load. The delay of the envelope filter
  moves as well, since the stage draws another current: by up to 8 µs, which alone would still give −65 dBc.
- **Calibrated at the antenna the transmitter is clean again,** within 5 dB of the dummy load: −43 dBc or better on the
  25 W board, −41 dBc on the 5 W board.
- **So the calibration follows the antenna.** The boards have what it takes: while transmitting, the receiver hears the
  own signal through the tap. Since 29 December 2026 the firmware learns the stage from the speech itself
  ([how](../../firmware/osw/README.md#the-calibration-follows-the-antenna)). In the simulator, which takes its stages
  from this calculation, two seconds of speech bring the worst angle of SWR 2 back to −44 dBc or better on the 25 W
  board and to −41 dBc on the 5 W board. An antenna tuner helps too, since it keeps the stage near 50 Ω.
- CW, FT8, FT4, WSPR, FM and SSTV have a constant envelope; none of this concerns them.
- **The power** changes with the angle too, in every mode: from the V_ENV for 50 Ω an antenna of SWR 2 takes 0.6 to 1.9
  times the power on the 25 W board (15 to 48 W towards the antenna) and 0.7 to 1.7 times on the 5 W board (3.3 to
  8.5 W; `results/antenna_curves.json`). Since 29 December 2026 the firmware takes V_ENV back to the power set
  ([how](../../firmware/osw/README.md#the-power-towards-the-antenna)).
- **The model:** one frequency per band (3.7, 7.1, 14.175 and 28.25 MHz) and fixed loads; that the firmware may lower
  V_ENV into a mismatch is left out. On the 25 W board 100 Ω across the 1.1 nH between the drain and the network damp
  their ringing, as about 40 mΩ in series would at 300 MHz. With the 2 mΩ of `pa25.py`, chosen for an upper estimate of
  the drain peaks, it hardly dies away and puts ripples of several degrees on the phase; power and efficiency are the
  same either way.

## Limits

- The BS170 is a parametric model, not a SPICE device model. Coss(v), the switching time and the feedthrough are
  fitted or assumed. On the board the radio measures AM-AM and AM-PM itself through its receiver.
- Power and efficiency are computed with R_on = 2.2 Ω. A hot junction raises R_on, which lowers both somewhat;
  `thermal.py` takes 3.3 Ω for the loss.
- Inductors with constant Q and no core saturation. The FT50-61 choke carries ≈ 0.6 A DC at 12 V, roughly 47 mT in
  the core: a fifth of the saturation flux density of #61 material.
- **Strays at the drain node** are assumed to be 7 pF. On 10 m that is an eighth of the whole shunt capacitance.
  The layout keeps them small (LAYOUT.md of the board), and C1131 trims them.
- **Relay contacts** are not in this model: about 10 nH each, on 10 m 1.9 Ω in series with the network. Tuning
  L1131 takes that up (its turns spread by about 3 % more).
- Other layout parasitics are not included: the inductance of the drain loop and the source connections adds to
  the series inductance and shifts the tuning. LAYOUT.md of the board describes how to keep them small.

## 25 W for board v0.3

`pa25.py` computes the transmitter of the 25 W board, polar on all four bands. The question came from
[HISTORY.md](../../HISTORY.md) (15 December 2026); on 21 December 2026 the owner chose the transistor, the driver and
the heat sink. The 5 W board has none of this.

**Result:** one EPC2052 (EPC, gallium nitride) with one LMG1020 (TI) per band gives at least 25.2 W at V_ENV = 11 V on
80, 40 and 20 m and 25–29 W from 26.565 to 28.7 MHz, at 80–91 % drain efficiency, with the stages as routed
([below](#transistor-and-driver)). Above 28.7 MHz the 11 V are too little (19 W at 29.7 MHz): there the firmware lets
V_ENV rise to 12.6 V, for 25 W up to the end of the band ([the top of 10 m](#the-top-of-10-m)). The networks of 80 m and
of 11 m and 10 m are weighted to the segments used most ([below](#where-the-bands-are-used)). With a 25 W carrier the
transmitter makes at most 7.4 W of heat on 80 m, 4.7 W on 40 m, 4.1 W on 20 m and 7.1 W on 11 m and 10 m, each at the
lower edge of the band; of it the transistor itself loses 3.7, 1.1, 0.5 and 3.2 W. It draws 2.1–2.3 A at 13.8 V. The CB
channels 41 to 80, below that edge, take more ([below](#cb-channels-41-to-80)). IMD3
after predistortion: −62, −57, −51 and −50 dBc. At 5 W, the power of the first tests, the heat is 1.2–2.2 W. Two
CSD19538Q3A per band, the proposal of 20 December, make more heat on every band (8.4, 5.7, 5.7 and 9.8 W) and more
distortion.

### Model of the 25 W stage

- **Stage:** as on the board: V_ENV up to 11 V (12.6 V at [the top of 10 m](#the-top-of-10-m)) → RF choke (3 µH) →
  transistor → network of the band → low-pass of the band with the values of the 5 W board → 50 Ω. The 10 m stage also
  transmits on 11 m (26.565–27.405 MHz, the CB channels 41 to 80 and 1 to 40, into a dummy load once JP203 is cut), so
  its band runs from 26.565 to 29.7 MHz here.
- **Transistors:** from the curves of the datasheets instead of a switch: channel current against gate and drain
  voltage, C_oss and C_rss against the drain voltage, gate charge, gate resistance, lead inductances, reverse
  conduction (a body diode in the CSD19538Q3A; the EPC2052 has none and conducts backwards from about 2 V on).
  R_DS(on) is 1.6 times its value at 25 °C, for a channel at about 100 °C. The EPC2052's C_oss curve gives 13.9 nC
  of Q_oss at 50 V, its datasheet 13 nC.
- **Gate drive:** a voltage source with edges of 1 ns (LMG1020) or 1.5 ns (ISL55110) behind the resistance of the
  gate loop; the source inductance is common to the gate and the drain loop. So the model shows when a gate no longer
  follows and when the drain current kicks it. For the EPC2052 the gate loop, the gate resistance and the inductance
  from the drain to the shunt capacitors are those of the routed board (`LAYOUT`, [below](#transistor-and-driver)).
- **Steady state:** found directly with Newton's method on a single RF period; `classe.py` and `bands_pa.py` integrate
  60 periods and more. The EPC2052 takes steps of 0.05 ns at the edges.
- **Networks:** 80 m and 11 m + 10 m weighted to the segments used most ([below](#where-the-bands-are-used));
  40 m and 20 m searched for the least loss with at least 25 W at 11 V from edge to edge. Capacitors from E12.
- **Envelope filter and IMD:** computed as for the board, the filter scaled to the lower DC load.
- **Cross-check:** `--netlist` writes the stage as an ngspice netlist. With the CSD19538Q3A, ngspice agreed within
  0.3 % in power, 0.1 points in efficiency and 0.5 % in the drain peak at six operating points
  (20 December 2026). The netlist of the EPC2052 has not been run in ngspice yet.

### Transistor and driver

| | 1 × EPC2052 with LMG1020 | 2 × CSD19538Q3A with ISL55110 |
|---|---|---|
| Transistor: maker, package | EPC, bumped die 1.5 × 1.5 mm | TI, SON 3.3 × 3.3 mm |
| Each: R_DS(on) at 25 °C; C_iss, C_oss at 50 V | 10 mΩ at 5 V; 441, 195 pF | 51 mΩ at 10 V; 346, 71 pF |
| Driver | TI LMG1020, 5 V, WCSP 0.8 × 1.2 mm | Renesas ISL55110, 8 V |
| Heat at a 25 W carrier, 80 / 40 / 20 / 11+10 m | **7.4 / 4.7 / 4.1 / 7.1 W** | 8.4 / 5.7 / 5.7 / 9.8 W |
| of it the transistors | 3.7 / 1.1 / 0.5 / 3.2 W | 4.7 / 1.7 / 1.4 / 4.9 W |
| of it the gate drive | 0.1 / 0.2 / 0.3 / 0.6 W | 0.3 / 0.5 / 1.0 / 1.9 W |
| IMD3 at 25 W PEP, predistorted | −62 / −57 / −51 / −50 dBc | −61 / −54 / −49 / −47 dBc |

With TO-220 transistors 10 m is the problem (computed on 20 December 2026): four IRF510 make 17.7 W of heat
there, and an IRF530N does not work at all.

![Output power and drain efficiency across each band](results/fig9_pa25_bands.png)

![Heat at a 25 W carrier, by part](results/fig10_pa25_heat.png)

The heat is that of the whole transmitter (transistors, driver, network with low-pass, envelope converter) at the least
favourable of the segments in the table [below](#where-the-bands-are-used) that the networks are weighted to: on every
band its lower edge, on the fourth band CB channel 1. At the centre of each band the stage with the EPC2052 makes 4.4,
4.2, 3.9 and 4.8 W.

- **Gate loop with a Kelvin source:** the return of the driver goes to the source bumps 2 and 3 next to the gate on a
  track of its own, so the gate loop shares only 0.05 nH with the drain current (0.2 nH without it, an assumption).
  Without the Kelvin source and with 2.5 Ω, the gate overshot to 7.1 V on 80 m (the EPC2052 is rated for 6 V), and
  into SWR 3 the drain peaked at 115 V (with the 80 m network before the weighting).
- **The stages as routed** (`LAYOUT` in `pa25.py`, 23 December 2026; before, the model assumed 1 nH in the gate loop
  and 0.3 nH from the drain to the shunt capacitors): 3.1 nH in the gate loop (11+10 m 4.1 nH, the mean of its two
  branches), 1.1 nH from the drain to the first row of shunt capacitors, and in OUTH and in OUTL 4.7, 3.9, 2.7 Ω and
  two 5.6 Ω in parallel, 5.3, 4.5, 3.3 and 3.4 Ω with the driver's outputs and the tracks. 11+10 m has no shunt
  capacitors and keeps 0.3 nH: its 1.1 nH add to the series inductor, which is tuned on the bench. The gate peaks at
  5.25 V on 80 m and at 5.1 V on the other bands with the driver at 5 V (5.6 V into SWR 3 on 80 m at 5.2 V, the most
  the L78M05 gives; rated 6 V). The drain rings with the 1.1 nH: 56, 64, 51 and 46 V into 50 Ω, 77, 89, 75 and 67 V
  into SWR 3 at 11 V, against 48–52 and 67–69 V before. At the bottom of 80 m the transistor loses 3.73 W at a 25 W
  carrier instead of 3.49 W, 0.06 W of it from the slower edges of 4.7 Ω. Newton's method settles these stages less
  well: residuals up to 8 × 10⁻³ (20 m, into SWR), against at most 3 × 10⁻³ before, so the peaks there are
  uncertain by about 1 %.
- **Driver:** the speed of the driver hardly matters, the gate loop sets the edges. The UCC27611 would do as well on
  80 to 20 m, but its 5 V regulator is rated for 50 mA and the gate takes about 90 mA on 10 m. The LMG1025-Q1 works
  like the LMG1020 at twice the price.
- **Relays:** not at the drain. At the bottom of 80 m the transistor switches on before the drain has swung down to zero
  and discharges the shunt capacitor: 12.9 A rms flow between the drain and the network. A relay there (8 nH with both
  contacts in parallel, an assumption) would raise the drain peak with a matched load from 56 to 69 V on 80 m and from
  64 to 68 V on 40 m. So every band has its own transistor, driver and network, and the relays sit on the 50 Ω side.
- **Envelope converter:** 22 µH / 1.5 µF / 15 µH / 330 nF with film capacitors, and the 89 nF of RF bypass at the chokes
  (20 nF in the first build). It reaches 42.5 kHz (−3 dB) and takes 82–83 dB off the 384 kHz (80–81 dB in the first
  build); up to 20 kHz its gain stays between −1.3 and +0.2 dB. It delivers up to 3.5 A and loses 1.1–1.3 W with 30 V
  transistors of 15 mΩ (an assumption). F101 of the 5 W board holds 1.5 A, too little.
- **Heat path:** with a 25 W carrier the transistor loses up to 3.7 W at the bottom of 80 m and 3.2 W at the lower
  edge of 11 m. To stay at 125 °C in 40 °C of ambient it may have 23 and 26 K/W to the air; EPC gives 74 K/W on 1 in²
  of copper. So the board gets a heat sink on top of the four transistors: 20.7–21.5 K/W, 122 and 115 °C at the
  junction on the routed board ([heat path](#heat-path-at-25-w)).
- **Mismatch:** heat is the limit, not voltage. Even at 11 V into SWR 3 the drain peaks stay below 89 V of the rated
  100 V (and the 90 V `limits25.py` allows), but the transistor loses up to 23 W on 80 m and 22 W on 11 m and 10 m.
  As it may lose 3.5 W in a long carrier ([heat path](#heat-path-at-25-w)), V_ENV goes down to 6.6–11 V at SWR 1.5
  and to 5.3–8.8 V at SWR 2
  ([firmware limits](#firmware-limits-at-25-w)).
- **Tolerances** (one at a time, at 11 V; on the fourth band at CB channel 41 and at the centre, as 29.7 MHz
  gives 19 W at 11 V anyway): the series inductor sets the power, as at 5 W, and is tuned on the bench: 5 % more leave
  18.7–20.0 W at the upper edge of 80, 40 and 20 m and 22.7 W at the centre of 10 m; 5 % less raise the loss of the
  transistor at the lower edge to 6.9 W on 80 m and 6.5 W on 11 m (and give 24 W at 29.7 MHz). C_oss at the maximum of
  the datasheet (1.5 times) leaves the untuned stage 22.9 W at the upper edge of 20 m and raises the loss on channel
  41 from 4.5 to 5.5 W. A threshold at the maximum of the datasheet (1.1 V above the typical value) leaves
  21.6 W on channel 41 and raises the loss there to 5.3 W; on the other bands it costs less than 0.5 W and
  leaves 24.7 W at the upper edge of 20 m. Inductors with Q 100 instead of 150: 23.9–24.7 W at the upper edges. The
  supply of the driver (4.75–5.25 V), the gate resistors (±25 %) and edges of 2 ns change the power by 0.8 W at most.

### The stage with one EPC2052

| Band | Output power at 11 V | Drain efficiency | Drain peak, 50 Ω / SWR 3 | DC load | AM-PM at 1 V | IMD3 uncorrected / predistorted | Predistorted, 5 W board |
|---|---|---|---|---|---|---|---|
| 80 m | 25.9–34.4 W | 80.6–90.1 % | 56.0 / 77.4 V | 3.3 Ω | −0.7° | −44.8 / −62.4 dBc | −62.9 dBc |
| 40 m | 26.1–28.6 W | 87.9–90.0 % | 63.6 / 88.5 V | 3.9 Ω | −5.8° | −37.4 / −57.3 dBc | −61.0 dBc |
| 20 m | 25.2–28.9 W | 90.3–90.7 % | 50.8 / 74.5 V | 4.0 Ω | −10.2° | −31.0 / −51.0 dBc | −52.1 dBc |
| 11 m and 10 m | 18.9–29.3 W | 80.2–89.9 % | 45.9 / 70.3 V | 3.5 Ω | −11.0° | −30.1 / −49.8 dBc | −47.1 dBc |

AM-PM and IMD at 3.55, 7.1, 14.175 and 27.185 MHz; at 28.25 MHz IMD3 is −26.9 / −47.1 dBc. The output power on the
fourth band runs from 18.9 W at 29.7 MHz to 29.3 W near 27.4 MHz.

| Band | Shunt C | Series C (blocks DC) | Series L | Output C |
|---|---|---|---|---|
| 80 m | 2.7 nF | 33 nF | 680 nH | 3.3 nF |
| 40 m | 820 pF | 22 nF | 388 nH | 1.5 nF |
| 20 m | 330 pF | 10 nF | 188 nH | 820 pF |
| 11 m and 10 m | 4.7 pF | 4.7 nF | 94.7 nH | 390 pF |

On 11 m and 10 m the C_oss of the transistor (about 200 pF at 50 V) is the shunt capacitance; the 4.7 pF are a place
for tuning.

![AM-AM, AM-PM, drain peak and loss of the stage](results/fig11_pa25_stage.png)

### Where the bands are used

The networks of 80 m and of 11 m and 10 m are weighted to the segments used most, as the owner decided on
21 December 2026: the bottom of 80 m with CW and FT8, 11 m, and 28.0–28.5 MHz. `--design` searches them for the least
heat at a 25 W carrier, averaged over the frequencies of the table with their weights, the loss of the transistor
counted twice. At 11 V every frequency must give 25 W, except 29.0 and 29.7 MHz, which need 20 W and have a quarter
of the weight. 40 m and 20 m are narrow; their networks of 20 December stay. The network of 11 m and 10 m stayed as it
was when the low-pass behind it got 120 and 220 pF instead of 110 and 200 pF on 28 December 2026 (parts that are easy
to buy, [sim/filters](../filters/README.md#low-pass-of-each-band-transmit)): 11 m runs a little cooler since, and
29.0 MHz gives 23.3 instead of 25.1 W, 29.7 MHz 18.9 instead of 19.5 W.

| Band | MHz | Weight | Output power at 11 V | Transistor at 25 W | Heat at 25 W | Transistor at 5 W | Heat at 5 W | Junction at 25 W, room at 40 °C |
|---|---|---|---|---|---|---|---|---|
| 80 m | 3.5 | 2 | 29.2 W | 3.73 W | 7.42 W | 0.73 W | 1.74 W | 122 °C |
| | 3.55 | 3 | 30.5 W | 2.62 W | 6.31 W | 0.52 W | 1.54 W | 99 °C |
| | 3.6 | 2 | 32.9 W | 1.49 W | 5.15 W | 0.30 W | 1.29 W | 76 °C |
| | 3.65 | 1 | 34.4 W | 0.71 W | 4.36 W | 0.14 W | 1.13 W | 59 °C |
| | 3.7 | 1 | 33.3 W | 0.36 W | 4.03 W | 0.07 W | 1.06 W | 52 °C |
| | 3.8 | 1 | 25.9 W | 0.42 W | 4.06 W | 0.10 W | 1.08 W | 53 °C |
| 40 m | 7.0 | | 28.6 W | 1.07 W | 4.70 W | 0.20 W | 1.24 W | 69 °C |
| | 7.1 | | 28.1 W | 0.49 W | 4.16 W | 0.09 W | 1.13 W | 56 °C |
| | 7.2 | | 26.1 W | 0.28 W | 3.96 W | 0.05 W | 1.08 W | 52 °C |
| 20 m | 14.0 | | 28.9 W | 0.49 W | 4.07 W | 0.09 W | 1.20 W | 57 °C |
| | 14.175 | | 27.7 W | 0.28 W | 3.92 W | 0.05 W | 1.16 W | 52 °C |
| | 14.35 | | 25.2 W | 0.25 W | 3.95 W | 0.04 W | 1.17 W | 52 °C |
| 11 m | 26.565 | 0 | 26.6 W | 4.28 W | 8.05 W | 1.01 W | 2.46 W | 125 °C at 20.6 W |
| | 26.965 | 2 | 28.1 W | 3.22 W | 7.09 W | 0.75 W | 2.20 W | 115 °C |
| | 27.185 | 2 | 28.8 W | 2.65 W | 6.57 W | 0.62 W | 2.07 W | 103 °C |
| | 27.405 | 2 | 29.3 W | 2.13 W | 6.08 W | 0.50 W | 1.95 W | 93 °C |
| 10 m | 28.0 | 2 | 28.9 W | 1.02 W | 5.04 W | 0.27 W | 1.71 W | 70 °C |
| | 28.25 | 2 | 27.9 W | 0.71 W | 4.77 W | 0.21 W | 1.65 W | 63 °C |
| | 28.5 | 2 | 26.6 W | 0.50 W | 4.59 W | 0.16 W | 1.60 W | 59 °C |
| | 29.0 | 0.5 | 23.3 W | 0.27 W at 23.3 W | 4.19 W at 23.3 W | 0.11 W | 1.56 W | 54 °C at 23.3 W |
| | 29.7 | 0.5 | 18.9 W | 0.16 W at 18.9 W | 3.57 W at 18.9 W | 0.10 W | 1.58 W | 52 °C at 18.9 W |

![11 m and 10 m: the carrier the heat allows; the loss of the transistor at 25 W across each band](results/fig12_pa25_segments.png)

- **11 m and 10 m:** with a 25 W carrier the transistor loses 3.2 W on CB channel 1, against 5.7 W with the
  network searched for 25 W from edge to edge; in exchange 29.0 MHz gives 23.3 W at 11 V and 29.7 MHz 18.9 W. The heat
  path allows 3.5 W in a long carrier with the room at 40 °C ([heat path](#heat-path-at-25-w)): 25 W everywhere up
  to 28.7 MHz, on 11 m as well, and above it with a V_ENV of up to 12.6 V ([the top of 10 m](#the-top-of-10-m)).
- **80 m:** the network must give 25 W up to 3.8 MHz, so its best point stays near the top of the band. At 3.5 MHz
  the transistor still switches on before the drain has swung down to zero and loses 3.7 W at a 25 W carrier, more
  than the 3.5 W of a long carrier with the room at 40 °C: there a long carrier keeps 23.3 W (25 W with the room at
  25 °C, and speech is not affected).
- **At 5 W** (the first tests, and the power of the 5 W board) the whole transmitter makes at most 1.7, 1.2, 1.2 and 2.2 W
  of heat on 80, 40, 20 and 11+10 m, of it the transistor at most 0.8 W (CB channel 1). The driver loses as much
  as at 25 W, as it switches the same gate: 0.6 W on 11 m and 10 m. IMD3 after predistortion at 5 W PEP is 3.5–7 dB
  lower than at 25 W: −66 dBc on 80 m, −61 dBc on 40 m, −55 dBc on 20 m, −57 dBc on 11 m and −53 dBc at 28.25 MHz.

### CB channels 41 to 80

The German channels 41 to 80 lie below channel 1, from 26.565 to 26.955 MHz. When the network was searched, 11 m began
at channel 1. Since 29 December 2026 the firmware transmits on all 80 with the same lock ([CB
channels](../../firmware/osw/README.md#cb-channels)), so everything is computed from channel 41 on. No part changes:

| 25 W board, at 25 W into 50 Ω | Channel 41 | Channel 1 |
|---|---|---|
| Output power at 11 V | 26.6 W | 28.1 W |
| V_ENV, drain efficiency | 10.7 V, 80.1 % | 10.4 V, 82.7 % |
| Loss of the transistor, heat in all | 4.3 W, 8.1 W | 3.2 W, 7.1 W |
| Current from 13.8 V | 2.4 A | 2.3 A |
| A long carrier, the room at 40 °C | 20.6 W, held at 125 °C | 25 W, 115 °C |

Speech averages an eighth of the carrier and keeps 25 W PEP on every channel. A long carrier in a warm room, FM above
all, the firmware takes back a little on channel 41, less with every channel up, and from about channel 71 on not at
all. The [firmware limits](#firmware-limits-at-25-w) begin at channel 41.

### Parts at 25 W

`parts25.py` takes the waveforms of the stage at the V_ENV of a 25 W carrier (up to 12.6 V at the
[top of 10 m](#the-top-of-10-m), since 28 December 2026) at every frequency of the
[table of segments](#where-the-bands-are-used), into 50 Ω and into SWR 2 and 3 at every phase, with the same V_ENV
(before the firmware takes it back). A carrier (FT8, CW, tuning) is the hardest case; speech averages an eighth of it.
The inductors lose I²X/Q with Q 150. A toroid may rise by 25 K in free air, to stay at 65 °C in 40 °C of air in the
case: iron powder held above 80 °C loses Q and inductance for good, and a core takes about two hours to reach its
temperature (J. Cox, Micrometals,
[Iron Powder Core Selection for RF Power Applications](https://ok1if.hamqth.com/PIXANC/iron_powder_cores_for_rf_applications_app_note.pdf); the loss a
core sheds for 25 K is its volume times figure G of the note). The capacitors lose I²·ESR with 30 mΩ for one C0G
capacitor in 1206 (an assumption).

| Part, at a 25 W carrier | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| RF choke, 3 µH: direct current, 50 Ω / SWR 3 | 3.1 / 6.6 A | 2.7 / 5.2 A | 2.7 / 5.4 A | 2.9 / 6.8 A |
| RF choke: flux | 0.91 µVs | 0.49 µVs | 0.24 µVs | 0.13 µVs |
| Shunt C: value, current | 2.7 nF, 12.6 A | 820 pF, 6.5 A | 330 pF, 1.5 A | 4.7 pF, 0.04 A |
| Shunt C: peak voltage, 50 Ω / SWR 3 | 45 / 61 V | 48 / 63 V | 48 / 64 V | 52 / 70 V |
| Series C: current, 50 Ω / SWR 3 | 3.4 / 6.9 A | 3.0 / 6.1 A | 3.1 / 6.2 A | 2.9 / 6.7 A |
| Series L: reactive power, loss | 186 VA, 1.24 W | 158 VA, 1.05 W | 163 VA, 1.09 W | 150 VA, 1.00 W |
| Output C: value, current 50 Ω / SWR 3 | 3.3 nF, 3.2 / 7.0 A | 1.5 nF, 2.8 / 5.9 A | 820 pF, 3.0 / 6.5 A | 390 pF, 2.7 / 6.6 A |
| Low-pass L2, L4, L6: reactive power, loss each | 56–64 VA, 0.38–0.42 W | 59–71 VA, 0.39–0.47 W | 58–60 VA, 0.38–0.40 W | 70–97 VA, 0.47–0.65 W |
| Low-pass C1, C3, C5, C7: current | 0.7–1.6 A | 0.8–1.7 A | 0.7–1.5 A | 0.8–2.0 A |
| Low-pass and output C: peak voltage, 50 Ω / SWR 3 | 63 / 137 V | 65 / 133 V | 62 / 128 V | 68 / 151 V |

![Loss of each inductor and current in each capacitor at a 25 W carrier](results/fig13_parts25.png)

- **Inductors:** every series inductor of the networks carries 150–186 VA and loses 1.0–1.2 W. On the T68 of the 5 W
  board it would rise by 42–50 K; it needs a core the size of a T106 (1.4 W for 25 K; on 11+10 m a T94 would do since
  the change of the low-pass). The low-pass inductors carry 56–97 VA and lose 0.38–0.65 W each: the T37 of the 5 W
  board would rise by 46–71 K, to 86–111 °C in 40 °C of air, the T50 of 80 m by 28–31 K. A T68 keeps them below 25 K,
  except L1232 at the very top of 10 m (0.65 W, 30 K). With the Q of the real windings, about 100 on 10 m instead of
  the 150 taken here, the coils there get warmer: up to 1.0 W and 43 K ([sim/toroids](../toroids/README.md#loss)).
  The note's "power rating" for 25 K of core loss agrees (material 2 at 1 MHz: 26 VA for a T37, 49 for a T50, 88 for a
  T68, 160 for a T94, 236 for a T106).
- **Capacitors:** into 50 Ω the low-pass sees up to 68 V, but into SWR 3 at the same V_ENV up to 151 V on C5 of 10 m and
  128–137 V on C5 of the other bands: the C0G 100 V of the 5 W board are too little there, 200 V are needed. (With a
  load of R and C nothing in the model sets the DC level of the network behind the series capacitor, and Newton's method
  left offsets of up to 110 V there; on the board it is 0, and `parts25.py` takes it out since 23 December
  2026. Before, it had given up to 160 V on the output capacitor of 40 m.) The series and output capacitors carry
  2.7–3.4 A rms (6–7 A into SWR 3), 0.3 W in one 1206: two in parallel. The shunt capacitor of 80 m carries 12.6 A rms
  at the bottom of the band and that of 40 m 6.5 A, from the discharge at turn-on ([above](#where-the-bands-are-used))
  and the ringing of the 1.1 nH of the routed strip after it (8.7 and 4.7 A with the 0.3 nH assumed before); there
  the transistor sees peaks of 39 and 17 A, within its 74 A for 300 µs pulses. One 1206 would lose 4.8 W on 80 m: the
  four in parallel there lose 0.30 W each, the three of 40 m 0.14 W each.
- **RF choke:** 2.7–3.1 A of direct current with a 25 W carrier, up to 6.8 A into SWR 3 at the same V_ENV. The
  FT50-61 of the 5 W board (15 turns, made for 0.7 A) would see 19 Oe at 3.1 A, beyond the 15 Oe at which Fair-Rite gives
  61 material 2500 G ([data sheet](https://fair-rite.com/61-material-data-sheet/)). Iron powder takes it: carbonyl iron reaches its highest
  permeability at about 3000 G (the note above), and a T68-2 with 23 turns (3.0 µH) carries 480 G of direct flux at
  7 A and 20 G of RF flux on 80 m.
- **Limits:** Q 150 for every inductor; a larger core has a higher Q, so the losses are upper estimates. The discharge
  of the shunt capacitor rings with the 1.1 nH of the routed strip (0.3 nH on 11+10 m) and the 2 mΩ of the model;
  real capacitors and tracks damp it more, so the currents of the shunt capacitors are upper estimates as well.

### Air-core series inductors at 25 W

`aircoil25.py` checks air-core coils in place of the T106 for the series inductors of 20 m (188 nH) and of 11 m and
10 m (94.7 nH), option 35 of 21 December 2026. An air coil has no core that warms or ages, but its field is not held
inside as in a toroid. Single-layer coils of enamelled copper wire lie on the board with their axis along the lane, at
most 15 mm across and 26 mm long, the turns at least 1.25 wire diameters apart so that they can be spread and
squeezed. Inductance from Nagaoka's coefficient (Wheeler's formula as modified by Weaver), AC resistance from the skin
effect times the proximity factor of R. G. Medhurst (H.F. resistance and self-capacitance of single-layer solenoids,
1947), both as in [VK3CPU's coil calculator](https://miguelvaca.github.io/vk3cpu/inductor.html); the current of a
25 W carrier from `parts25.py`, the Q at the upper edge of the band.

| At a 25 W carrier | 20 m: 188 nH, 3.1 A | 11 m and 10 m: 94.7 nH, 2.9 A |
|---|---|---|
| T106 at Q 150 (`parts25.py`) | 1.09 W | 1.00 W |
| Wire 1.0 mm | 4 turns, 13.5 mm across, 10 mm long: Q 200, 0.82 W | 3 turns, 13 mm, 11 mm: Q 236, 0.63 W |
| Wire 1.5 mm | 5 turns, 13 mm across, 18 mm long: Q 234, 0.70 W | 3 turns, 13 mm, 11.5 mm: Q 289, 0.52 W |
| Wire 2.0 mm | 6 turns, 12.5 mm across, 26 mm long: Q 252, 0.65 W | 4 turns, 12.5 mm, 22.5 mm: Q 318, 0.47 W |
| Wire 1.5 mm: warming in the middle, at the pads | 25 K, 9 K | 18 K, 8 K |

- **Loss:** with 1.5 mm wire an air coil loses 0.70 W on 20 m and 0.52 W on 11+10 m instead of the 1.09 and 1.00 W
  of the T106: 0.4–0.5 W less with a carrier, 0.05 W less in speech, which averages an eighth of it. The Q 150 of
  the T106 is taken on the safe side; with a few turns of thick wire it may be higher, and the gain smaller.
- **Warming:** the wire as a fin that makes its loss along its length, with 12 W/m²K to the air and 40 K/W from each
  pad through the board (both assumptions). Copper and its enamel take far more; there is no core to age.
- **Field:** the coil in the next lane, 30 mm away and parallel, couples with k = 0.8 %: at 25 W it induces 0.4–0.8 V
  in the idle network. The ground plane 1 mm under the coil lowers L by 3 % (5 mm: 1.3 %) and takes 0.01 W. The leads
  add a few nH, 5 % on 10 m. The tuning takes all of this up. What the open field does to the
  heat sink, the low-pass bank and the receiver nearby is not computed. The T106 does not keep it inside either, as
  stood here until 28 December 2026: with its two or three turns it couples into the next lane with k = 1.2 %
  ([sim/toroids](../toroids/README.md#coupling-between-the-coils)).
- **Tuning:** as with the T106, to the power at V_ENV = 11 V across the band, with the radio's own readings into a
  dummy load. Spreading or squeezing the turns moves the inductance of an air coil further, and so does a touch: a
  drop of glue after tuning.
- **Decision (the owner, 21 December 2026):** the T106 stays. The air coils would save about 0.4 W of heat per band in
  a carrier and next to nothing in speech, against an open field in a dense layout and a tuning that moves with every
  touch. They stay a fallback if the T106 runs warmer than computed.

**On the pads of the T106.** The T106-17 of L1131 is hard to get ([parts](../../hardware/osw-25w/PROCUREMENT.md)), so
since 28 December 2026 `aircoil25.py` also looks for a coil that fits the two pads of the T106 as they are, 7.62 mm
apart, with holes of 1.2 mm that take a wire of 1.0 mm: wound on a drill, the turns spread until the ends stand over the
pads. Inductance from Neumann's integral over the wire with its leads, the coil 2 mm above the ground plane, which
counts through its mirror image; for the bare coil it agrees with Nagaoka within 1.4 %. The drill that comes nearest, in
steps of 0.5 mm:

| Turns | 20 m: 188 nH | 11 m and 10 m: 94.7 nH |
|---|---|---|
| 2 | 20 mm, the largest tried: 113 nH, too little | 17.5 mm: 94 nH, Q 259, 0.58 W |
| 3 | 17.5 mm: 185 nH, Q 217, 0.75 W | **11 mm: 96 nH, Q 228, 0.66 W** |
| 4 | 12.5 mm: 192 nH, Q 178, 0.92 W | 7.5 mm: 92 nH, Q 194, 0.77 W |
| 5 | 9.5 mm: 194 nH, Q 139, 1.17 W | 6 mm: 99 nH, Q 147, 1.02 W |

So **3 turns on an 11 mm drill stand in for the T106-17**: at the same loss (0.63 W with 2 turns on the T106-17,
[sim/toroids](../toroids/README.md#turns)), without a core and without a change of the board. The coil is 8.6 mm long
and 13 mm across. In the hand it reads 99 nH, on the board 96 nH, between 93 and 101 nH if its turns are spread to
2.8 mm or pushed to 2.2 mm from middle to middle. 2 turns would lose less, but they stand 20 mm high. How to wind it:
[winding guide](../../hardware/WINDING.md#l1131-without-the-t106-17). A T68-6 with 3 turns, the core of the low-passes,
reaches 94 nH too, but at 1.4 W and a Q of 103: for a first try, not for a long carrier. A T106-6 cannot replace it: 2
turns give at least 110 nH on the board.

**Wound without a meter,** L1131 comes out within about 10 %: half a millimetre across is 6 nH, 0.3 mm from turn to turn
4 nH. What the first `cal sweep` then finds, computed with the stage of `pa25.py` at the V_ENV that gives 5 W with the
right coil:

| L1131 | Power at 28.0 / 28.85 / 29.7 MHz against the right coil | Efficiency there | The transistor loses at most | Drain peak at most |
|---|---|---|---|---|
| 15 % too little | +0.6 / +1.8 / +2.7 dB | 72 / 80 / 84 % | 1.6 W | 18 V |
| 5 % too little | +0.5 / +0.9 / +1.1 dB | 84 / 88 / 88 % | 0.5 W | 20 V |
| right | | 87 / 89 / 88 % | 0.3 W | 20 V |
| 5 % too much | −0.8 / −1.1 / −1.1 dB | 89 / 89 / 88 % | 0.1 W | 20 V |
| 15 % too much | −2.8 / −3.3 / −3.3 dB | 88 / 86 / 82 % | 0.2 W | 18 V |

So nothing breaks, the protection stays quiet (it trips 6 dB below the design), and 5 % are about 1 dB, which the radio
sees clearly: the coil is trimmed in the radio, without a meter. Too much inductance only costs power, too little heats
the transistor, at 25 W with 7 W if 15 % are missing: begin with the turns a little too close, and with the sweep at
5 W.

### Coupler at 25 W

`coupler25.py` runs the Bruene coupler of the sheet RF out in ngspice: T901 as two coupled inductors (FT37-43 with
350 nH per turn², one turn and ten, k 0.99), the 1N5711 as a SPICE diode with typical values, L901 with 5 Ω and 3 pF,
and the filters to the ADC. A source of 50 Ω gives the forward power; the load sets the reflection, SWR 1.2–3 at
eight phases. A run lasts 400 µs, by then the detectors have settled within 0.1 %.

| FWD at the ADC into 50 Ω, 3.5–29.7 MHz | 0.1 W | 0.25 W | 0.5 W | 1 W | 5 W | 25 W | 34 W | 3.3 V at |
|---|---|---|---|---|---|---|---|---|
| 5 W board until v0.2, C906 180 pF: R904/R906 4.7 kΩ straight to the ADC | 0.06–0.07 V | 0.17–0.19 V | 0.33–0.36 V | 0.57–0.62 V | 1.68–1.77 V | 4.23–4.40 V | 5.01–5.19 V | 16–17 W |
| 25 W board: R904/R906 10 kΩ, 10 kΩ to ground at the ADC, C906 200 pF | 0.021–0.024 V | 0.069–0.077 V | 0.14–0.15 V | 0.25–0.27 V | 0.77–0.80 V | 1.97–2.02 V | 2.33–2.38 V | 63–65 W |

Below 1 W the diodes' knee takes most of the voltage: a quarter of a watt gives 0.07 V, not the 0.13 V that the
square root of the power would give from 1 W. The firmware's table (`lim_fwd_w`, `lim_fwd_v`) has these points too,
for the analyser (0.5 to 1.2 W) and FT8 at low power.

| The bridge at 25 W | 80 m, 3.5 MHz | 40 m, 7.1 MHz | 20 m, 14.175 MHz | 11 m, 27.185 MHz | 10 m, 29.7 MHz |
|---|---|---|---|---|---|
| Directivity into 50 Ω, C906 180 pF (the first value) | 21.7 dB | 26.5 dB | 27.5 dB | 25.6 dB | 25.2 dB |
| Directivity into 50 Ω, C906 200 pF | 29.5 dB | 52.8 dB | 34.7 dB | 28.0 dB | 27.2 dB |
| REF/FWD into SWR 1.5 (\|Γ\| 0.2), every phase, 180 pF | 0.05–0.27 | 0.08–0.19 | 0.09–0.17 | 0.08–0.18 | 0.07–0.18 |
| REF/FWD into SWR 1.5, every phase, 200 pF | 0.10–0.21 | 0.12–0.15 | 0.11–0.15 | 0.09–0.17 | 0.09–0.17 |

| Load | REF/FWD at 25 W | REF at the ADC, 1 W | 5 W | 25 W |
|---|---|---|---|---|
| 50 Ω | 0.003–0.018 | 0–0.2 mV | 0.7–4.0 mV | 6–37 mV |
| SWR 1.2 | 0.01–0.10 | 0.1–2.0 mV | 1.4–28 mV | 11–196 mV |
| SWR 1.5 | 0.09–0.21 | 2.7–11 mV | 28–106 mV | 168–426 mV |
| SWR 2 | 0.23–0.36 | 16–39 mV | 120–223 mV | 441–715 mV |
| SWR 3 | 0.41–0.54 | 57–92 mV | 267–380 mV | 0.80–1.08 V |

At 25 W over every phase and the five frequencies; at 1 and 5 W at 3.5 and 29.7 MHz, the ends of the range (40 and
20 m lie between them, 11 m transmits into a dummy load and is not tuned).

![FWD at the ADC; REF/FWD into SWR 1.5 with C906 180 and 200 pF; REF at the ADC](results/fig14_coupler25.png)

- **Divider:** with the 4.7 kΩ of the 5 W board FWD reaches the 3.3 V of the ADC at 16–17 W; at 25 W it would be 4.2–4.4 V,
  above the supply of the pin. R904/R906 10 kΩ with 10 kΩ to ground at the ADC halve the voltage: 2.0 V at 25 W,
  full scale at 63–65 W, room for the 34 W the stage gives at 11 V and for the forward power into a mismatch. The
  detectors then work into 6.7 kΩ instead of 10 kΩ; with the smaller voltage sample of C906 200 pF their voltage at
  25 W falls from 4.4 to 4.0 V.
- **Balance:** the bridge is balanced when the voltage sample equals the current sample into 50 Ω:
  R901/10 = 50 Ω · C905/(C905 + C906), which with C905 10 pF and 24 Ω gives C906 = 198 pF. The 180 pF of the first design leave
  22–28 dB of directivity, 200 pF (E24) give 27–53 dB; both boards have them since 28 December 2026. L901 (100 µH) takes 1/(ω²L) = 21 pF from C906 at 3.5 MHz, so 80 m stays
  the weakest band. The firmware's calibration with a dummy load removes the residual into 50 Ω, but not the error
  that depends on the phase of the load: into SWR 1.5 on 80 m the ratio reads 0.10–0.21 instead of 0.05–0.27.
- **Load on the parts:** R901 and R902 carry the current of the secondary: 0.12 W each at 25 W into 50 Ω, 0.14, 0.17,
  0.21 and 0.26 W into SWR 1.2, 1.5, 2 and 3. That is too much for the 0805 of the 5 W board (0.125 W); a 2512 (1 W) carries
  it with room. The line through T901 carries 0.71 A rms into 50 Ω and 1.05 A into SWR 3; the antenna sees 75 V peak
  (C905 is rated 200 V, R907 dissipates 28 mW). The 1N5711 see at most 16 V in reverse at 70 W (rated 70 V).
- **What the firmware sees:** at 25 W the readings of SWR 1.5 (at most 0.21) and SWR 2 (at least 0.23) do not overlap
  on any band or phase, nor do those of SWR 2 (at most 0.36) and SWR 3 (at least 0.41): the power limits can trust
  them. The diodes compress small signals: at 1 W, where the [tuning run](../tuner/README.md#the-tuning-run) measures,
  SWR 1.2 gives 0.1–2.0 mV at the ADC (one step of the 12-bit ADC is 0.8 mV) and SWR 1.5 2.7–11 mV. At 5 W SWR 1.5
  gives 28–106 mV, but the residual of a matched load (0.7–4 mV) still overlaps SWR 1.2 (1.4–28 mV). The tuner can
  search coarsely at 1 W, finish at 5 W once the SWR is below 3, and stop at the least REF; SWR 1.1 cannot be told
  from a match.
- **Limits:** T901 with a constant A_L of 350 nH per turn², the value of the FT37-43 at low frequency; at HF the
  43 material is lossy and its permeability falls, which the model leaves out. No strays of the layout, no
  capacitance of the winding or of the resistors. The bench decides C906: 180, 200 and 220 pF are the steps to try.

### Envelope converter and supply at 25 W

The converter of the 5 W board is made for 0.5 A: SOT-23 transistors, 1 A inductors, a shunt of 0.1 Ω that the
INA180A1 turns into 2 V/A (full scale 1.65 A), a 1.5 A fuse and an SS34 against reverse polarity. At a 25 W carrier the stage draws
2.7–3.1 A ([parts](#parts-at-25-w), the RF choke), into SWR 3 at the same V_ENV 5.2–6.8 A until the firmware takes
V_ENV back. `supply25.py` computes the buck with the parts of the 25 W board, at 12, 13.8 and 16 V of input:

| Place | On the 25 W board | Data sheet |
|---|---|---|
| Half-bridge Q701, Q702 | 2 × Nexperia PSMN7R5-30YLD, N-channel, LFPAK56 (with leads) | 30 V, 7.5 mΩ; Q_G 5.5 nC at 4.5 V, 11.3 nC max at 10 V, Q_GD 1.7 nC (distributor listings) |
| Driver U701 | TI UCC27282, SOIC-8, supply from +VIN through R706 (47 Ω), about 0.5 V below it, with the TVS D702 SMAJ15A (Würth 824500151) against surges (first proposed: 10 Ω and a 15 V Zener) | 5.5–16 V (20 V max), inputs switch at about 2 V and 1 V (3.3 V logic), bootstrap diode on chip, input interlock |
| L701, L702 | Würth WE-HCI 74435582200 (22 µH) and 74435571500 (15 µH) | 7 and 9 mΩ; 10 % less inductance at 5.5 and 10.75 A, 30 % at 18 and 14 A |
| C704, C705 | Würth film capacitors, 1.5 µF PP (890273326007CS) and 330 nF PET (890273425001CS) (first proposed: 1.8 µF and 390 nF) | with the 89 nF at the chokes (20 nF in the first build) the filter stays within −1.7 and +0.1 dB up to 20 kHz and falls by 3 dB at 42.5 kHz and by 80–83 dB at 384 kHz (pa25.py) |
| R703 | 20 mΩ in 2512 (1 W): 0.4 V/A at I_PA, full scale 8.25 A | |
| F101 | Littelfuse 2920L500/16MR, 2920; second source Bourns MF-LSMF500/16X-2, the same values | holds 5.0 A at 20 °C, 4.15 A at 40 °C, 3.3 A at 60 °C; 16 V; trips at 10 A |
| Q101 (D101 on the 5 W board) | P-channel MOSFET Infineon IPD50P04P4L-11, DPAK, instead of the SS34; gate to ground through 10 kΩ, a 12 V Zener from gate to source | −40 V, 10.6 mΩ |

| At a 25 W carrier | 12 V | 13.8 V | 16 V |
|---|---|---|---|
| Loss of the converter: transistors, driver, inductors, shunt | 0.77 W | 0.83 W | 0.92 W |
| Input current, with 0.4 A for the rest of the radio | 3.03 A | 2.69 A | 2.38 A |
| Ripple current into the input capacitors | 1.1 A | 1.4 A | 1.5 A |
| Into SWR 3 at the same V_ENV, briefly: converter loss, input current | 2.7 W, 6.5 A | 2.8 W, 5.7 A | 2.9 W, 5.0 A |

- **Converter:** 0.72–0.83 W on every band at 25 W from 13.8 V (0.66–0.92 W from 12 to 16 V), less than the 1.1–1.3 W
  that the [stage](#the-stage-with-one-epc2052) assumes, so its heat stays an upper estimate. On 80 m at 13.8 V
  (10.1 V, 3.1 A): 0.19 W in the shunt, 0.16 W in the inductors, 0.15 W of gate drive, 0.11 W of conduction in the
  transistors, 0.11 W for their output charge and recovery, 0.08 W in the edges, 0.04 W in the dead time. The ripple
  of L701 is 0.29–0.32 A peak to peak, C704 carries 0.04–0.13 A rms. The input needs ceramic capacitors right at the
  half-bridge for 1.5 A rms (3.3 A for the moments into SWR 3): four of 10 µF 25 V X7R in 1210, C101 behind them.
- **Inductors:** at 6.8 A L701 lies between its 10 % point (5.5 A) and its 30 % point (18 A); the soft saturation of
  the core takes a little more than a tenth of its inductance for the milliseconds into SWR 3.
- **Current measurement:** 0.4 V/A; the SWR 3 current gives 2.73 V. R703 dissipates 0.19 W at 25 W and 0.93 W for
  the moments into SWR 3. The ADS1115 reads I_PA every few milliseconds; the fast protection is FWD and REF at the
  ADC of the RP2350 ([coupler](#coupler-at-25-w)). A trip in hardware would need the EN pin, which the UCC27282 has
  only in its VSON-10 package, or gates in HI and LI.
- **Input path:** at 3 A the SS34 would lose 1.5 W in its SMA case and F101 (1.5 A) would trip. The P-channel MOSFET
  loses 0.12 W hot at 13.8 V, the polyfuse 0.18 W, the contact of the DC jack J101 0.22 W (Würth 694106301002: rated
  5 A, 30 mΩ; the screw terminal J102 is rated 10 A). The plug on the cable has to carry the current too: the Lumberg
  1633 02, a common one of 5.5/2.1 mm, is rated 3 A, which a 25 W carrier needs from 12 V; the Same Sky PP3-002A 6 A.
  Into SWR 3 the input draws 5–6.5 A for milliseconds, far below the 10 A at which F101 trips. Its 16 V equal the top of
  the input range; the TVS D102 clamps above that. The driver gets a clamp of its own because D102 lets a surge reach
  26 V and the UCC27282 is rated 20 V: through R706 (47 Ω) such a surge drives about 0.2 A into the TVS D702, which holds
  it below 19 V.
- **Supply:** 13.8 V for 5 A, or a 4S LiFePO4 battery whose BMS gives that much.
- **Limits:** the transistor values come from distributor listings (Nexperia's data sheet could not be fetched); Q_OSS
  and Q_rr (10 nC each), the 5 ns edges of the switch node, the heating of R_DSon by 1.5 times, the 0.5 V that R706
  drops (about 10 mA for the driver) and the 0.4 A for the rest of the radio are assumptions. Check them at the
  schematic.

### Heat path at 25 W

![Junction against the loss of the transistor, and its rise after a step of the loss](results/fig15_heat25.png)

`heat25.py` follows the heat of each transistor to the air, with the parts of the heat sink of the 25 W board. Board and heat
sink are finite volumes on one grid: the top copper; the inner and bottom copper with the FR4; the base of the heat
sink, whose fins pass the heat to the room as the maker's thermal resistance says. The pad over each die has a finer
axisymmetric grid. Each die is a column of silicon from the junction at the bumps to its top (R_thJC 2 K/W), and
from the junction to the board R_thJB 15 K/W, shared by the nine bumps, of which only the five source bumps sit on
the ground copper. The geometry is that of the placed board (22 December 2026): the four dies lie in a row along the
97 mm of the profile, 2.67, 33.17, 63.67 and 74.63 mm from its left end (40, 80, 11+10 and 20 m, so that the hot
stages of 80 m and 11+10 m sit in the middle), 2 mm inside its rear edge, which faces the networks; each driver sits
2.3 mm to the right of its die. Three spacers stand between the stages (20.7, 51.2 and 87.0 mm), two at the front
corners of the heat sink.

| Place | On the board | Data sheet |
|---|---|---|
| Heat sink | Fischer Elektronik SK 04, 37.5 mm long, black anodised; on the four dies, fins up through the lid | 97 × 25 mm, base 4 mm; 2.8 K/W at 37.5 mm, 2.4 K/W at 50 mm ([Fischer](https://katalog.fischerelektronik.de/web_fischer/en_GB/heatsinks/A01/Standard%20extruded%20heatsinks/PR/SK04_/index.xhtml)) |
| Pad | Würth WE-TGF 40115005, 0.5 mm, a piece of 4 × 4 mm on each die | 5 W/(m·K), 35 Shore C, 7 kV/mm, −50 to +150 °C; for 10–30 % compression ([data sheet](https://www.we-online.com/components/products/datasheet/40115005.pdf)) |
| Spacers | five Würth WA-SMST 9774010960R (through-hole, 3.3 mm hole) with M3 × 6 screws from below: three between the stages, two at the front corners | steel, tin plated; 1.0 mm high, as the SMD version WA-SMSI 9774010360 that the heat path was first computed with ([data sheet of the WA-SMSI](https://www.we-online.com/components/products/datasheet/9774010360RX.pdf)); KiCad's footprint `Mounting_Wuerth_WA-SMST-3.3mm_H1mm_9774010960` |
| Transistor | EPC2052, its top at source potential | R_thJC 2 K/W, R_thJB 15 K/W, 685 µm high ([data sheet](https://epc-co.com/epc/Portals/0/epc/documents/datasheets/EPC2052_datasheet.pdf)) |

| | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| Junction to room, per watt in the transistor | 20.7 K/W | 21.5 K/W | 20.8 K/W | 20.7 K/W |
| Junction at a 25 W carrier, room at 25 / 40 °C | 107 / 122 °C | 54 / 69 °C | 42 / 57 °C | 100 / 115 °C |
| Loss for 125 °C at the junction, room at 25 / 40 °C | 4.6 / 3.9 W | 4.4 / 3.7 W | 4.5 / 3.8 W | 4.4 / 3.7 W |
| Board beside the driver, room at 40 °C | 74 °C | 58 °C | 55 °C | 81 °C |

Before the placement, with the dies 24.25 mm apart and the drivers 4.5 mm in front of them, the model gave 20.6–21.0
K/W and 116 °C on 80 m and 11+10 m; the placed board is 0.2–1.6 K warmer at a 25 W carrier, and the drivers, now
beside their dies, run 6–8 K warmer.

- **Pad:** over the die it is 0.375 mm thick, 25 % compression (spacer 1.0 mm, 0.06 mm of solder under it, die
  0.685 mm high). It has 24.3 K/W, of which 5.3 K/W are the contact resistance (0.1 K·cm²/W on each side, an
  assumption); the heat spreads in the pad beyond the edge of the die, a 1.5 mm square alone would give 33 K/W. Two
  thirds of the heat go through the pad, one third through the bumps into the board. Without the pad the heat sink
  hardly helps: 58–61 K/W, against 64–67 K/W without the heat sink.
- **Tolerances:** at 30 % compression (0.35 mm) 20.0–20.8 K/W, at 10 % (0.45 mm) 23.0–23.9 K/W, with three times
  the contact resistance 23.6–24.5 K/W; the loss allowed at 40 °C then lies between 3.2 and 4.0 W. The height of the spacer alone may
  be 0.1 mm off, as much as the whole range of 10–30 %, so the gap is checked at assembly (below).
- **What else matters little:** a heat sink of 50 mm gains 0.3 K/W, 2 oz outer copper 1.3 K/W; spacers only at the
  corners change it by −0.7 K/W (40 m, next to a corner) to +0.1 K/W.
- **Limit for the firmware:** in a long carrier the transistor may lose 3.5 W with the room at 40 °C (`P_LIMIT` of
  `pa25.py`), 4 W at 25 °C, for 125 °C at the junction (rated 150 °C). A 25 W carrier stays below it on every band but
  the bottom of 80 m and the [CB channels from 41 on](#cb-channels-41-to-80): at the lower edge of 80 m and on channel 1
  the transistor loses 3.7 and 3.2 W and reaches 122 and 115 °C with the room at 40 °C. At 3.5 MHz the heat path itself
  allows 3.9 W there; the limit of 3.5 W, set by the position that allows the least, keeps a long carrier at 23.3 W when
  the room is at 40 °C. This assumes the air in the case 15 K above the room and the fins in the room air; with the fins
  inside a closed case the junction runs 11 K hotter. The fins therefore stand in the cutout of the lid, and vent slots
  in the front wall of the case right in front of the heat sink feed their channels with room air (decided on 22
  December 2026, [layout guide](../../hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026)).
- **Over time:** after a step of the loss the junction rises by 1.1 K per watt within 1 ms, 5.1 K/W within 10 ms and
  15 K/W within 0.1 s, as die, pad and the copper around them warm up; the heat sink adds about 3.7 K/W with a time
  constant of about 3 minutes. Into SWR 3 the transistor loses about 22 W at the V_ENV of a 25 W carrier on 80 m
  (23 W at 11 V): 25 K in the first millisecond, 38 K in two. From 122 °C the firmware must take V_ENV back within a
  millisecond; an open or shorted line leaves it 0.08–0.12 ms, and a trip through the converter needs about 35 µs
  ([firmware limits](#firmware-limits-at-25-w)).
- **Sensor:** U803 sits on the ground copper 2 mm beyond the front edge of the heat sink, in the middle of the row
  (x 223.5, y 147.5 mm on the board). It rises 1.9–2.1 K per watt of whichever transistor, so the firmware estimates
  the junction as T(U803) + 19 K/W × the loss of the transistor (18.6–19.6 K/W in the model; 19.6 only at the 40 m
  position, whose transistor loses about 1 W). With the pad as computed the estimate is never below the junction: in
  a long carrier it is 0.7–3.5 K high, as U803 sees more of the warm air of the case, and after a step of the loss it
  stays at least 0.35 K/W above the junction while the heat sink warms up (80 m and 11+10 m). A pad at the end of its
  window (10 % compression, or three times the contact resistance) adds 2.3–3.0 K/W, up to 10.5 K at 3.5 W, which
  the estimate does not see; that stays within the 25 K between the design limit and the rating. Between the
  networks, at the rear edge of the heat sink, the sensor would read 2.2–3.2 K/W depending on the band.
- **Driver:** on 11 m and 10 m the drive takes 0.6 W: 0.25 W in the LMG1020, 0.15 W in each 2.7 Ω resistor, 0.08 W
  in the gate inside the transistor. The board beside the driver reaches 81 °C with the room at 40 °C, the LMG1020
  about 9 K more (Ψ_JB 38 K/W, [data sheet](https://www.ti.com/lit/ds/symlink/lmg1020.pdf)), below its 125 °C. A
  2.7 Ω resistor in 0402 (0.063 W) or 0603 (0.1 W) does not stand 0.15 W: in OUTH and in OUTL two 5.6 Ω 0603 in
  parallel (0.075 W each, and half the inductance), or one 0805 of 0.25 W.
- **Assembly:** measure the spacers before soldering and use those of 0.95–1.05 mm. Before the heat sink goes on,
  measure the height of every spacer and every die above the board: the difference must be 0.35–0.45 mm. Below
  0.35 mm an M3 shim washer of 0.1 mm (DIN 988, 3 × 6 mm) on the spacer corrects it; above 30 % compression the pad
  presses harder on the die (EPC recommends at most 50 psi, about 0.34 MPa, on GaN dies:
  [AN012](https://epc-co.com/epc/Portals/0/epc/documents/application-notes/How2AppNote012%20-%20How%20to%20Get%20More%20Power%20Out%20of%20an%20eGaN%20Converter.pdf))
  and loses silicone oil. The base must be flat within about 0.05 mm across the dies: check it with a steel ruler and
  lap it on abrasive paper on glass if needed. The M3 × 6 screws come from below through the spacers into threads
  cut in the base, with a washer on the ground ring under the board. They hold only the heat sink: the board has
  its own holes beside it ([in the case](../../hardware/osw-25w/README.md#fastening-in-the-case)). The anodising
  insulates, the threads cut into the base do not: the screws put the heat sink at ground.
- **Limits:** the contact resistance, the copper cover and the vias, the convection in the case, the factor 1.2 for
  fins pointing up and the weight of the profile are assumptions. The die heats evenly over its area; the hot spots
  of the channel are not in the model. At the first long carrier on 11 m, compare U803 and the heat sink with the
  model.

### Firmware limits at 25 W

![Long carrier against SWR, time to 150 °C after a sudden mismatch, the junction during a trip, and the drain when
the drive stops](results/fig16_limits25.png)

`limits25.py` computes the stage at V_ENV = 11 V (and the upper edge of 10 m at 12.6 V, [the top of 10
m](#the-top-of-10-m)) into SWR 1.2 and 30 at 12 phases, at the lower edge, the centre and the upper edge of each band
(of the fourth: CB channel 41, 28.33 and 29.7 MHz), and around the worst phases of SWR 30 at phases 7.5° apart; SWR 30
stands for an open or a shorted line. SWR 1.5, 2 and 3 come from `pa25.py`, at the same points. It also lets the drive
stop for good in the steady state and follows the drain for 3 µs. With the [heat path](#heat-path-at-25-w), the
[coupler](#coupler-at-25-w) and the [converter](#envelope-converter-and-supply-at-25-w) it gives what the firmware must
hold. The firmware does not know the phase of the load, so every limit takes the worst phase. It reads FWD and REF on
the ADC of the RP2350, fast; I_PA, VIN_SENSE, TEMP_PA (U803) and VENV_SENSE on the ADS1115, at most 860 samples a second
for all four.

| | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| Long carrier at SWR 1 / 1.2 / 1.5 / 2 / 3, worst frequency of the band | 23 / 13 / 7.4 / 3.8 / 1.7 W | 25 / 22.5 / 17 / 7.4 / 2.9 W | 25 / 22 / 18 / 10 / 3.4 W | 21 / 12.5 / 7.2 / 3.7 / 1.7 W |
| The same at the centre of the band | 25 / 25 / 22 / 8.4 / 2.9 W | 25 / 24 / 20 / 12 / 4.1 W | 25 / 24 / 19 / 14 / 5.3 W | 25 / 24 / 20 / 9.6 / 3.1 W |
| Open or shorted line at 11 V: loss, drain peak | 75 W, 118 V | 51 W, 122 V | 51 W, 104 V | 77 W, 116 V |
| Sudden mismatch in a long 25 W carrier: junction at 150 °C after, at SWR 2 / 3 / 30 | 3.9 / 1.7 / 0.12 ms | 64 / 17 / 2.0 ms | 69 s / 24 / 2.3 ms | 3.4 / 1.3 / 0.08 ms |
| Trip from an open or shorted line, D = 0 after 2 / 35 / 100 µs: junction at most | 129 / 138 / 148 °C | 74 / 80 / 86 °C | 62 / 68 / 75 °C | 133 / 142 / 152 °C |
| V_ENV after D = 0 there: half / 2 V / 0.5 V after | 28 / 59 / 105 µs | 16 / 40 / 82 µs | 16 / 40 / 81 µs | 30 / 60 / 107 µs |
| The drive stops: drain from 25 W into 50 Ω / from SWR 30 at 11, 2 and 0.5 V | 119 / 542 / 119 / 32 V | 142 / 662 / 122 / 30 V | 159 / 749 / 160 / 47 V | 199 / 558 / 120 / 30 V |
| Tuning: loss at 1 W into SWR 30, at 5 W into SWR 3 | 2.9 W, 4.5 W | 1.9 W, 2.4 W | 2.0 W, 2.2 W | 4.1 W, 6.0 W |

- **Long carriers:** up to SWR 3 the drain stays at 89 V or below (88.5 V on 40 m, within the 90 V that `limits25.py`
  allows); the heat sets the limit, and it takes power back as soon as the load is not matched. At the lower edges of 80
  m and 11 m, where the stage runs hottest, a long carrier keeps at least 12.5–13 W at SWR 1.2, 7.2–7.4 W at SWR 1.5 and
  3.7–3.8 W at SWR 2, at the worst phase; in the middle of the bands 19–22 W at SWR 1.5. At 3.5 MHz even a matched load
  keeps only 23 W with the room at 40 °C ([heat path](#heat-path-at-25-w)), on CB channel 41 21 W. Speech averages an
  eighth of the carrier and keeps 25 W PEP. The loss falls with V_ENV to the power 1.9–2.0: at the limit of SWR 3 the
  transistor loses 3.1–3.8 W instead of 3.5 W.
- **An open or shorted line:** at 11 V the transistor loses 51–77 W at the worst phase, and its drain swings to 104–122
  V (40 m: 122 V at 7.0 MHz, 80 m 118 V, 11 m 116 V), above the 100 V of the data sheet. The EPC2052 allows 120 V in
  pulses of up to 5 ms, 10,000 of them at 150 °C: at 11 V the 40 m stage passes that by 2 V, at the V_ENV of a 25 W
  carrier (10.8 V) it stays at 119 V. The ringing at the drain is damped in the model only by its 2 mΩ and the
  transistor, so these peaks are upper estimates; the trip ends them within about 45 µs (below). From a long 25 W
  carrier with the room at 40 °C the junction reaches 150 °C after 0.12 ms on 80 m and 0.08 ms on CB channel 41 and
  after 2.0–2.3 ms on 40 m and 20 m; at SWR 3 after 1.3–24 ms. The gate stays between −1.1 and 5.4 V (rated −4 and 6 V).
  At some phases (8, 12, 33 and 15 of 57–66 on 80, 40, 20 and 11+10 m) the stage does not settle into the period of the
  drive, not even after 150 periods; there the drain reaches at most 106 V, the gate 5.8 V at one phase on 28.3 MHz, and
  on 80 m and 20 m the loss reaches its worst there (75 and 51 W over the 3 µs after the run-in), which the numbers
  above include.
- **The drive must not stop while V_ENV is up.** GaN has no avalanche, and when the transistor stays off, the RF choke
  drives its current on into the drain. From a 25 W carrier into 50 Ω the drain then reaches 119 V on 80 m, 142 V on 40
  m, 159 V on 20 m and 199 V on CB channel 41, 205 V on channel 1 (the worst of four points in the period at which the
  drive stops); from an open or shorted line at 11 V 542–749 V, at 2 V still 119–160 V, at 0.5 V 30–47 V. So the drive
  stops only once V_ENV is below 0.5 V: at the end of every transmission, in a trip, before a band relay or a relay of
  the tuner switches, and before the Si5351 is set anew.
- **Trip:** through the converter, not through the drive. The firmware sets the converter to D = 0 (its low-side
  transistor on), and the stage, still driven, draws V_ENV down through the filter: at an open or shorted line to half
  in 16–30 µs, to 0.5 V in 81–107 µs; then the drive stops. If D = 0 comes 2, 35 or 100 µs after the fault, the junction
  reaches at most 129–133, 138–142 or 148–152 °C on 80 m and 11 m, from a long carrier at 40 °C of room (rated 150 °C),
  and the drain stays above 100 V for that time plus 4.3 µs (20 m) to 8.8 µs (11 m). The firmware is fast enough
  if it checks every sample of REF, not blocks of audio: behind the RC filters of the detectors (about 50 µs, C909 and
  C910) REF passes 0.38 of FWD (SWR 3 at 25 W) about 26 µs after the line opens; with the sampling and the PWM about 35
  µs. A comparator is not needed.
- **Reset of the RP2350:** R205 pulls PA_EN_N high at once and stops the drive, while R701 and R702 stop the converter:
  V_ENV is still up, and from a 25 W carrier the drain reaches 119–205 V. So the drive runs at least 0.38 ms
  longer than the converter (0.8 ms typical, 1.9 ms at most): PA_EN_N reaches the drivers through R805, C806 and the
  Schmitt trigger U804. A clamp at the drain (a fast diode and a TVS to V_ENV) would also cover a drive that fails, such
  as the 5 V of the drivers, but only into a matched load ([below](#clamp-at-the-drain-at-25-w)); the owner decided
  against it.
- **A shorted transistor or a lost drive:** if FWD falls below half of what V_ENV gives into 50 Ω, the converter goes
  to D = 0 at once, as in a trip. Up to SWR 3 FWD stays above 0.68 of that value; a transistor that fails as a short
  would otherwise draw up to about 73 A from a battery until I_PA is read, with the rule 45–47 A for 0.1 ms
  ([clamp](#clamp-at-the-drain-at-25-w)).
- **Junction estimate:** T(U803) + 5.3 K/W × LP10ms(P) + 11.7 K/W × LP50ms(P) + 2.0 K/W × LP5s(P), three first-order
  low-passes of the loss P of the transistor that follow `heat25.py` within −0.4 to +0.8 K/W from 1 ms on. The firmware
  holds the estimate at 125 °C by taking V_ENV back. P comes from the table in `limits25.json` (`table`: the loss at 11
  V at the worst phase, at three frequencies and six SWR, times (V_ENV / 11 V)²), an upper bound. Between the three
  frequencies the firmware draws a straight line. From CB channel 41 to the middle of 10 m the loss bends above it, by
  up to 7 % at SWR 3 (by up to 5 % above the table that began at channel 1, until 29 December 2026). So the script
  computes five frequencies in between (`LINE_F`), and the table begins as much higher at channel 41 (up to 12 %) as the
  line needs to lie above all of them. The measured P_dc − P_out less the loss of the network (V_ENV × I_PA, FWD and
  REF) may lower it where it is smaller by more than its error of about 2 W.
- **SWR from the coupler:** REF/FWD at the ADC tells SWR 1.5, 2 and 3 apart: thresholds 0.22 and 0.38 at 25 W, 0.15
  and 0.31 at 5 W, 0.05 and 0.18 at 1 W, between them by FWD. Below 0.086 at 25 W the load is better than SWR 1.5.
  FWD reads 0.07 V at 0.25 W, 0.14–0.15 V at 0.5 W, 0.25–0.27 V at 1 W, 0.77–0.80 V at 5 W and 1.97–2.02 V at 25 W;
  full scale at 63–65 W.
- **Supply:** the converter gives at most 0.94 × (V_in − I_in × 71 mΩ) − I × 49 mΩ (the low-side transistor on for 100
  ns of each period to refill the bootstrap capacitor, an assumption), with V_in at the DC jack and the 71 mΩ of the
  jack, the fuse and the reverse-polarity transistor. 25 W on every band from 12.5 V on (above 28.7 MHz from up to
  13.7 V on, [the top of 10 m](#the-top-of-10-m)), 24.6–25 W at 12.0 V, 22.6–23.7 W at 11.5 V, 20.6–21.7 W at 11 V and
  18.8–19.8 W at 10.5 V. The firmware reads VIN_SENSE while transmitting, which sits behind those 71 mΩ, and caps V_ENV
  at 0.94 × VIN_SENSE − I × 49 mΩ; below 10.5 V and above 16 V (F101) it does not transmit.
- **Tuning:** at 1 W the transistor loses at most 4.1 W even into an open or a short, with at most 27 V at the
  drain, so the coarse search may meet any load. At 5 W it loses up to 6.0 W into SWR 3 but 10–20 W into SWR 30:
  the fine steps at 5 W only below SWR 3. Before a relay of the tuner switches, V_ENV goes to 0 and then the drive
  stops: switching under power is a sudden open line each time.
- **Limits:** the worst of 12 phases 30° apart, around the worst of SWR 30 7.5° apart, at three frequencies per
  band; between SWR 3 and 30 nothing is computed. The four stops lie a quarter period apart, and the drain is
  followed for 3 µs after them. The filter of the converter is taken as linear, with the stage as a resistor
  (V_ENV / I_DC at the worst phase of SWR 30: 0.9–1.3 Ω; into 50 Ω, 3.2–3.9 Ω, V_ENV falls faster). The settling
  of the detectors comes from their R and C, not from a simulation.

### The top of 10 m

One fixed network covers 26.565 to 29.7 MHz. At V_ENV = 11 V it gives 25 W up to 28.75 MHz, then 23.3 W at 29.0 and
18.9 W at 29.7 MHz, where the transistor has room: it loses 0.16 W there and 3.6 W at 26.965 MHz. So the ceiling of
V_ENV rises at the top of the band (approved by the owner on 28 December 2026; `V_TOP` in `pa25.py`): 11 V up to the
middle of the band at 28.33 MHz, from there in a straight line to 12.6 V at 29.7 MHz. Only the firmware changes, no part
and no copper. `limits25.py` computes the stage there:

| MHz | V_ENV at most | Carrier | From the converter | Drain efficiency | At the DC jack it needs |
|---|---|---|---|---|---|
| 28.5 | 11.2 V | 27.6 W | 2.75 A | 89.6 % | 12.3 V |
| 28.75 | 11.5 V | 27.4 W | 2.66 A | 89.9 % | 12.6 V |
| 29.0 | 11.8 V | 27.0 W | 2.55 A | 89.9 % | 12.9 V |
| 29.3 | 12.1 V | 26.2 W | 2.41 A | 89.8 % | 13.2 V |
| 29.7 | 12.6 V | 25.2 W | 2.24 A | 89.6 % | 13.7 V |

- **Supply:** with less at the jack the converter sets the limit, as on every band: at 29.7 MHz 22.7 W from 13.0 V,
  21.0 W from 12.5 V and 19.3 W from 12.0 V, no less than before.
- **Mismatch:** at 29.7 MHz and 12.6 V the transistor loses at most 0.6, 1.1, 2.8 and 6.9 W into SWR 1.2, 1.5, 2 and 3,
  its drain reaches 57, 60, 64 and 69 V. That is less than the stage takes at the lower edge of 11 m (6.4 to
  22.5 W) and on 40 m (89 V). In a long carrier V_ENV goes back to 8.9 V at SWR 3.
- **An open or shorted line:** 68 W and 104 V at most, against 77 W on 11 m and 122 V on 40 m at 11 V. With D = 0 after
  35 µs the junction reaches 131 °C, and the drain falls below 100 V 4.8 µs later.
- **The drive must not stop** here either: 172 V from the carrier into 50 Ω (205 V on 11 m), and 802 V from an open or
  shorted line (749 V on 20 m), if the drive went while V_ENV is up. U804 and the order of the firmware prevent it as on
  every band.
- **The firmware** scales the loss at 11 V with the square of V_ENV and the drain voltage with V_ENV. Against the stage
  computed at 12.6 V the drain voltage is right within 2 %; the loss comes out 1 to 8 % too high from SWR 1.5 on, the safe
  side, and 0.12 W too low at SWR 1.2.
- **Settling:** of the 66 points at 12.6 V, 7 settle only to 1–7 × 10⁻³, and 3 into SWR 30 not into the period of the
  drive.
- **The low-pass** gets the full 25 W up to its corner: its middle coil L1232 carries 1.17 instead of 1.06 A at 29.7 MHz
  and loses 1.0 instead of 0.8 W, 43 instead of 36 K above the air in a long carrier
  ([sim/toroids](../toroids/README.md#loss)).
- **The 5 W board** stays at 11 V: it gives 4.85 W at 29.7 MHz, and the missing 0.13 dB is not worth a second ceiling.

### Clamp at the drain at 25 W

`clamp25.py` computes the alternative to the delay of PA_EN_N at a reset, a clamp at the drain (option 27 of
21 December 2026): a fast diode from the drain to a 58 V TVS whose other end sits on V_ENV. The diode (ES1D, 7 pF at
4 V and 15 ns of recovery, [data sheet](https://www.onsemi.com/pdf/datasheet/es1d-d.pdf); 5 pF over its swing) keeps the capacitance of the
TVS off the drain: its node charges to the peak of the drain and stays there, and the TVS conducts only once the drain
rises above V_ENV plus the breakdown of the TVS (64.4–71.2 V for an [SMBJ58A](https://www.datasheets.com/vishay/smbj58a-e3-52)) plus a diode drop. Two TVS of
Würth: [824520581](https://www.digikey.com/en/products/detail/w%C3%BCrth-elektronik/824520581/5870596) (SMB, 600 W, 6.5 A) and
[824551581](https://www.digikey.ch/en/products/detail/w%C3%BCrth-elektronik/824551581/5870701) (SMC, 3 kW, 32.1 A; bidirectional, which behind the
diode does the same), each at its highest breakdown with (93.6 V − 71.2 V) over that current as its resistance, in a
loop of 5 nH; the SMC part in a loop of 10 nH for comparison. The drive stops for good at four points of the period,
from the same worst loads as in `limits25.py`; the drain over the 3 µs after.

| Drain after the drive stops, the worst of four points | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| Carrier of 25–30 W into 50 Ω at 11 V: no clamp / SMB / SMC / SMC at 10 nH | 119 / 104 / 102 / 105 V | 142 / 105 / 102 / 105 V | 159 / 101 / 97 / 100 V | 199 / 105 / 100 / 104 V |
| Open or shorted line at 11 V: the same | 542 / 215 / 173 / 194 V | 648 / 191 / 156 / 184 V | 749 / 220 / 170 / 223 V | 558 / 150 / 142 / 158 V |
| Open or shorted line at 2 V: no clamp / SMB / SMC | 119 / 96 / 94 V | 122 / 92 / 90 V | 160 / 94 / 87 V | 120 / 83 / 82 V |
| Energy into the clamp per stop at 11 V, at most: 50 Ω / open or shorted line | 13 / 655 µJ | 10 / 387 µJ | 9.5 / 293 µJ | 10 / 120 µJ |
| Loss in the clamp while running into an open or shorted line at 11 V | 10–49 W | 4–12 W | 0.6–10 W | 12–17 W |

- **Normal operation:** the clamp adds the 5 pF of its diode at the drain. With the shunt capacitor smaller by as
  much (on 11+10 m its 4.7 pF go away), power and efficiency at 11 V change by at most 0.3 W and 0.2 points (on
  80 m). Up to SWR 3 at 11 V the drain reaches 70–89 V with the stages as routed (67–69 V with the 0.3 nH assumed
  before): on 40 m a TVS at the lowest breakdown of its range then conducts at the worst phase and takes 1.0 W, on the
  other bands it does not.
- **From a carrier into 50 Ω** the clamp holds the drain at 97–105 V instead of 119–199 V, within the 120 V that the
  EPC2052 takes in pulses.
- **From an open or shorted line** it does not protect the transistor: 142–223 V instead of 542–749 V. Its loop lets
  the current through only once the drain has risen further, and while the stage runs into such a line the clamp takes
  0.6–49 W and leaves the peaks at 89–124 V.
- **The TVS** takes at most 0.7 mJ per stop, far below its rating (600 W or 3 kW for a pulse of 10/1000 µs).
- **A transistor that turns into a short** while V_ENV is up, a common result of too much voltage, is no case for a
  clamp: the converter drives its current into the short. From a carrier into 50 Ω (3 A) or SWR 3 (7 A), at 13.8 V
  from a battery (supply path and inductors of `supply25.py`), L701 and L702 carry at most 45–47 A if the firmware
  sets D = 0 once FWD has fallen to half (106 µs behind its detector, plus 10 µs for the sampling and the PWM), and
  about 73 A if it waits for I_PA from the ADS1115 (1 ms).
- **Decision (the owner, 21 December 2026):** no clamp. The delay of PA_EN_N (26) and the rules of the firmware (24, 25)
  keep the drain at 30–47 V after the drive stops in every planned case (16–42 V with the 0.3 nH assumed before); the
  clamp would add protection only when the drive fails during a transmission into a matched load, for two parts per band
  right at the drain. Instead a rule for the firmware that costs nothing, approved with it: if FWD falls below half of
  what V_ENV gives into 50 Ω (up to SWR 3 it stays above 0.68 of it), the transistor is shorted or the drive is gone,
  and the converter goes to D = 0 at once, as in a trip ([firmware limits](#firmware-limits-at-25-w)).

### Class AB for comparison

Four IRF510 in push-pull at 13.8 V with a 1:4 transformer, computed quasi-statically: without capacitances, so power
and efficiency are upper limits and AM-PM is missing. The stage reaches 1 dB of compression at 25.2 W. At 25 W PEP its
IMD3 and IMD5 are −33.9 and −30.7 dBc, −58 and −50 dBc predistorted.

| Signal at 25 W PEP | Mean output power | Heat, class AB, best case | Heat, class E with the EPC2052, depending on the band |
|---|---|---|---|
| Carrier (FT8, FM) | 25 W | 11.9 W | 4.1–7.4 W |
| Two tones | 12.5 W | 11.3 W | 2.2–3.9 W |
| Speech | 3.2 W | 9.4 W | 0.7–1.5 W |

With the 55 % that [docs/02](../../docs/02-polar-simulation.md) assumes for a real class AB stage, the carrier makes
20 W of heat.

### Limits of the 25 W computation

- The transistor curves are typical values read from the figures of the datasheets. The reverse conduction of the
  EPC2052 is a knee at 2.05 V with 0.03 Ω; the body diode of the CSD19538Q3A has no reverse recovery.
- The low-passes have the values of the 5 W board and constant Q. Its T37 cores and 100 V capacitors do not stand 25 W
  ([parts](#parts-at-25-w)); the values stay, the parts grow.
- Between drain and network the inductance of the routed copper, 1.1 nH (0.3 nH on 11+10 m,
  [above](#transistor-and-driver)), and 20 pF of strays at the drain. Only the 2 mΩ of the model and the transistor damp
  the ringing they leave; real capacitors and copper damp it more, so the drain peaks are upper estimates. The networks
  of the idle bands, which hang on V_ENV through their chokes, are not in the model.
- Not looked at yet: the receiver next to 25 W. The measurement path:
  [filters](../filters/README.md#board-v03-at-25-w).

Licence: MIT (see the file headers and [LICENSE](../../LICENSE)).
