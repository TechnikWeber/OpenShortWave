# The screens on the bench Pico, 25 December 2026

Firmware 0.1.0 (483cbfc7) on rp2350-bench: the bench build, which runs the display's software without a display (SPI0 and its DMA send every band to no pin, the touch is off). Each screen shown by `gui screen`, 1.5 s later its screenshot (`gui shot stream`, what `tools/osw.py shot` does), then `info`. `stack_free` is what nothing has reached since the start of core 0's 8192 bytes, `core1_stack_free` of core 1's 4096: the deepest use since the start is the stack minus it.

## With screenshots

Before the first: uptime 59.7 s, stack_free 4260 (used 3932), core1_stack_free 3896.

| Screen | Screenshot | Shot in | stack_free | Core 0 used at most | core1_stack_free |
|---|---|---:|---:|---:|---:|
| receive | [receive.png](receive.png) | 0.79 s | 3740 | 4452 | 3896 |
| transmit | [transmit.png](transmit.png) | 0.82 s | 3448 | 4744 | 3896 |
| ft8 | [ft8.png](ft8.png) | 0.80 s | 3448 | 4744 | 3896 |
| ft4 | [ft4.png](ft4.png) | 0.81 s | 3448 | 4744 | 3896 |
| cw | [cw.png](cw.png) | 0.89 s | 3448 | 4744 | 3896 |
| selftest | [selftest.png](selftest.png) | 0.84 s | 3448 | 4744 | 3896 |
| touchcal | [touchcal.png](touchcal.png) | 0.70 s | 3448 | 4744 | 3896 |
| settings | [settings.png](settings.png) | 0.78 s | 3448 | 4744 | 3896 |
| analyser | [analyser.png](analyser.png) | 0.77 s | 3448 | 4744 | 3896 |

## Without screenshots, after a restart

`reboot`, then each screen for 2 s without a screenshot, `info` after each ([noshot.json](noshot.json)).

| Step | Uptime | stack_free | Core 0 used at most | core1_stack_free |
|---|---:|---:|---:|---:|
| after the restart | 4.1 s | 4260 | 3932 | 3896 |
| screen receive | 6.1 s | 4260 | 3932 | 3896 |
| screen transmit | 8.2 s | 4260 | 3932 | 3896 |
| screen ft8 | 10.2 s | 4260 | 3932 | 3896 |
| screen ft4 | 12.2 s | 4260 | 3932 | 3896 |
| screen cw | 14.2 s | 4260 | 3932 | 3896 |
| screen selftest | 16.2 s | 4260 | 3932 | 3896 |
| screen touchcal | 18.2 s | 4260 | 3932 | 3896 |
| screen settings | 20.2 s | 4260 | 3932 | 3896 |
| screen analyser | 22.2 s | 4260 | 3932 | 3896 |
| screen receive | 24.2 s | 4260 | 3932 | 3896 |
| 20 s later | 44.2 s | 4260 | 3932 | 3896 |

Without screenshots core 0 reaches its deepest use while it starts, within 4 s, and never again (commands alone took the bench build without the screens to 1976 bytes at most in an hour of tests): probably the display's start (plat_gui_start), where TinyUSB runs in the waits until USB gets its own interrupt. A screenshot goes deeper, the transmit screen's deepest. Core 1 transmitted nothing here, so the deepest chain of its estimate (the transmit filter's design) did not run.

## The check's commands, after a restart

`reboot`, then the commands of `tools/osw.py check` in groups, `info` after each ([commands.json](commands.json)).

| Commands | stack_free | Core 0 used at most |
|---|---:|---:|
| after the restart | 4260 | 3932 |
| post | 4260 | 3932 |
| i2c scan bus=si | 4260 | 3932 |
| freq 3600000; si status | 3676 | 4516 |
| freq 29600000; si status | 3676 | 4516 |
| freq 14.0M; freq 14000000; freq 14017500 ... | 3676 | 4516 |
| tx status | 3676 | 4516 |
| tx check f=10.12M | 3676 | 4516 |
| freq 14.074M; cat send FA;; cat send ID; | 3676 | 4516 |
| step 100; freq | 3676 | 4516 |
| keys turn 5 | 3676 | 4516 |
| freq 14.074M; usb status | 3676 | 4516 |
| log show | 3676 | 4516 |
| usb tone 1031 | 3676 | 4516 |
| usb tone off | 3676 | 4516 |

The first band change (14.074 to 3.6 MHz) took core 0 from 3932 to 4516 bytes. The same after a restart each, on the console and through CAT as WSJT-X sends it ([bandchange.json](bandchange.json)):

| Run | Step | stack_free | Core 0 used at most |
|---|---|---:|---:|
| A | after the restart | 4260 | 3932 |
| A | freq 3600000 | 3676 | 4516 |
| A | si status | 3676 | 4516 |
| A | freq 14.074M | 3676 | 4516 |
| B | after the restart | 4260 | 3932 |
| B | cat send FA00003600000; | 3676 | 4516 |
| B | cat send FA00014074000; | 3676 | 4516 |

[results.json](results.json): every command and its answer (the screenshots' pixels only in the PNGs).
