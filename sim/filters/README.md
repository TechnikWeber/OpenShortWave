# Band filters of the board

The board covers 80, 40, 20 and 10 m with a fixed, relay-switched filter bank; 11 m is received through the 10 m
filters. This simulation checks the filters with the component values of the schematic
([`sim/bands.py`](../bands.py), sheets *Low-pass* and *Band-pass* in [hardware/](../../hardware/)):

- **Transmit:** K901 → band relay → 7th-order Chebyshev low-pass (0.1 dB ripple) → band relay → coupler, between
  50 Ω.
- **Receive:** antenna → the same low-pass → K901 → band relay → band-pass (series LC, then shunt LC) → band relay →
  Tayloe detector, taken as 50 Ω.

```sh
.venv/bin/python sim/filters/filters.py      # a few seconds; figures and results.json go to results/
```

## Model

Two-port (ABCD) cascade of the real parts, not of ideal elements:

| Part | Model | Source |
|---|---|---|
| Relay contact with its pads | 10 nH in series | assumption |
| C0G capacitor | its capacitance plus 1.2 nH (1206) or 1.0 nH (0805) for the part and its via | assumption |
| Toroid of the low-pass | Q 150 (T37-6) or 120 (T50-2), 2 pF winding capacitance | assumption |
| SMD inductor of the band-pass | Q and self-resonance from the Würth datasheets (WE-RFI, WE-KI), minimum values | datasheets |

