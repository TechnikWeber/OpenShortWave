# Antenna tuner (concept)

The automatic tuner is the third module of the stack, under the radio
([docs/01 §5.2](../../docs/01-architecture.md#52-antenna-tuner)): an L network of coils and capacitors, each switched
by a bistable relay, and one relay that puts the capacitors at the input or at the output. The radio tunes it at
about 1 W through its own coupler and supplies it from the accessory port J903. Nothing of it is built; this script
computes what the concept has to hold:

- **Values:** which loads the network brings to SWR ≤ 1.3 on each band, with the values of N7DDC's ATU-100 and with
  binary steps.
- **Loss and stress:** what the network loses, and what its relays and capacitors see at 5 W and at 25 W.
- **Benefit:** the power that reaches the antenna against the SWR, with and without the tuner.
- **Supply:** the tuning run of the radio, and whether J903 can feed the relays.

```sh
.venv/bin/python sim/tuner/tuner.py      # about three minutes; figures and results.json go to results/
```

Computed on 8 December 2026, for the 5 W board and for the PA25 planned then. The 25 W board has that stage
inside, and there is no PA25: the values, the loss and the stress at 25 W hold for it unchanged, and the
[power into the antenna](#power-into-the-antenna) is given for both stages.

## Model

Every band at its centre frequency (3.65, 7.1, 14.175 and 28.85 MHz, [`sim/bands.py`](../bands.py)), loads anywhere
on the Smith chart. Bit k of the coil code puts coil k into the series branch (its relay opens), bit k of the
capacitor code connects capacitor k; with every relay reset the tuner passes straight through. Side 0 puts the
capacitors at the input (loads below 50 Ω), side 1 at the output (above).

| Part | Model | Source |
|---|---|---|
| Coil | its inductance with Q 120, 2 pF winding capacitance and 1 pF of the open relay in parallel | assumption, as in [sim/filters](../filters/README.md); TE IM datasheet: ≤ 1 pF across open contacts |
| Closed relay contact | 10 nH and 0.1 Ω | assumption, as in sim/filters; IM: < 50 mΩ at DC |
| Capacitor | C0G, 1 kV, Q 1000, 1.5 nH with its via; switched off it sits in series with the open contact (1 pF) | assumption |
| Jacks, tracks, side relay | 5 pF at the input and at the output | assumption |
| Target | SWR ≤ 1.3 at the tuner input: the 5 W board keeps its full power on every band (40 m up to SWR 1.27, [sim/pa](../pa/README.md#heat-and-the-firmware-limits)). The 25 W board keeps 25 W PEP in speech up to SWR 3, a long carrier only close to SWR 1 ([firmware limits](../pa/README.md#firmware-limits-at-25-w)); the tuning run goes on to SWR 1.1 | |
| Coverage | the share of the Smith chart inside SWR 10 (relative to 50 Ω) where the best setting reaches SWR ≤ 1.3 | |

For every load the script takes the best setting of all 2^19 (ATU-100: 2^15): for every coil code the capacitor
code that cancels the reactance, for every capacitor code the coil code, found by a sorted search and then computed
exactly.

## Values: binary steps instead of the ATU-100's

![Loads matched to SWR 1.3 on the Smith chart, ATU-100 values against binary steps](results/fig1_coverage.png)

The ATU-100 steps its parts by about 2.2: coils of 0.05, 0.1, 0.22, 0.45, 1.0, 2.2 and 4.5 µH (8.5 µH in all),
capacitors of 10, 22, 47, 100, 220, 470 and 1000 pF (1.87 nF). The five smallest coils add up to 1.82 µH, 0.38 µH
short of the 2.2 µH coil: a gap of almost eight smallest steps, and the gaps grow up the bank (4.5 µH against
4.02 µH, the 1000 pF capacitor against 869 pF). A load that needs a value inside a gap stays above SWR 1.3: the
light streaks in the chart. On 20 m, for example, resistive loads from about 720 Ω to 1.1 kΩ fall into the gap
below the 2.2 µH coil. Binary steps, each part twice the one before, leave no gaps:

| | ATU-100 values | ATU-100 and a 9 µH coil | **Binary steps (chosen)** |
|---|---|---|---|
| Coils | 7, 8.5 µH | 8, 17.5 µH | **9: 0.035, 0.07, 0.14, 0.28, 0.56, 1.12, 2.24, 4.48, 8.96 µH; 17.9 µH** |
| Capacitors | 7, 1.87 nF | 7, 1.87 nF | **9: 5, 10, 20, 40, 80, 160, 320, 640, 1280 pF; 2.56 nF** |
| Relays with the side relay | 15 | 16 | **19** |
| Coverage 80 / 40 / 20 / 10 m | 97.0 / 98.3 / 96.8 / 88.0 % | 97.2 / 98.4 / 96.8 / 87.4 % | **100 / 100 / 99.7 / 94.5 %** |
| Resistive loads, without a hole from 50 Ω, 80 m | 6.3–933 Ω | 6.2 Ω–4.4 kΩ | **3.1 Ω–4.9 kΩ** |
| the same on 40 m | 1.8–912 Ω | 1.9–912 Ω | **1 Ω–10 kΩ (the whole range computed)** |
| the same on 20 m | 11–720 Ω | 3.0–724 Ω | **1 Ω–10 kΩ** |
| the same on 10 m | 9.4–716 Ω | 8.8–720 Ω | **3.4 Ω–4.7 kΩ** |
| End-fed wire 2 / 3 / 4 kΩ, best SWR, 80 m | 2.53 / 3.58 / 4.54 | 1.01 / 1.09 / 1.18 | **1.00 / 1.01 / 1.09** |
| the same on 10 m | 1.36 / 1.95 / 2.49 | 1.35 / 1.94 / 2.49 | **1.01 / 1.16 / 1.12** |

- **End-fed wires** without a transformer (≈ 2–4 kΩ) need 14–20 µH on 80 m; the ATU-100's 8.5 µH stop at about
  930 Ω there. On 40 and 20 m its values reach 2–3 kΩ again above a hole near 1 kΩ, on 10 m they do not.
- **10 m stays the weak band.** Nine closed contacts in the series branch add ≈ 90 nH (16 Ω at 28.85 MHz), and the
  open capacitor relays and the strays ≈ 14 pF; loads of low resistance with some inductance need less than that.
  Both contacts of each relay in parallel (the IM is a DPDT relay) roughly halve the contact inductance.
- **Parts:** the capacitors as 1 kV C0G, values from E24 (5.1, 10, 20, 39, 82, 160, 330, 620/680, 1300 pF) or two
  in parallel; the coils wound to their value on toroids (T50-2/T68-2 for the large ones), the two smallest as a
  few turns of wire. The steps only stay free of gaps if each part is within about half of the smallest step
  (≈ ±17 nH, ±2.5 pF), so the small parts get trimmed or measured in place.

## Loss and stress

![Loss, current in the series branch and highest relay voltage at 25 W against a resistive load](results/fig3_loss_stress.png)

With the binary values. Inside SWR 10 the worst case over all loads the network matches, at 25 W into the tuner;
at 5 W the currents and voltages are 0.45 times these values:

| Band | Series branch | Capacitor relay | Side relay | Open coil relay | Capacitors | Open side relay | Loss, at most |
|---|---|---|---|---|---|---|---|
| 80 m | 2.09 A | 2.16 A | 2.40 A | 163 V peak | 155 V peak | 168 V peak | 0.80 dB, 4.2 W |
| 40 m | 2.07 A | 2.24 A | 2.39 A | 161 V | 155 V | 168 V | 0.80 dB, 4.2 W |
| 20 m | 2.07 A | 2.13 A | 2.38 A | 160 V | 155 V | 171 V | 0.80 dB, 4.2 W |
| 10 m | 2.06 A | 2.14 A | 2.37 A | 156 V | 155 V | 177 V | 0.76 dB, 4.0 W |

Resistive loads (loss on every band, stress at 25 W):

| Load | 5 Ω | 12.5 Ω | 25 Ω | 100 Ω | 250 Ω | 500 Ω | 1 kΩ | 2.5 kΩ | 4 kΩ |
|---|---|---|---|---|---|---|---|---|---|
| Loss | 0.66–0.76 dB | 0.29–0.31 dB | 0.13–0.16 dB | 0.08–0.10 dB | 0.11–0.13 dB | 0.15–0.16 dB | 0.22–0.25 dB | 0.32–0.37 dB | 0.39–0.45 dB |
| Current in the series branch | 2.1 A | 1.4 A | 1.0 A | 0.7 A | 0.7 A | 0.7 A | 0.7–0.8 A | 0.7–0.8 A | 0.7–0.8 A |
| Highest voltage on a relay contact | 50 V peak | 50 V | 52 V | 70 V | 110 V | 155 V | 218 V | 341 V | 428 V |

- **Current:** up to 2.4 A at 25 W, through the side relay and the capacitor relays as much as through the series
  branch; the IM carries 2 A continuously per contact. Both contacts of each relay in parallel take 4 A. At 5 W the
  current stays below 1.1 A.
- **Voltage:** inside SWR 10 at most 177 V peak at 25 W. End-fed wires are the hard case: 2.5 kΩ puts 341 V peak
  on the capacitors, the open capacitor relays and the open side relay, 4 kΩ 428 V. The IM's maximum switching
  voltage is 250 V rms (354 V peak); its open contacts withstand 750 V rms in the standard version and 1500 V rms
  in the high-dielectric version (IM42C/IM43C, filled with SF6). The relays never switch under RF, so the
  withstand voltage counts; for end-fed wires at 25 W the high-dielectric version is the safe choice. The
  capacitors get 1 kV.
- **Loss:** at most 0.8 dB inside SWR 10, 4 W in the coils and contacts at 25 W. SSB averages far less; a long
  carrier into such a load heats the toroids, so the large coils get T68 cores, and the firmware can cap a long
  carrier at settings with a high loss: it knows the setting, the network and the power.

## Power into the antenna

![Power into the antenna against the SWR with and without the tuner](results/fig2_power_vs_swr.png)

**5 W board** (the figure and the first table). Without the tuner the firmware limits of the 5 W stage apply
([sim/pa](../pa/README.md#heat-and-the-firmware-limits),
runs of `thermal.py`): the drain peak ≤ 54 V (V_ENV from the worst phase and frequency at that SWR, power at the
worst phase), for a long carrier also the heat (0.5 W per BS170, hot R_on), and above SWR 3 about 1 W. With the
tuner the stage sees 50 Ω, and the network loses what the last section gives.

| Band | Matched, without / with tuner | SWR 2, SSB | SWR 3, SSB | SWR 2, long carrier | SWR 10 |
|---|---|---|---|---|---|
| 80 m | 5.02 / 4.95 W | 2.93 → 4.87 W, +2.2 dB | 1.82 → 4.78 W, +4.2 dB | 2.62 → 4.87 W, +2.7 dB | 1 → 4.28 W, +6.3 dB |
| 40 m | 5.02 / 4.94 W | 2.37 → 4.87 W, +3.1 dB | 1.43 → 4.78 W, +5.2 dB | 2.28 → 4.87 W, +3.3 dB | 1 → 4.22 W, +6.3 dB |
| 20 m | 5.17 / 5.08 W | 2.81 → 4.99 W, +2.5 dB | 1.68 → 4.90 W, +4.6 dB | 2.70 → 4.99 W, +2.7 dB | 1 → 4.44 W, +6.5 dB |
| 10 m | 4.85 / 4.76 W | 2.33 → 4.67 W, +3.0 dB | 1.34 → 4.59 W, +5.3 dB | 2.23 → 4.67 W, +3.2 dB | 1 → 4.07 W, +6.1 dB |

At SWR 2 the tuner brings 2–3 dB, at SWR 3 4–5 dB and above 6 dB, at a cost of 0.1 dB into a matched antenna.

**25 W board.** Without the tuner speech keeps 25 W PEP up to SWR 3: the drain stays at 89 V or below, and speech
averages an eighth of the carrier. A long carrier is held by the heat of the transistor; at the worst phase and the
worst frequency of each band (on 11 m CB channel 41), with the room at 40 °C (`sim/pa/results/limits25.json`,
[firmware limits](../pa/README.md#firmware-limits-at-25-w)):

| Band | SWR 1 | SWR 1.2 | SWR 1.5 | SWR 2 | SWR 3 |
|---|---|---|---|---|---|
| 80 m | 23.1 W | 13.4 W | 7.4 W | 3.8 W | 1.7 W |
| 40 m | 25 W | 22.5 W | 16.6 W | 7.4 W | 2.9 W |
| 20 m | 25 W | 21.6 W | 17.7 W | 10.0 W | 3.4 W |
| 11 m and 10 m | 20.6 W | 12.5 W | 7.2 W | 3.7 W | 1.7 W |

With the tuner the stage sees SWR 1.1 or better (the tuning run ends at a median of 1.08): speech keeps 25 W PEP, a
long carrier comes close to the column of SWR 1, and the network loses about 0.1 dB into a matched antenna and up to
0.8 dB into SWR 10 (previous section). `tuner.py` has not been run for the 25 W stage; its figure shows 5 W.

## The tuning run

The radio's search, as the firmware could do it: bypass first; then, on each side, a coarse grid of the codes
2^k − 1 for every second k (0, 3, 15, 63, 255, 511), in serpentine order so that each step switches two relays;
then a local search around the best point with halving steps until SWR 1.1. Each step: the pulses of the relays that
change, one after the other, 10 ms each (the IM operates within 3 ms), 5 ms for the bounce (IM: max. 5 ms) and
3 ms to measure FWD and REF at ≈ 1 W. The envelope stays at zero while the relays switch. 200 random loads per band
inside SWR 10 that the network can match:

| Band | Steps, median / 95 % | Relay pulses, median / 95 % | Time, median / 95 % | SWR ≤ 1.3 reached | Final SWR, median |
|---|---|---|---|---|---|
| 80 m | 92 / 126 | 187 / 265 | 2.6 / 3.7 s | 95.5 % | 1.08 |
| 40 m | 92 / 128 | 189 / 284 | 2.6 / 3.9 s | 96.5 % | 1.08 |
| 20 m | 94 / 127 | 193 / 274 | 2.7 / 3.8 s | 93.5 % | 1.08 |
| 10 m | 93 / 109 | 192 / 226 | 2.7 / 3.1 s | 93 % | 1.09 |

A fresh tune takes about 3 s, most of it relay pulses. A stored setting (per band and frequency range) is back in
19 pulses, 0.19 s. In 4–7 % of the loads the search stops above SWR 1.3 although a setting exists; a second start
from the next-best coarse point would catch most of them. The firmware is the place to refine this.

## Supply from the accessory port

![Current from J903: idle, tuning with bistable relays, and monostable relays for comparison](results/fig4_supply.png)

J903 carries +5 V from U101 through the polyfuse F901 (Bourns MF-NSMF010: holds 100 mA at 23 °C, 80 mA at 40 °C,
70 mA at 50 °C, 60 mA at 60 °C; 1.35 Ω new, up to 15 Ω after a trip). For good the radio allows 50 mA, because
U101 already turns 1.3–2.3 W into heat (§4.10 of docs/01). The tuner switches one coil at a time:

| Relay | Driver | During a pulse | While tuning, average | Per tune (95 %) | U101, extra during a pulse | Coil voltage, typical / worst | Set voltage at 40 °C |
|---|---|---|---|---|---|---|---|
| TE IM43, 5 V coil, one coil | two push-pull outputs (74LVC244A at 5 V) | 20 mA | 15 mA | 48 mC | 0.18 W | 4.58 / 3.81 V | 4.00 V: short by 0.2 V |
| TE IM42, 4.5 V coil on 5 V, one coil | the same | 24 mA | 18 mA | 58 mC | 0.21 W | 4.49 / 3.64 V | 3.61 V: just enough |
| Panasonic TQ2-L2-5V, two coils | a channel of a TBD62083A | 40 mA | 30 mA | 100 mC | 0.35 W | 4.76 / 4.14 V | 4.00 V: enough |
| monostable relays (IM03), all 19 held | | 532 mA, continuous | | | 4.7 W | | |

The worst case takes 4.8 V from U101, F901 at 15 Ω and the driver at its data-sheet limit (2 × 25 Ω for the
74LVC244A, 5 Ω for the TBD62083A); the set voltage rises with the coil resistance, 0.4 %/K. The currents include
about 2 mA for the logic while tuning (18, 22 and 38 mA for the coils); in between the logic draws under 0.1 mA.

- **J903 is enough** for bistable relays switched one at a time: 20–40 mA in pulses of 10 ms, at most 30 mA on
  average over a 3 s tune, well below the 70 mA F901 holds at 50 °C. U101 dissipates 0.2–0.35 W more for those
  seconds and nothing in between. Monostable relays would need up to 0.53 A for as long as a setting holds: F901
  trips at 0.25 A, and U101 would have to burn 4.7 W more.
- **Relay and driver:** the TE IM has the RF data (≤ 1 pF open, 2 A per contact, 1500 V rms in the C version) but
  only one coil: it needs both polarities, from two push-pull outputs per relay or one per relay and a shared
  common line. A 4.5 V coil (IM42) on the 5 V rail just keeps the set voltage in the worst case. Two-coil relays such as
  the Panasonic TQ2-L2 run from the low-side drivers the radio uses (TBD62083A), draw twice the current and switch
  1 A; their contacts withstand 750 V rms. Chosen on 8 December 2026: the IM42CGR on two push-pull outputs, the
  TQ2-L2 as the fallback.
- **Logic at 3.3 V:** the accessory bus runs at 3.3 V (pull-ups R913/R914 to +3V3 in the radio). The TCA9555 in the
  tuner need a supply close to it, from a small LDO on ACC_5V; at 5 V their inputs would want 3.5 V.
- **Under a PA25** (planned before the 25 W board, dropped with it): the PA25 would have had its own supply and regulator; its
  second box header would have passed I²C and TR on and fed the tuner's 5 V itself.

## What the tuner cannot do: the coax

The tuner sits at the radio and matches the cable, not the antenna. A cable with a high SWR on it loses more than its
matched loss (the usual formula, e.g. in the ARRL Handbook), and that stays with the tuner. 10 m of RG-58,
≈ 4.6 dB/100 m at 10 MHz, rising with √f:

| Band | Matched | Extra at SWR 3 | SWR 5 | SWR 10 |
|---|---|---|---|---|
| 80 m | 0.28 dB | 0.17 dB | 0.40 dB | 0.95 dB |
| 40 m | 0.39 dB | 0.23 dB | 0.53 dB | 1.24 dB |
| 20 m | 0.55 dB | 0.31 dB | 0.71 dB | 1.62 dB |
| 10 m | 0.78 dB | 0.42 dB | 0.94 dB | 2.07 dB |

A wire fed right at the tuner (end-fed, random wire) has no such loss.

## Limits

- Computed, not measured. Coil Q, contact inductance and strays are assumptions; they decide 10 m above all.
- The PA without the tuner: the worst phase of the reflection, as the firmware has to assume. A given cable can be
  kinder.
- Balanced feed (ladder line) needs a balun at the output; it is not part of this model.
- The search is a sketch for the firmware; its numbers count steps and pulses, not the radio's detector accuracy at
  1 W.
- Cores for 25 W (flux and heat of the large coils into a high-loss load) are not computed yet.
