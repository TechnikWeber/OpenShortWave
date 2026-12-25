# OSW sound card test, 25 December 2026 18:08

Firmware 0.1.0 (483cbfc7) on rp2350-bench, board D458DE14BB8005D1, through COM6. Both directions at once for 600 s; meanwhile the console asked `usb status` every 2 s and `info` every 30 s. Run with `tools/osw.py audio --minutes 10` on win32.

**13 of 13 checks passed.**

| Group | Check | Result | Detail |
|---|---|---|---|
| radio -> PC | recording | pass | 599 of 599 s searched, from Line (2- OSW audio) |
| radio -> PC | the tone | pass | 1031.0001 Hz in the recording (+0.1 ppm; the radio makes it at exactly 1031 Hz of its own samples, so a resampler on the way would show here) |
| radio -> PC | its level | pass | -12.04 dBFS, the radio sends -12.04 (lower: the recording level of the device in the computer's sound settings) |
| radio -> PC | gaps | pass | none |
| radio -> PC | the radio's skips | pass | 0 after the first 15 s (the radio drops its oldest 16 ms when the computer stops taking them) |
| PC -> radio | playing | pass | to Line (2- OSW audio); the radio saw the stream in 294 of 294 polls |
| PC -> radio | the tone at the radio | pass | 1000.0 Hz, -12.0 dBFS, the median of 294 polls (sent: 1000 Hz, -12.04 dBFS; the computer's volume for the device: 0.0 dB) |
| PC -> radio | packets lost on the way | pass | played minus received changed by -59 samples (-1.2 packets of 1 ms, ± 0.4) in 586 s; allowed 10 packets |
| PC -> radio | the radio's buffer | pass | dropped 0, missing 0 after the first 15 s (the buffer overflowing or running dry) |
| PC -> radio | the computer's clock | pass | 3.3 ppm at the end (-2.4 to 7.1 after the first 15 s), as the radio's loop finds it |
| radio | no restart | pass | uptime 88 to 688 s |
| radio | core 0's stack | pass | at least 3676 bytes never used |
| radio | core 1's stack | pass | at least 3896 bytes never used |

## The radio's counters

Since the test began; played: the samples the computer played, received: those the radio took; fill: the radio's buffer in its samples of 15.625 kHz; ppm: the computer's clock as the radio's loop finds it.

| t | to PC: skips | from PC: received | played - received | dropped | missing | fill | ppm |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 s | 0 | 95808 | 417 | 0 | 0 | 256 | 100.8 |
| 22 s | 0 | 1056528 | 464 | 0 | 0 | 246 | -0.4 |
| 42 s | 0 | 2015808 | 523 | 0 | 0 | 249 | 1.8 |
| 62 s | 0 | 2975808 | 644 | 0 | 0 | 249 | 3.8 |
| 82 s | 0 | 3935856 | 560 | 0 | 0 | 249 | 4.6 |
| 102 s | 0 | 4896096 | 430 | 0 | 0 | 248 | 2.8 |
| 122 s | 0 | 5855856 | 367 | 0 | 0 | 248 | 2.7 |
| 142 s | 0 | 6815856 | 330 | 0 | 0 | 248 | 1.0 |
| 162 s | 0 | 7775904 | 326 | 0 | 0 | 248 | 3.6 |
| 182 s | 0 | 8735904 | 328 | 0 | 0 | 248 | 4.5 |
| 202 s | 0 | 9695904 | 378 | 0 | 0 | 247 | 3.4 |
| 222 s | 0 | 10655904 | 375 | 0 | 0 | 247 | 3.5 |
| 242 s | 0 | 11616480 | 377 | 0 | 0 | 248 | 3.2 |
| 262 s | 0 | 12576000 | 369 | 0 | 0 | 247 | 3.4 |
| 282 s | 0 | 13536336 | 372 | 0 | 0 | 250 | 4.6 |
| 302 s | 0 | 14496000 | 467 | 0 | 0 | 249 | 4.1 |
| 322 s | 0 | 15456336 | 549 | 0 | 0 | 248 | 4.0 |
| 342 s | 0 | 16416144 | 619 | 0 | 0 | 249 | 3.4 |
| 362 s | 0 | 17376000 | 520 | 0 | 0 | 249 | 3.4 |
| 382 s | 0 | 18336192 | 452 | 0 | 0 | 248 | 2.1 |
| 402 s | 0 | 19296096 | 333 | 0 | 0 | 248 | 2.5 |
| 422 s | 0 | 20257008 | 328 | 0 | 0 | 248 | 2.5 |
| 442 s | 0 | 21216672 | 358 | 0 | 0 | 254 | 2.9 |
| 462 s | 0 | 22176096 | 328 | 0 | 0 | 247 | 2.9 |
| 482 s | 0 | 23136720 | 375 | 0 | 0 | 247 | 3.6 |
| 502 s | 0 | 24096432 | 422 | 0 | 0 | 248 | 3.6 |
| 522 s | 0 | 25056144 | 371 | 0 | 0 | 248 | 3.5 |
| 542 s | 0 | 26017008 | 370 | 0 | 0 | 247 | 3.5 |
| 562 s | 0 | 26976144 | 321 | 0 | 0 | 251 | 3.6 |
| 582 s | 0 | 27936144 | 468 | 0 | 0 | 248 | 3.6 |
| 602 s | 0 | 28896720 | 545 | 0 | 0 | 249 | 3.3 |

[results.json](results.json): every poll, the pieces of the recording and the gaps.
