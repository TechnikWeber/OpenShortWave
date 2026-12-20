# Si5351 at 24,000 phase updates/s on four bands

The replacement 25 MHz Si5351 breakout played the 700/1,900 Hz two-tone pattern at 24,000 PLL updates/s on all four tested carriers with a 2 MHz I²C clock. In the 64 captures used for comparison, the largest startup-to-warm change in mean IMD3 derived from CLK0 phase was 0.28 dB. Status reads occasionally showed the initialization flag set. This leaves an open reliability question at this bus speed.

> **Answered on the same day:** the flag comes from PLL B, which the quick-test firmware never sets up, and not from the bus. With PLL B locked it is gone. The scope test proposed below is no longer needed. [Measurement](../sys-init-20261220/report.md)

| Band | Set carrier (MHz) | Counted CLK0 (MHz) | IMD3 power mean (dBc) | Worst of eight (dBc) | Mean RMS phase error (mrad) |
|---|---:|---:|---:|---:|---:|
| 80 m | 3.65 | 3.6504 / 3.6504 | −57.19 / −57.10 | −56.49 / −56.49 | 2.3 / 2.1 |
| 40 m | 7.1 | 7.1009 / 7.1009 | −57.00 / −57.28 | −56.10 / −56.88 | 2.8 / 2.5 |
| 20 m | 14.2 | 14.2016 / 14.2017 | −57.16 / −57.12 | −56.50 / −56.54 | 4.4 / 4.3 |
| 10 m | 28.4 | 28.4033 / 28.4033 | −57.32 / −57.53 | −56.96 / −56.80 | 9.0 / 9.0 |

Paired values show startup / warm. The Pico counted CLK0 with a 10 ms gate using its own timebase. For each phase capture, the analysis aligns the measured CLK0 phase with the command and combines it with the projected model envelope. IMD3 takes the larger of the two third-order products relative to a single tone. The table averages their power over eight positions of the signal relative to the update grid. The envelope stage and transmitter output were absent from this measurement.

## Timing and checks

- The USB-powered Pico 2 was absent for 4.97 hours before the PC detected it again. The test used one common cold start. The Pico cycled through the four carriers at each of the eight offsets. Startup captures finished 1.3–14.6 s after USB detection.
- The first 150 s run on 80 m returned `0xC1` immediately after stop (`SYS_INIT=1`, `LOL_A=0`). The initial acquisition stopped and disabled CLK0. In the follow-up, all four dwell runs completed, then the warm acquisition stopped on the same flag after ten captures, on 40 m. Those ten captures are archived separately. Their unequal sample counts are excluded from the paired comparison.
- With the bench still powered, the final session repeated the four dwell runs (150 s each in the order 80, 40, 20 and 10 m), then recorded all eight alignments per band. It sampled status again about 50 and 500 ms after any flagged capture. Warm captures finished 2105.7–2119.6 s after USB detection. No chip temperature was recorded.
- Across the three sessions, 20 separate test batches verified all 10,000 four-byte writes. The Pico issued each write through PIO at 2 MHz, then read the register back through I²C1 at 100 kHz. No candidate writes were skipped. Continuous playback does not log the acknowledgement of every write.
- The last commands disabled all outputs. The Pico counted 0 Hz on CLK0 and still found the chip at address `0x60`.

| Follow-up dwell | Status register after stop, at 0 / 50 / 500 ms | CLK0 after stop (MHz) |
|---|---|---:|
| First warm run, 80 m | `0x41` / `0x41` / `0x41` | 3.6517 |
| First warm run, 40 m | `0x41` / `0x41` / `0x41` | 7.1021 |
| First warm run, 20 m | `0x41` / `0x41` / `0x41` | 14.2030 |
| First warm run, 10 m | `0x41` / `0x41` / `0x41` | 28.4046 |
| Final warm run, 80 m | `0x41` / `0x41` / `0x41` | 3.6518 |
| Final warm run, 40 m | `0x41` / `0x41` / `0x41` | 7.1022 |
| Final warm run, 20 m | `0x41` / `0x41` / `0x41` | 14.2030 |
| Final warm run, 10 m | `0x41` / `0x41` / `0x41` | 28.4046 |

Flagged initial status reads are listed below. Arrows mark additional reads about 50 and 500 ms later, where available.

- Startup, `dwell_80m_status` at 164.6 s after USB detection: 0xC1.
- First warm run, `warm_40m_2_status` at 805.1 s after USB detection: 0xC1.
- Final warm run, `warm_40m_2_status` at 2110.5 s after USB detection: 0xC1 → 0x41 → 0x41.

On 40 m the flag recurred at the same warm alignment (offset 11.9271 µs, third of eight). On the final pass, the subsequent two reads were clear and CLK0 counted 7.1008 MHz. No loss of PLL A lock was reported in those reads. Whether the initialization actually recurred or the status read was corrupted remains open. A useful next test is to trigger a scope on this alignment and compare SDA, SCL and the supply at the chip during the handover from PIO writes to hardware I²C readback.

The status byte includes the unused PLL B (`LOL_B`, bit 6). Bit 7 is `SYS_INIT` and bit 5 is `LOL_A`. The counters and status reads are snapshots. The 2 MHz bus clock exceeds the chip's 400 kHz specification. Repeat the stop/status check on the assembled board with its own bus loading and reference clock before choosing an operating rate. Measure the physical envelope under load, then the two-tone spectrum at the transmitter output. [Si5351 datasheet](https://www.skyworksinc.com/-/media/SkyWorks/SL/documents/public/data-sheets/Si5351-B.pdf) · [Earlier rate sweep and limits](../rate-sweep-20261219-195511/report.md)

## Data and reproduction

| Session | Commands and timestamps | CLK0 samples and schedules | Metrics for each alignment |
|---|---|---|---|
| Startup and initial 80 m dwell | [Log](observations.json) | [Raw samples](raw.npz) | [Metrics](results.json) |
| First four-band dwell and ten warm captures | [Log](followup/observations.json) | [Raw samples](followup/raw.npz) | [Metrics](followup/results.json) |
| Repeated four-band dwell and complete warm captures | [Log](repeat/observations.json) | [Raw samples](repeat/raw.npz) | [Metrics](repeat/results.json) |

From the repository root with the [bench wiring and host dependencies](../../firmware/si5351-quicktest/README.md) and firmware `0.1.0-diag-i2c1`, start the acquisition with the bench disconnected. Reconnect USB after at least five minutes. Use a fresh output directory for each run.

```sh
python measurements/four-band-20261220/acquire.py measurements/new-four-band-run
python measurements/four-band-20261220/analyse.py measurements/new-four-band-run
```

To reanalyse the archived data, run `analyse.py` with the original folder and `--stage startup`, the `followup` folder and `--stage warm --partial`, or the `repeat` folder and `--stage warm`.
