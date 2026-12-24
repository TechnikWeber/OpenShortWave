# Measurements

Reports of bench measurements, one folder per run. `tools/osw_quicktest.py` writes them: `report.md` with figures,
`results.json` with every number, and `raw.npz` with the raw captures and their schedules, so a later analysis can
start from the same data. Demo runs (`--demo`) are not measurements and stay out of the repository.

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
  sound card's microphone started and stopped its stream without a panic (NEXT.md, item y).
