# What has been computed

Every number in the documents comes out of these scripts, and anyone can run them again. So far one thing is measured,
the phase path through the Si5351 ([quick test](../firmware/si5351-quicktest/README.md#the-result)); everything else
waits for the first board.

| Question | Answer | Where |
|---|---|---|
| How clean can a polar transmitter with an Si5351 be? | −43 dBc two-tone IMD3 at 16 000 updates per second; with real speech about −42 dB in the adjacent channel | [`polar`](polar/README.md), [in short](../docs/03-polar-linear-or-hybrid.md), [full report](../docs/02-polar-simulation.md) |
| Does the 25 W board make 25 W on every band? | yes, from 80 m up to 29.7 MHz, at 80–91 % drain efficiency; at the top of 10 m with a higher supply of the stage | [`pa`](pa/README.md#25-w-for-board-v03) |
| Does the 5 W board make 5 W on every band? | yes, 5.0–6.1 W; 4.85 W at the very top of 10 m | [`pa`](pa/README.md#results-on-every-band) |
| How warm do the transistors get? | at most 122 °C with a long 25 W carrier in a room of 40 °C; the firmware holds them at 125 °C | [`pa`](pa/README.md#heat-path-at-25-w) |
| What if the antenna is bad, or falls off? | speech keeps its 25 W PEP, a long carrier is taken back as the SWR rises; an open line trips the transmitter in about 35 µs | [`pa`](pa/README.md#firmware-limits-at-25-w), [5 W](pa/README.md#firmware-limits-at-5-w) |
| Does the calibration made into a dummy load fit the antenna? | not by itself: the 25 W board is left with −29 to −35 dBc at the worst angle of SWR 2; so the firmware [follows the antenna](../firmware/osw/README.md#the-calibration-follows-the-antenna) while somebody speaks, back to −41 dBc or better | [`pa`](pa/README.md#the-calibration-and-the-antenna) |
| Are the harmonics low enough? | yes: the 2nd, the strongest, lies at least 72 dB below the carrier on the 25 W board and 67 dB on the 5 W board; the limit is 50 dB | [`filters`](filters/README.md) |
| How sensitive is the receiver? | noise figure 14–17 dB at the antenna | [`qsd`](qsd/README.md) |
| How many turns do the toroids need? | one or two fewer than the usual formula gives; every coil has its number | [`toroids`](toroids/README.md), [winding guide](../hardware/WINDING.md) |
| Can an air coil replace the scarce core T106-17? | yes, it loses 0.66 instead of 0.63 W | [`pa`](pa/README.md#air-core-series-inductors-at-25-w) |
| Does the board bend when the knob is pressed? | hardly: by less than 0.04 mm under a firm push of 10 N | [`mech`](mech/README.md) |
| Is an antenna tuner worth it? | yes: at 5 W 2–3 dB more power at SWR 2, 4–5 dB at SWR 3 | [`tuner`](tuner/README.md) |

## In pictures

What is measured so far, the phase through the Si5351, lies on the computed curve:

[![IMD3 of the phase over the update rate, computed and measured, and on all four bands](../measurements/phase-path.png)](../firmware/si5351-quicktest/README.md#the-result)

A picture leads to its calculation.

| | |
|---|---|
| [![IMD3 and adjacent channel over the Si5351 update rate](polar/results/fig1_phase_path.png)](polar/README.md) **Polar:** the faster the Si5351 is updated, the cleaner the signal | [![Output power and drain efficiency across each band](pa/results/fig9_pa25_bands.png)](pa/README.md#25-w-for-board-v03) **25 W:** output power and efficiency on every band |
| [![Junction against the loss of the transistor](pa/results/fig15_heat25.png)](pa/README.md#heat-path-at-25-w) **Heat:** the junction of the GaN transistor under its heat sink | [![Limits of the firmware against SWR](pa/results/fig16_limits25.png)](pa/README.md#firmware-limits-at-25-w) **Protection:** what the firmware allows into a bad antenna |
| [![Transmission of the four low-pass filters](filters/results/fig1_tx_lowpass.png)](filters/README.md#low-pass-of-each-band-transmit) **Harmonics:** the four low-pass filters | [![Receive path of each band](filters/results/fig2_rx_filters.png)](filters/README.md#receive-path-low-pass-and-band-pass) **Receiver:** low-pass and band-pass of each band |
| [![Turns and trimming of the coils](toroids/results/fig2_boards.png)](toroids/README.md) **Toroids:** the coils of both boards against their design values | [![Air-core inductors](pa/results/fig17_aircoil.png)](pa/README.md#air-core-series-inductors-at-25-w) **Air coil:** three turns in place of a scarce core |
| [![Bending of the 25 W board](mech/results/25w/fig1_deflection_map.png)](mech/README.md) **Mechanics:** how far the board gives way at the knob, the jacks and the heat sink | [![Power into the antenna against the SWR with and without the tuner](tuner/results/fig2_power_vs_swr.png)](tuner/README.md#power-into-the-antenna) **Antenna tuner:** what it would bring |
| [![IMD3 of both boards into antennas of SWR 1.5 and 2](pa/results/fig18_antenna.png)](pa/README.md#the-calibration-and-the-antenna) **Calibration:** what it is worth when the antenna is not 50 Ω | |

## Running them

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py              # validation, about 1 s
.venv/bin/python sim/polar/study.py                      # all experiments, a few minutes
.venv/bin/python sim/polar/study.py --voice talk.m4a     # plus your own voice (needs ffmpeg)
.venv/bin/python sim/pa/pa25.py                          # 25 W board: its class E stages, about 4.5 minutes
.venv/bin/python sim/pa/parts25.py                       # 25 W board: the parts at full power, about 7 minutes
.venv/bin/python sim/pa/coupler25.py                     # 25 W board: the coupler (ngspice), about a minute
.venv/bin/python sim/pa/supply25.py                      # 25 W board: envelope converter and supply, a second
.venv/bin/python sim/pa/heat25.py                        # 25 W board: heat path, about 15 s
.venv/bin/python sim/pa/limits25.py                      # 25 W board: firmware limits, about 25 minutes
.venv/bin/python sim/pa/aircoil25.py                     # 25 W board: air coils in place of the T106, about 25 s
.venv/bin/python sim/pa/clamp25.py                       # 25 W board: a clamp at the drain, about 9 minutes
.venv/bin/python sim/pa/classe.py                        # 5 W board: class E stage on 20 m, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py                      # 5 W board: the stage on every band, about 20 minutes
.venv/bin/python sim/pa/limits5.py                       # 5 W board: firmware limits, about 15 minutes (ngspice)
.venv/bin/python sim/pa/polar_check.py                   # 5 W board: the simulated stages in the polar model
.venv/bin/python sim/pa/antenna.py                       # both boards: calibration and antenna, about 6 minutes
.venv/bin/python sim/pa/thermal.py                       # 5 W board: heat and SWR limits, about half an hour
.venv/bin/python sim/filters/filters.py                  # band filters and coupling, a few seconds
.venv/bin/python sim/qsd/qsd.py                          # receive detector: noise and image, a few seconds
.venv/bin/python sim/toroids/toroids.py                  # hand-wound toroids of both boards, a good minute
.venv/bin/python sim/tuner/tuner.py                      # antenna tuner concept, about three minutes
.venv/bin/python sim/mech/plate.py                       # bending of both boards, about a minute
```

Times are for 3 to 10 cores. Each script writes its figures and tables to the folder `results` next to it.
[`bands.py`](bands.py) holds the band plan and the values that depend on the band. Voice recordings are not part of the
repository.

Licence: [MIT](../LICENSE).
