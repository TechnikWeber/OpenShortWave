# OSW sound card test, 25 December 2026 17:12

Firmware 0.1.0 (0005b867) on rp2350-bench, board D458DE14BB8005D1, through COM6. Both directions at once for 600 s; meanwhile the console asked `usb status` every 2 s and `info` every 30 s. Run with `tools/osw.py audio --minutes 10` on win32.

**12 of 12 checks passed.**

| Group | Check | Result | Detail |
|---|---|---|---|
| radio -> PC | recording | pass | 599 of 599 s searched, from Line (2- OSW audio) |
| radio -> PC | the tone | pass | 1031.0001 Hz in the recording (+0.1 ppm; the radio makes it at exactly 1031 Hz of its own samples, so a resampler on the way would show here) |
| radio -> PC | its level | pass | -12.04 dBFS, the radio sends -12.04 (lower: the recording level of the device in the computer's sound settings) |
| radio -> PC | gaps | pass | none |
| radio -> PC | the radio's skips | pass | 0 after the first 15 s (the radio drops its oldest 16 ms when the computer stops taking them) |
| PC -> radio | playing | pass | to Line (2- OSW audio); the radio saw the stream in 294 of 294 polls |
| PC -> radio | the tone at the radio | pass | 1000.0 Hz, -12.0 dBFS, the median of 294 polls (sent: 1000 Hz, -12.04 dBFS; the computer's volume for the device: 0.0 dB) |
| PC -> radio | packets lost on the way | pass | played minus received changed by +118 samples (+2.5 packets of 1 ms, ± 0.5) in 586 s; allowed 10 packets |
| PC -> radio | the radio's buffer | pass | dropped 0, missing 0 after the first 15 s (the buffer overflowing or running dry) |
| PC -> radio | the computer's clock | pass | 1.6 ppm at the end (-3.8 to 11.1 after the first 15 s), as the radio's loop finds it |
| radio | no restart | pass | uptime 4414 to 5015 s |
| radio | core 0's stack | pass | at least 2120 of 4096 bytes never used |

## The radio's counters

Since the test began; played: the samples the computer played, received: those the radio took; fill: the radio's buffer in its samples of 15.625 kHz; ppm: the computer's clock as the radio's loop finds it.

| t | to PC: skips | from PC: received | played - received | dropped | missing | fill | ppm |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 s | 0 | 95760 | 135 | 0 | 0 | 255 | 102.6 |
| 22 s | 0 | 1055760 | 38 | 0 | 0 | 245 | -1.6 |
| 42 s | 0 | 2015808 | 93 | 0 | 0 | 249 | -0.6 |
| 62 s | 0 | 2975808 | 141 | 0 | 0 | 248 | 4.4 |
| 82 s | 0 | 3935856 | 44 | 0 | 0 | 246 | 3.5 |
| 102 s | 0 | 4895856 | -7 | 0 | 0 | 246 | 3.6 |
| 122 s | 0 | 5855904 | -6 | 0 | 0 | 247 | 3.5 |
| 142 s | 0 | 6815856 | 34 | 0 | 0 | 247 | 3.5 |
| 162 s | 0 | 7775904 | 133 | 0 | 0 | 249 | 3.5 |
| 182 s | 0 | 8735904 | 180 | 0 | 0 | 249 | 3.5 |
| 202 s | 0 | 9695904 | 179 | 0 | 0 | 250 | 3.5 |
| 222 s | 0 | 10655904 | 417 | 0 | 0 | 248 | 2.7 |
| 242 s | 0 | 11615952 | 417 | 0 | 0 | 249 | 3.8 |
| 262 s | 0 | 12575952 | 325 | 0 | 0 | 249 | 3.5 |
| 282 s | 0 | 13535952 | 82 | 0 | 0 | 249 | 3.4 |
| 302 s | 0 | 14496000 | -11 | 0 | 0 | 249 | 2.9 |
| 322 s | 0 | 15456000 | 90 | 0 | 0 | 248 | 1.6 |
| 342 s | 0 | 16416000 | 142 | 0 | 0 | 248 | 3.8 |
| 362 s | 0 | 17376000 | 37 | 0 | 0 | 247 | 4.2 |
| 382 s | 0 | 18336048 | 92 | 0 | 0 | 248 | 3.6 |
| 402 s | 0 | 19296048 | 44 | 0 | 0 | 247 | 3.0 |
| 422 s | 0 | 20256096 | 43 | 0 | 0 | 247 | 3.5 |
| 442 s | 0 | 21216048 | 135 | 0 | 0 | 247 | 3.5 |
| 462 s | 0 | 22176096 | 180 | 0 | 0 | 249 | 3.5 |
| 482 s | 0 | 23136144 | 131 | 0 | 0 | 248 | 3.2 |
| 502 s | 0 | 24096144 | 274 | 0 | 0 | 249 | 3.7 |
| 522 s | 0 | 25056096 | 563 | 0 | 0 | 249 | 3.5 |
| 542 s | 0 | 26016144 | 374 | 0 | 0 | 249 | 3.4 |
| 562 s | 0 | 26976144 | 213 | 0 | 0 | 249 | 3.0 |
| 582 s | 0 | 27936144 | 36 | 0 | 0 | 249 | 3.6 |
| 602 s | 0 | 28896144 | 91 | 0 | 0 | 249 | 1.6 |

[results.json](results.json): every poll, the pieces of the recording and the gaps.
