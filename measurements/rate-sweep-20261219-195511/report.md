# Si5351 phase update rate sweep

On the replacement 25 MHz breakout, the Pico measured CLK0 phase at up to **66,250 updates/s** with a 3.75 MHz I²C clock. At the next tested rate, 67,500/s, a four-byte register update needed 15.0 µs in a 14.8 µs slot. The scheduler rejected that pattern before playing it. In a separate bus test, the next faster I²C clock, 4.286 MHz, failed all 1,000 register checks.

## Measured phase

Firmware `0.1.0-diag-i2c1`, nominal 14.2 MHz carrier, PLL updates, null-synchronous timing and automatic register selection. Each row uses eight different alignments of the tones to the update grid. Actual rate is the firmware's scheduled update count divided by the period. IMD3 is a power mean computed from the measured CLK0 phase and the modeled envelope with projection, as in the [16 kS/s bench test](../quicktest-20261219-154715/report.md). Measuring the assembled transmitter's RF output is a separate test.

| Tones (Hz), period | I²C (MHz) | Actual updates/s | IMD3 from commanded phase (dBc) | IMD3 from measured phase (dBc) | Mean RMS phase error (mrad) |
|---|---:|---:|---:|---:|---:|
| 700 / 1,900, 10 ms | 1 | 15,600 | −50.0 | −50.1 | 4.0 |
| 700 / 1,900, 10 ms | 1 | 16,800 | −50.9 | −50.8 | 4.0 |
| 700 / 1,900, 10 ms | 2 | 24,000 | −57.4 | −57.2 | 4.2 |
| 700 / 1,900, 10 ms | 2 | 34,800 | −64.0 | −62.8 | 4.3 |
| 700 / 1,900, 10 ms | 3 | 50,400 | −70.6 | −69.5 | 4.4 |
| 750 / 2,000, 4 ms | 3 | 52,500 | −70.6 | −67.6 | 4.3 |
| 750 / 2,000, 4 ms | 3.75 | 66,250 | −74.8 | −68.1 | 4.7 |

The nominal 16,000/s null-synchronous setting scheduled 156 updates in 10 ms. For the original two tones, 2 MHz I²C improved measured IMD3 by about 12 dB at 34,800/s relative to 16,800/s at 1 MHz. The shorter test period raised the attainable update rate while staying within 512 entries per period and keeping an integer number of tone cycles. Within that second tone pair the measured improvement from 52,500 to 66,250/s was 0.5 dB. The individual 66,250/s captures reached a worst IMD3 of −63.7 dBc. These measurements establish operating points on one breakout, sampled at eight alignments.

## Where the limits appeared

- **Time available for a write.** On the 10 ms grid, 1 MHz I²C accommodated 16,800/s. At 18,000/s a transfer needed 56.2 µs in a 55.4 µs slot. At 2 MHz, 34,800/s fit and 36,000/s did not. At 3 MHz the 10 ms test reached its buffer ceiling at 51,600/s (516 entries). With the shorter period at 3 MHz, 52,500/s fit and 53,750/s did not. Grid rejections describe the tested schedule and alignment.
- **I²C signaling.** Each of 1,000 four-byte writes read back correctly at 3, 3.333 and 3.75 MHz. At 4.286 MHz there were 994 mismatches and six failed reads. At 5 MHz there were 999 mismatches. Subsequent control reads succeeded, but PLL A reported loss of lock and CLK0 measured 5.8629 MHz after reinitialization. Before the final phase runs, PLL A locked again and CLK0 measured 14.2016–14.2017 MHz. These bus rates exceed the 400 kHz datasheet specification. [Skyworks Si5351 datasheet](https://www.skyworksinc.com/-/media/SkyWorks/SL/documents/public/data-sheets/Si5351-B.pdf)
- **Short continuous runs.** The instrument played the 50,400/s and 66,250/s patterns for 20 seconds each. PLL A reported lock after each run. After the faster run a separate 1,000-write readback test passed at 3.75 MHz. The firmware does not record an acknowledgement for each update during continuous playback. At the end, all outputs were disabled and the scan still found the chip at 0x60.

## Measurement files

- The original tone pair has a [schedule grid](schedule-grid.json), [capture commands and readbacks](captures.json), [phase metrics](phase-metrics.json) and [raw samples with schedules](raw.npz).
- The [short-period exploration and bus checks](short-period-grid.json) include a 5 ms schedule probe. The [status and frequency recheck](recheck.json) records the loss of lock.
- The final tone pair has a [4 ms schedule grid](four-ms-grid.json), [capture commands and continuous run](four-ms-captures.json), [phase metrics](four-ms-phase-metrics.json) and [raw samples with schedules](four-ms-raw.npz).
