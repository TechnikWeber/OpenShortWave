# OSW firmware check, 25 December 2026 16:01

Firmware 0.1.0 (0005b867) on rp2350-bench, board D458DE14BB8005D1, through COM6. Run with `tools/osw.py check`.

**27 of 27 checks passed.**

| Group | Check | Result | Detail |
|---|---|---|---|
| system | firmware answers | pass | 0.1.0 0005b867 |
| system | clock 150 MHz | pass | 150000000 Hz |
| system | program below the settings | pass | 848 kB |
| self-test | si5351 | pass | status 0x01 |
| self-test | core1 | pass | 5 ticks in 5 ms |
| self-test | flash_layout | pass | 848 kB used |
| self-test | chip_temp | pass | 19.6 C |
| si5351 | answers on its bus at 0x60 | pass | 0x60 |
| si5351 | 3.600 MHz locked, plan in range | pass | MS 52, VCO 751.3 MHz, step 0.46 Hz, bank 80m |
| si5351 | 5.360 MHz locked, plan in range | pass | MS 34, VCO 730.6 MHz, step 0.70 Hz, bank 40m |
| si5351 | 7.100 MHz locked, plan in range | pass | MS 26, VCO 739.6 MHz, step 0.92 Hz, bank 40m |
| si5351 | 10.120 MHz locked, plan in range | pass | MS 18, VCO 729.5 MHz, step 1.32 Hz, bank 20m |
| si5351 | 14.200 MHz locked, plan in range | pass | MS 12, VCO 682.2 MHz, step 1.99 Hz, bank 20m |
| si5351 | 18.100 MHz locked, plan in range | pass | MS 12, VCO 869.4 MHz, step 1.99 Hz, bank 20m |
| si5351 | 21.200 MHz locked, plan in range | pass | MS 8, VCO 678.8 MHz, step 2.98 Hz, bank 10m |
| si5351 | 24.950 MHz locked, plan in range | pass | MS 8, VCO 798.8 MHz, step 2.98 Hz, bank 10m |
| si5351 | 27.185 MHz locked, plan in range | pass | MS 8, VCO 870.3 MHz, step 2.98 Hz, bank 10m |
| si5351 | 28.500 MHz locked, plan in range | pass | MS 6, VCO 684.3 MHz, step 3.97 Hz, bank 10m |
| si5351 | 29.600 MHz locked, plan in range | pass | MS 6, VCO 710.7 MHz, step 3.97 Hz, bank 10m |
| si5351 | 20 steps across 20 m without a PLL reset | pass | resets 144 -> 144 |
| si5351 | no loss of lock latched | pass | ok |
| transmit | outputs safe | pass | state rx |
| transmit | 30 m is receive only | pass | receive only: the board transmits on 80, 40, 20 and 10 m |
| cat | FA answers the dial | pass | FA00014074000; |
| cat | identifies as a TS-480 | pass | ID020; |
| controls | five detents of 100 Hz | pass | 14074000 -> 14074500 |
| usb | sound card answers | pass | to the PC idle, from the PC idle |

## Synthesizer plans

| f | band | bank | MS | VCO | step |
|---:|---|---|---:|---:|---:|
| 3.600 MHz | 80m | 80m | 52 | 751.3 MHz | 0.46 Hz |
| 5.360 MHz | 60m | 40m | 34 | 730.6 MHz | 0.70 Hz |
| 7.100 MHz | 40m | 40m | 26 | 739.6 MHz | 0.92 Hz |
| 10.120 MHz | 30m | 20m | 18 | 729.5 MHz | 1.32 Hz |
| 14.200 MHz | 20m | 20m | 12 | 682.2 MHz | 1.99 Hz |
| 18.100 MHz | 17m | 20m | 12 | 869.4 MHz | 1.99 Hz |
| 21.200 MHz | 15m | 10m | 8 | 678.8 MHz | 2.98 Hz |
| 24.950 MHz | 12m | 10m | 8 | 798.8 MHz | 2.98 Hz |
| 27.185 MHz | 11m | 10m | 8 | 870.3 MHz | 2.98 Hz |
| 28.500 MHz | 10m | 10m | 6 | 684.3 MHz | 3.97 Hz |
| 29.600 MHz | 10m | 10m | 6 | 710.7 MHz | 3.97 Hz |

[results.json](results.json): every command and its answer.
