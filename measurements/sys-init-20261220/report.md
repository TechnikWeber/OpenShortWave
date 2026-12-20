# Why the Si5351 reports SYS_INIT: the unused PLL B

The `SYS_INIT` flag that the [four-band test](../four-band-20261220/report.md) left open comes from PLL B, which the
quick-test firmware never sets up. As long as PLL B has no valid divider, status bit 7 pulses for about 0.19 ms every
9.74 ms, with and without playback and at every bus speed tested. With PLL B locked it never appeared, not even in
register 1, which latches it. CLK0 and the registers stayed as they were in both cases.

The flag was therefore neither a bus error nor a restart of the chip, and the scope test proposed there is no longer
needed. With both PLLs set up, register 1 works as a fault memory: in 30 s per band at 24,000 updates/s (2.88 million
updates in all) neither PLL lost lock.

## Method

The bench of the four-band test on 20 December 2026: the replacement 25 MHz breakout, the Pico 2 and firmware
`0.1.0-diag-i2c1`. Register 1 of the Si5351 latches the status bits of register 0 until a 0 is written to it
([AN619](https://www.skyworksinc.com/-/media/Skyworks/SL/documents/public/application-notes/AN619.pdf), register
descriptions). Every step compares PLL B as the firmware leaves it (registers 34–41 all 0) with PLL B at 750 MHz
(feedback divider 30). Right after power-up, before the first write, the latch held `SYS_INIT`, as it should
(register 1 = `0xE8`).

## Without playback

| PLL B | Status reads with `SYS_INIT` | Register 0 otherwise | `SYS_INIT` latched 100 ms after clearing |
|---|---:|---|---:|
| not set up, as the firmware leaves it | 88 of 4,500 | `0x41` | 15 of 15 |
| 750 MHz | 0 of 4,500 | `0x01` | 0 of 15 |
| 900 MHz | 0 of 1,500 | `0x01` | 0 of 15 |
| set to 200 MHz, outside its range | 26 of 1,500 | `0x41` | 15 of 15 |

- **Period and length:** the flagged reads fall on a period of 9.738 ms, the same in all three series. 2.0 % of the
  reads hit a pulse, so a pulse lasts about 0.19 ms.
- **Latch:** after clearing, the bit came back within one period: in 20 of 40 trials after 5.1 ms, in 38 of 40 after
  9.1 ms and in all 160 trials from 10.2 ms on.
- **Cause:** the pulses stop as soon as PLL B locks (`LOL_B` = 0) and return when it cannot lock. They look like its
  repeated attempts to lock; AN619 does not describe them.

## During playback

| Two-tone run | PLL B not set up: first read flagged / latched | PLL B at 750 MHz: first read flagged / latched |
|---|---:|---:|
| 40 m, offset 11.9271 µs, 2 MHz bus, 24,000 updates/s | 0 / 6 of 6 | 0 / 0 of 6 |
| the same at 1 MHz, 16,000/s | 0 / 6 of 6 | 0 / 0 of 6 |
| the same at 400 kHz, 5,000/s | 0 / 6 of 6 | 0 / 0 of 6 |
| four bands, eight alignments each, 2 MHz, 24,000/s | 2 / 32 of 32 | 0 / 0 of 32 |

- **No restart:** after each of the 100 runs, registers 2–187 held the same values as before it. A restart would have
  brought back the power-up values, with the registers of PLL A and of CLK0 at 0.
- **The four-band test:** 3 of its 103 status reads showed the flag. Pulses of this period and length predict 2.0.
  That two of the three fell on the same alignment on 40 m was chance.

## Effect on CLK0

None that this bench can see. Power means over eight alignments, computed as in the four-band test (measured CLK0 phase
with the modeled envelope):

| Band | IMD3, PLL B not set up / 750 MHz (dBc) | RMS phase error (mrad) | Plain carrier, RMS phase (mrad) |
|---|---:|---:|---:|
| 80 m | −57.2 / −57.2 | 2.0 / 2.1 | 1.4 / 1.3 |
| 40 m | −57.3 / −57.3 | 2.6 / 2.6 | 6.2 / 6.2 |
| 20 m | −57.0 / −57.5 | 4.3 / 4.2 | 4.3 / 4.3 |
| 10 m | −57.2 / −57.0 | 9.0 / 9.0 | 8.4 / 8.4 |

The plain carrier was captured for 10 ms without I²C traffic. Its values only serve the comparison: the 1-bit sampling
of the phase meter adds a ripple where CLK0 comes close to a simple ratio of the 150 MHz sampling clock (near 8/169 on
40 m: 36.9 kHz measured, 37.0 kHz computed), and the two-tone signal smears it.

## Continuous playback with PLL B locked

30 s per band on 80, 40, 20 and 10 m, about 720,000 updates each. Afterwards register 1 was still 0 on every band: no
loss of lock on PLL A or PLL B and no `SYS_INIT` at any time during the run. The registers were unchanged, and CLK0 was
back on its carrier. The four-band test could only read the state at the end of its 150 s runs.

## Consequences

1. **Transceiver firmware:** give both PLLs a valid divider at start-up, also while only one is in use, then clear
   register 1. From then on `SYS_INIT_STKY`, `LOL_A_STKY` and `LOL_B_STKY` report real faults. On OSW v0.2 the receive
   LO runs on PLL A and the transmit carrier on PLL B.
2. **Quick-test firmware:** it still leaves PLL B alone. Its `status` therefore reads `0x41`, and about one read in
   fifty `0xC1`. Neither is a fault.
3. **Limits:** one breakout, and a 2 MHz bus lies above the 400 kHz of the datasheet. Repeat the check on the assembled
   board.

## Data and reproduction

- [observations.json](observations.json): every trial with its status bytes and register comparison; [raw.npz](raw.npz):
  the timed status reads and the CLK0 captures; [dwell.json](dwell.json): the continuous runs;
  [results.json](results.json): the numbers of this report.
- [power-on.json](power-on.json): registers 0–187 at the first contact after plugging in, before any write.
- Exploratory runs before this series gave the same picture and are not archived.

From the repository root, with the [bench wiring and host dependencies](../../firmware/si5351-quicktest/README.md):

```sh
python measurements/sys-init-20261220/acquire.py measurements/new-sys-init-run
python measurements/sys-init-20261220/acquire.py measurements/new-sys-init-run --dwell 30
python measurements/sys-init-20261220/analyse.py          # the archived data
```
