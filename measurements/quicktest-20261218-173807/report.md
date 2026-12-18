# Si5351 quick test report

Date 2026-12-18T17:38:07 · tool 0.1.0 · firmware 0.1.0

## First hardware run

The Pico 2 found the CJMCU-5351 breakout at I²C address `0x60`. The module is marked 25 MHz. The bench multimeter read 3.27 V at the breakout input and 3.19 V at the chip. With 14.2000 MHz requested, the Pico counted 20.4909 MHz on GP4. The automated test stopped during setup, before the phase and two-tone measurements. It produced no `raw.npz` or IMD result. [Automated test result](results.json)

## Follow-up measurements

| Check | Observation |
|---|---|
| Normal I²C and CLK0 wiring | After a USB power cycle, all 50 register write/read pairs matched. Commanding low, high, then low on CLK0 gave the same three levels on GP4. [I²C log](restart-174458.json) · [Pin test](integer-174521.json) |
| PLL lock with the CLK0 cable removed | The chip remained accessible over I²C. PLL A reported loss of lock at 14.2 MHz. With a 25 MHz reference, a ×32 PLL multiplier and an output divider of 80 (10 MHz requested), PLL A and PLL B each reported loss of lock when selected, including after several seconds. [Disconnected test](clk0-disconnected-175318.json) |
| Independent frequency setup with CLK0 connected | With the 12 MHz divider from Adafruit's published ClockBuilder example routed to CLK0, the PLL and divider registers read back correctly. GP4 counted 21.684–21.688 MHz and the chip reported loss of lock. [Bench log](clockbuilder-175200.json) · [Register table](https://github.com/adafruit/Adafruit_Si5351_Library/blob/master/Adafruit_SI5351.h) |
| PIO I²C writes | With the CLK0 cable removed and the outputs disabled, all five writes at 1 MHz failed readback. The subsequent I²C scan found no device. An earlier single write at 100 kHz with the outputs disabled also failed readback. A USB power cycle restored I²C access during troubleshooting. [1 MHz log](i2c-disconnected-175330.json) · [100 kHz log](followup.json) |

Other logs cover [both PLLs](pll-ab-174539.json), the [direct crystal clock output](reference-174823.json) and [each output enabled separately](outputs-175013.json). The [first output-selection attempt](outputs-175000.json) ended early when the diagnostic script checked a self-clearing reset bit.

## Resume with a second breakout

Power down, swap only the breakout and leave CLK0 disconnected. Using the same Pico, firmware and wiring, scan for `0x60`, run `init xtal=25000000 f=14200000 target=pll` for a 25 MHz module and read `status` again after one second. Look for `sys_init=0` and `lol_a=0` before reconnecting CLK0 to GP4 with power off. On power-up, repeat initialization, verify 14.2 MHz with `freq`, then run the full quick test. Save the comparison in a new measurement folder.

The cause of the missing PLL lock and its relationship to the PIO readback failure remain open. The phase performance of the transmitter is still unmeasured.