What the filter model alone does not have: coupling on the board. A filter's stopband on a real board ends where
signal finds a way around it, through the copper between its input and output, through a relay from one contact to
the other, through the field of one toroid into another, or through a shared ground return. With 70–110 dB in the
simulated stopband, that coupling and not the filter decides the harmonics. [Coupling around the low-pass](#coupling-around-the-low-pass)
puts two kinds of it into the model and sizes the budget; [LAYOUT.md](../../hardware/osw-25w/LAYOUT.md) has the
rules that keep it small.

## Low-pass of each band (transmit)

![Transmission of the four low-pass filters, with the harmonics of each band](results/fig1_tx_lowpass.png)

| Band | Cut-off | C1, C3 | L2, L4 | Loss in the band | 2nd harmonic | 3rd harmonic | 4th and 5th |
|---|---|---|---|---|---|---|---|
| 80 m | 4.45 MHz | 820 pF, 1.5 nF | 2.6 µH, 2.8 µH (T50-2, 22 and 23 turns) | 0.23–0.33 dB | 40.5–46.8 dB | 69.8–75.4 dB | ≥ 89 dB |
| 40 m | 8.1 MHz | 470 pF, 820 pF | 1.39 µH, 1.54 µH (T37-6, 21 and 22 turns) | 0.28–0.32 dB | 48.0–50.2 dB | 77.2–79.1 dB | ≥ 97 dB |
| 20 m | 17 MHz | 220 pF, 390 pF | 0.67 µH, 0.74 µH (T37-6, 14 and 15 turns) | 0.22–0.26 dB | 45.3–47.3 dB | 75.8–77.6 dB | ≥ 97 dB |
| 10 m | 31.5 MHz | 120 pF, 220 pF | 0.34 µH, 0.38 µH (T37-6, 10 turns each) | 0.24–0.30 dB | 52.1–56.8 dB | 84.5–89.4 dB | ≥ 110 dB |

The ranges run from the lower to the upper band edge. The class E stage with its network already delivers the
2nd harmonic 25–30 dB below the carrier, so with the low-pass the simulated stage gives it 67 dB or more below the
carrier on every band ([sim/pa](../pa/README.md)). The 2nd-harmonic figures include the assumed parasitics (ESL
of the capacitors, winding capacitance of the toroids), which add 0.5 dB on 80 m and up to 4 dB on 10 m: the same
filters without them give 40.0–46.3, 47.1–49.2, 43.5–45.4 and 48.4–52.7 dB (80, 40, 20, 10 m), still ≥ 65 dB below
the carrier with the network. The inductances are the design values, to which pushing the turns together trims the coils
([winding guide](../../hardware/WINDING.md)). The turns come from [sim/toroids](../toroids/README.md): one or two fewer
than A_L × turns² gives, which is too simple for these coils (until 28 December 2026 the turns came from it). The limit
for spurious emissions is 50 dB below the carrier at 5 W and at 25 W (ITU Radio Regulations, Appendix 3); the project
aims at 60 dB.

Until 28 December 2026 the 10 m filter had 110 and 200 pF and its cut-off at 33 MHz. As C0G in 1206 for 100 V and more
hardly anybody sells these two, 120 and 220 pF everybody does. With the same coils the harmonics come out 3.5 dB lower,
the loss stays the same, and the stage before it gives a little less at the top of 10 m
([sim/pa](../pa/README.md)), at 29.7 MHz and 11 V 4.85 instead of 5.4 W on the 5 W board and 18.9 instead of 19.5 W on
the 25 W board, which goes up to 12.6 V there and so keeps its 25 W.

80 m uses mix 2 (T50-2): at 3.5 MHz the flux in a T37 would be too high, and mix 2 has the better Q there. The other
bands use mix 6 on T37 cores. These cores and turns are those of the 5 W board (`sim/bands.py`). The 25 W board has the same
inductances and the capacitances and winds the coils on T68 for 25 W: 80 m on T68-2 with 20 and 21 turns, 40 m on
T68-6 with 16 and 17, 20 m with 11 turns each, 10 m with 7 and 8 ([parts at 25 W](../pa/README.md#parts-at-25-w)).

## Coupling around the low-pass

![Second harmonic at the antenna with a capacitance across the low-pass and with coupling between its outer toroids](results/fig3_board_coupling.png)

Two ways around the low-pass, each computed with the full filter model and the harmonics at the output of the
class E network (2nd −25 dBc, 3rd −28 dBc, conservative, [sim/pa](../pa/README.md)). The curves show the worst
point of each band.

- **Capacitance from LPF_IN straight to LPF_OUT** (left): the band relays from contact to contact, and the copper
  between the two buses. Omron's isolation curve for the G6K (66 dB at 10 MHz, 50 dB at 56 MHz) means ≈ 0.09 pF per
  relay. The datasheet does not say between which contacts, so the worst case is taken: all four relays of the bank
  sit on both buses, ≈ 0.35 pF together (grey). Up to 1 pF the 2nd harmonic stays at −65 dBc or lower on every band
  (on 10 m it rises from −77 to −71 dBc); at 2 pF it reaches −64 dBc on 10 m. **Budget for the layout: ≈ 1 pF in
  all**, of which the relays take ≈ 0.35 pF. The end capacitors C12x1 and C12x4 short most of the bypass at the
  harmonics. With them a small bypass even forms a notch that moves down in frequency as the capacitance grows (the
  dips); nothing to count on.
- **Mutual inductance between the two outer toroids** L12x1 and L12x3 (right). With one sign of k it forms a notch,
  with the other the 2nd harmonic rises steadily. The sign follows the winding direction, so the worse side counts:
  below −60 dBc on every band needs |k| < 0.015, and 80 m is the most sensitive band. Outside its core a toroid
  acts like a single turn around it, plus a small field at the gap of its winding. On the 5 W board the outer two
  toroids of a row stand in one plane, 19–24 mm apart, with the middle one turned crosswise between them; on the 25 W
  board all three stand behind each other on one axis, 11 mm apart. [sim/toroids](../toroids/README.md) computes the
  real windings there: |k| is 0.0014 and 0.0016 at most between the outer two, and 0.009 between each of them and the
  middle one. All of them together, with the worse sign, lift the highest harmonic by 1.6 to 2.3 dB, to −63.7 dBc on
  80 m and below −68 dBc on the other bands (`tx_coupled()` with `near`). Until 28 December 2026 an estimate of 10⁻⁴
  stood here for the outer two, which was too low, and nothing about the middle one.

Only the band in use counts: the toroids of the other bands sit behind open relay contacts.

### K901 while transmitting

During transmit the receiver hangs on the measurement tap for the self-calibration: R908–R911 bring the antenna
voltage 85.2 dB down into the receiver's 50 Ω (R911 = 2.7 Ω; 65.5 dB with the 51 Ω of the first draft, 79.3 dB with
5.6 Ω). The T/R
relay K901 is a second path. With ≈ 0.09 pF from its
transmitting to its receiving pole (the same Omron curve, worst case), the PA output reaches the receiver:

| | 80 m | 40 m | 20 m | 10 m |
|---|---|---|---|---|
| Below the tap | 19–20 dB | 13–14 dB | 7–8 dB | ≈ 2 dB |
| Level at the receiver, tap and relay together (50 Ω antenna) | +0.8 dB | +1.5 dB | +2.9 dB | +2.8–4.3 dB |

The relay takes the voltage before the low-pass, the tap the one behind it. Both follow the PA output linearly and
stay fixed during a transmission, so the self-calibration still measures the stage: the relay only changes the
level and phase of what the receiver sees. With a 50 Ω antenna the two arrive within 41° of each other on 80, 40 and
20 m and within 47–81° on 10 m, and add up; a mismatched antenna shifts that a little. The receiver's band-pass keeps
out the harmonics the relay passes on. The copper must not add a second path of this size
([LAYOUT.md](../../hardware/osw-25w/LAYOUT.md), spot 9).

### Level during the self-calibration

`cal_level()` follows the tap as a source into the real receive chain (K901, the band-pass with its relay contacts,
the detector taken as 50 Ω) at 5 W, with the relay's leak. How far that stays below the codec's full scale computes
[sim/qsd](../qsd/README.md#the-self-calibration), with the detector as it is behind the band-pass. Until 27 December
2026 this page took a plain 50 Ω source in front of the detector and put the full scale 6–8 dB too low; the rows
*Below full scale* are corrected since.

With R911 = 51 Ω, the first draft (review of 6 December 2026), the tap brought −29.7 dBm and with the relay up to
−24.3 dBm on 10 m: 1–3 dB above full scale, so the calibration at full power would have clipped. R911 = 5.6 Ω
lowered the tap by 13.8 dB, and because R911 also sets the impedance at RX_RF, the relay's leak by the same amount.
The owner chose R911 = 2.7 Ω the same day, 5.9 dB lower again:

| R911 = 2.7 Ω, 5 W | 80 m | 40 m | 20 m | 10 m |
|---|---|---|---|---|
| Level at the detector, tap and relay | −48.8…−49.0 dBm | −48.4…−48.6 dBm | −46.9…−47.0 dBm | −44.9…−46.3 dBm |
| Below full scale (sim/qsd, middle of the band) | 18.2 dB | 18.2 dB | 16.8 dB | 16.5 dB |

The relay's capacitance can move these levels by a few dB; there is room for that. The signal-to-noise ratio limits
nothing either: the noise floor of the receiver in 2.4 kHz lies at −123 to −127 dBm at the antenna, about 80 dB below
the tap.

### Board v0.3 at 25 W

At 25 W the tap of the 5 W board brings 7 dB more: −37.9 dBm on 10 m, 9.5 dB below the codec's full scale. R908, a
1206 for 0.25 W, would dissipate 0.56 W into 50 Ω and 1.25 W into SWR 3. So the 25 W board has other values
(`TAP_V03`): R908 4.7 kΩ in 2512 (1 W), R909 120 Ω, R910 1 kΩ as before, R911 1.2 Ω. R911 lowers the tap and the
relay's leak alike, by 7 dB; R908 and R909 together keep the division at TAP1 and halve the load on R908. The tap lies
91.7 dB below the antenna line (5 W board: 85.2 dB), and 11 m, transmitted into a dummy load through the 10 m filters,
is computed from 26.565 MHz, CB channel 41:

| R911 = 1.2 Ω, 25 W | 80 m | 40 m | 20 m | 11 m and 10 m |
|---|---|---|---|---|
| Level at the detector, tap and relay | −48.3…−48.6 dBm | −48.0…−48.2 dBm | −46.5…−46.6 dBm | −43.9…−45.9 dBm |
| Below full scale (sim/qsd, middle of the band) | 17.7 dB | 17.7 dB | 16.2 dB | 16.0 dB |
| K901 leak below the tap | 19.0–20.4 dB | 13.6–13.9 dB | 7.7–8.1 dB | 2.1–3.0 dB |

The levels lie within 1 dB of those of the 5 W board, the leak as far below the tap. R908 dissipates 0.26 W into 50 Ω,
0.46 W into SWR 2 and 0.58 W into SWR 3 (2.2 kΩ: 0.56, 0.99 and 1.25 W) and sees 75 V peak. At 5 W on the 25 W board the
calibration runs 7 dB lower, still more than 70 dB above the noise.

The receiver needs no more protection at 25 W: while transmitting, K901 hangs it on the tap and the PA on the
low-pass, so it never sees the antenna line, and it gets at most −44 dBm (2 mV peak). D401 (BAV99) at the output of
the band-pass clamps anything above ±0.7 V, and the firmware keeps the envelope at zero while K901 switches.

## Receive path: low-pass and band-pass

![Receive path of each band: low-pass, band-pass, relays](results/fig2_rx_filters.png)

| Band | Band-pass (series L / C, shunt L / C) | Loss in the band | Tayloe response at 3f | at 5f | Medium wave (1 MHz) |
|---|---|---|---|---|---|
| 80 m | 8.2 µH / 220 pF, 820 nH / 2.2 nF | 1.31–1.38 dB | ≥ 105 dB | ≥ 152 dB | 36.9 dB |
| 40 m | 4.7 µH / 100 pF, 470 nH / 1 nF | 1.41–1.44 dB | ≥ 115 dB | ≥ 168 dB | 49.0 dB |
| 20 m | 2.2 µH / 56 pF, 220 nH / 560 pF | 1.27–1.28 dB | ≥ 112 dB | ≥ 165 dB | 60.4 dB |
| 10 m | 1 µH / 33 pF, 100 nH / 330 pF | 0.88–1.17 dB | ≥ 123 dB | ≥ 188 dB | 71.7 dB |

- A Tayloe detector also mixes at the odd harmonics of its LO: it hears 3f and 5f. The low-pass in front of the
  band-pass takes care of that; the band-pass is broad and only has to clean up below the band.
- 11 m (26.565–27.405 MHz) passes the 10 m filters with 0.86 dB loss. Transmitting there is locked (JP203 and a
  firmware setting, [README of the board](../../hardware/osw-25w/README.md)).
- FM broadcast (87.5–108 MHz) arrives at the 10 m detector 127 dB or more down.
- The weakest point is medium wave on 80 m (37 dB). The detector's own response there is weak, and a strong local
  medium-wave transmitter is the case to test on the bench.

### Between the bands

The receiver tunes 2.5–33 MHz and takes each frequency through the bank whose low-pass and band-pass lose least
there (`rx_coverage()`, `rx_coverage` in results.json); the firmware's `bands_rx_bank` uses these limits
(24 December 2026, point 24 of the firmware plan; before, the limits lay below the cut-off of each low-pass, at 4.4,
8 and 16.8 MHz, and up to 16 dB more was lost just above them).

| Frequencies | Bank | Loss | The detector's response at 3f |
|---|---|---|---|
| 2.5–5.244 MHz | 80 m | 1.3 dB in the band, 12.2 dB at 2.5 MHz, 10.1 dB at 5.244 MHz | ≥ 58.6 dB below the signal (at 2.5 MHz) |
| 5.244–9.651 MHz | 40 m | 1.4 dB in the band, 12.0 dB at 9.651 MHz | ≥ 75.8 dB |
| 9.651–19.803 MHz | 20 m | 1.3 dB in the band, 9.4 dB at 19.803 MHz | ≥ 61.7 dB |
| 19.803–33 MHz | 10 m | 0.9 dB in 11 m, up to 1.2 dB in 10 m, 6.5 dB at 33 MHz | ≥ 76.0 dB |

- Each limit lies above the cut-off of the lower bank's low-pass (4.45, 8.1 and 17 MHz): the band-pass of the bank
  above falls off faster below its band than that low-pass above its cut-off. The low-pass still keeps 3f out of the
  lower bank, by 130 dB and more.
- Where two banks meet, 9–12 dB are lost. Below 20 MHz the noise from the antenna is usually well above the
  receiver's own, so this costs less sensitivity than the number suggests.
- Below 2.5 MHz the 80 m filters fall off fast (19 dB at 2 MHz), and the response at 3f comes close: 22 dB below
  the signal at 2 MHz, above it at 1.8 MHz. 160 m and medium wave stay outside the range.
- The S-meter is calibrated in the middle of each band, and between the bands the filters lose more: up to 10.9 dB
  more where two banks meet. `rx_extra()` (`rx_extra_loss` in results.json) gives that extra loss for each bank over
  its range, as points between which a straight line stays within 0.1 dB of the model (12 to 23 per bank);
  `firmware/osw/tools/gen_rxloss.py` writes them into the firmware (`src/core/rxloss_tab.c`), which adds them back to
  the S-meter, the spectrum and the AGC. Rerun both after a change of the filters; the CI checks that the table is
  current.

## Harmonics that land in other bands

| Band | Harmonics in amateur bands | Others worth a look |
|---|---|---|
| 80 m | 2f → 40 m, 4f → 20 m, 5f → 17 m | |
| 40 m | 2f → 20 m, 3f → 15 m, 4f → 10 m | |
| 20 m | 2f → 10 m | |
| 10 m | 5f → 2 m | 3f → FM broadcast, 4f → air band (112–118.8 MHz): the low-pass gives ≥ 110 dB there |

The receiver has its own set: the envelope buck switches at 384 kHz, and its harmonics fall into 20 m (37th:
14.208 MHz), 10 m (73rd–77th) and 11 m (71st: 27.264 MHz), not into 80 or 40 m. The detector's LO runs at 4f, so on
80 m its LO sits at 14–15.2 MHz in the 20 m band and on 40 m at 28–28.8 MHz in the 10 m band; it stays on the board
behind the detector and the filters, and the layout keeps it there.
