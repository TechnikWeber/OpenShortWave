# Measurements

Reports of bench measurements, one folder per run. `tools/osw_quicktest.py` writes them: `report.md` with figures,
`results.json` with every number, and `raw.npz` with the raw captures and their schedules, so a later analysis can
start from the same data. Demo runs (`--demo`) are not measurements and stay out of the repository.

The phase path through the Si5351, computed and measured; `phase_path.py` draws it from `rate-sweep-20261219-195511`
and `four-band-20261220`:

![IMD3 of the phase over the update rate, computed and measured, and on all four bands](phase-path.png)

`osw-check-*` folders come from `tools/osw.py check`, the bring-up checks of the transceiver firmware
([firmware/osw](../firmware/osw/README.md)): `report.md` and `results.json` with every command and its answer.

- `osw-check-20261223-1716`: the first run on hardware, the bench Pico 2 with the Si5351 module and the bench build
  of commit de3319b; 26 of 26 checks passed. The detail "status 0x20081DD8" of the self-test is a formatting fault of
  that firmware (an unsigned printed from a double, which the PC printed as 0), fixed in the next commit; the Si5351
  itself reported status 0x01 (`si status`). Also tried by hand on that day: settings saved to flash, kept across a
  reboot and written to the other copy on the next save; the firmware's own boot loader request at 1200 baud and a
  new copy of the firmware in 1 s, the settings kept.
- `osw-check-20261223-1803`: the same bench Pico 2 with the bench build of commit ab6367b (the CI's artifact,
  flashed with `tools/osw.py flash` through the firmware's boot loader request); 26 of 26 checks passed, and the
  self-test now shows the Si5351's status as it is, 0x01 (no flags, revision 1).
- `osw-check-20261224-2316`: the same bench Pico 2 with the bench build of commit 0101ef6 (the CI's artifact, copied
  onto the boot loader's drive), the first with the USB sound card running: 27 of 27 checks passed, the new one
  "usb: sound card answers". Before it the firmware ran ten minutes without a restart, and five recordings from the
  sound card's microphone started and stopped its stream without a panic (HISTORY.md, item y).
- `osw-check-20261225-1507`: the same bench Pico 2 with the bench build of commit 8e9ed8d, USB in an interrupt of
  its own (HISTORY.md, item z10), after an hour of both directions of the sound card: 27 of 27 checks passed. The run
  before it failed two of the synthesizer's points: the console now answers so fast that `si status` came while
  PLL B still relocked after the band change (status 0x41, LOL_B; 20 ms later always 0x01). The check now waits up
  to 100 ms for the lock and notes how long it took (`settle_ms`: at most 16 ms here).
- `osw-check-20261225-1601`: the same bench Pico 2 with the bench build of commit 0005b86, which waits for the PLLs'
  lock after a reset (HISTORY.md, item z11): 27 of 27 checks passed, and `si status` right after `freq` found the
  synthesizer locked at each of the eleven frequencies at the first try (`settle_ms`, one console round trip, at most
  10.6 ms). A separate run of 48 tunings across the bands, 36 of them with a PLL reset, found the status 0x01 every
  time; `si status` sent right after the answer to `freq` answered after 9.7 ms in the median, against 4.9 ms
  without a reset: the wait costs about 5 ms a band change.

- `osw-check-20261225-1808`: the same bench Pico 2 with the bench build of commit 483cbfc, which runs the display's
  software without a display and has core 0's stack in both scratch banks (8 kB): 27 of 27 checks passed.

`osw-screens-*` folders hold the screens as the bench build draws them without a display, each with both cores'
stacks after it (`report.md`, `results.json`, a PNG a screen): a script of the session of 25 December 2026, through
`tools/osw.py` (`gui screen`, `gui shot stream`, `info`).

- `osw-screens-20261225-1806`: the bench Pico 2 with the bench build of commit 483cbfc. Core 0 used 3932 of its 8192
  bytes within 4 s of its start and no more on any of the nine screens; a band change took it to 4516, on the
  console or through CAT (`commands.json`, `bandchange.json`), a screenshot to 4744 (the transmit screen's, 4452 the
  receive screen's): more than the 4096 it had before. Core 1 used 200 of its 4096 (nothing transmitted). The other
  runs restarted the radio first: each screen without a screenshot (`noshot.json`), the check's commands one group
  at a time, a band change on the console and through CAT.

`osw-audio-*` folders come from `tools/osw.py audio`, the test of the USB sound card in both directions at once with
the console busy ([firmware/osw](../firmware/osw/README.md), Test program): `report.md` with the checks and the
radio's counters, `results.json` with every poll, the pieces of the recording searched and the gaps found.

- `osw-audio-20261225-1712`: the bench Pico 2 with the bench build of commit 0005b86, ten minutes: 12 of 12 checks
  passed. The radio's tone arrived at 1031.0001 Hz and -12.04 dBFS, without a gap in 599 s and without a skip; the
  PC's tone arrived at the radio at 1000.0 Hz and -12.0 dBFS in all 294 polls, nothing dropped or missing, the PC's
  clock 1.6 ppm off as the radio's loop found it (-3.8 to 11.1 after the first 15 s). The samples Windows played
  minus those the radio received scattered between -58 and +563 (Windows reports its playback position in steps of
  its audio engine's 10 ms), and the line through them changed by +118 samples in 586 s (+2.5 packets, +-0.5),
  while the radio's buffer held 244 to 255 samples: nothing lost on the way. No restart, `stack_free` at least 2120.
  Two runs before it (one and ten minutes, 12 of 12 each) came from the tool before the last corrections of its
  report and are not kept.
- `osw-audio-20261225-1808`: the same bench Pico 2 with the bench build of commit 483cbfc, the screens running
  without a display, ten minutes: 13 of 13 checks passed (the thirteenth: core 1's stack, new in `info`). The radio's
  tone arrived at 1031.0001 Hz and -12.04 dBFS without a gap in 599 s and without a skip; the PC's tone arrived at
  1000.0 Hz and -12.0 dBFS in all 294 polls, nothing dropped or missing, the line through played minus received
  changed by -59 samples in 586 s (-1.2 packets, +-0.4), the radio's buffer held 234 to 255 samples, the PC's clock
  3.3 ppm off (-2.4 to 7.1). No restart; core 0's `stack_free` at least 3676 (reached before the test, in the check's
  first band change: osw-screens-20261225-1806), core 1's 3896.
