# History

What was done, found, decided and measured, the newest at the top. What is open is in [NEXT.md](NEXT.md); a point that
is done moves here from there. The code and the documents cite the items below as z8, P1, S1, D7 and so on.

The paths and names are those of their day. Since 27 December 2026 `hardware/osw` is `hardware/osw-25w`, the generator
of the placement, `board.py`, is `hardware/tools/schgen/osw_25w/placement.py`, and the scripts there take their board
with `--board`. "NEXT.md" in an older text means this file. The list called Next with its nine items stands
[below](#the-list-next-up-to-27-december-2026).

## The software and one repository, 23 to 28 December 2026

1. **The software of v0.3: M0 to M5 written, 24 December 2026** ([firmware/osw](firmware/osw/README.md);
   items q to z5). The owner
   approved all 30 points of the proposal on 23 December 2026 and added one wish: the two buttons and the push of the
   encoder are freely assignable, PTT included, so the radio can be used portable (in M0: `keys map`, a control with
   `ptt_hold` is a momentary switch). M0: the core without hardware, tested on the PC (Si5351 plans, bands, the 25 W
   limits of `sim/pa`, the transmit protection, controls, settings and calibration in two flash copies, event log and
   black box, radio state, CAT as a TS-480); about 50 console commands and one per setting with text or JSON answers, a power-on
   self-test, the console simulator `osw_sim`; transmit requests get the protection's verdict and are refused until M2
   (the outputs stay safe). The CI builds the firmware for the board and for the bench Pico 2 and runs the PC tests;
   on this Windows PC Smart App Control blocks the freshly built test programs (and the pico-sdk's own helpers
   picotool and pioasm, which it builds itself), so the CI runs the tests and builds the firmware (before a commit on
   `main`: the working tree as a snapshot on a work branch, which the CI tests as well). Next:
   - a. Done 23 December 2026: the bench build on the bench Pico 2 (the quick test's, with the Si5351 module),
     `tools/osw.py check` 26 of 26 ([measurements/osw-check-20261223-1716](measurements/README.md)); flash store,
     reboot and the update over USB (1200 baud) tried by hand. It found one fault (a self-test detail printed
     with the wrong format), fixed. The CI runs the same check against `osw_sim` for the board and the bench.
   - b. Done 23 December 2026: the bench build of commit ab6367b on the bench Pico, check 26 of 26
     ([measurements/osw-check-20261223-1803](measurements/README.md)). Later firmware the same way: `tools/osw.py
     flash` (each CI artifact downloaded with the owner's yes).
   - c. Libraries for M1 and later, each download to be approved by the owner. Done 23 December 2026: LVGL 9.6.1
     (MIT) in `firmware/osw/lib/lvgl`, only the parts OSW uses (9.7 MB; frogfs, MPL-2.0, left out), with
     `src/gui/lv_conf.h`; it compiles in the CI for the board and on the PC with the sanitizers, and is not linked
     yet. Still to come: CMSIS-DSP (if the own DSP code is too slow), ft8_lib (M4; done). FreeRTOS-Kernel: not
     needed, the owner's decision of 24 December 2026 (item z7). No local Arm toolchain or pico-sdk while Smart App Control blocks
     their helpers; SDL2 and Emscripten for the simulator with the display can run in the CI.
   - d. Done 24 December 2026, point 24 of the plan: the general-coverage receive range and the bank limits against
     `sim/filters` (`rx_coverage()`; sim/filters/README.md, Between the bands). The range stays 2.5–33 MHz: through
     its best bank the receiver loses at most 12.2 dB in the filters (at 2.5 MHz), and the detector's response at 3f
     stays at least 58.6 dB below the signal. The bank limits move from 4.4, 8 and 16.8 MHz to 5.244, 9.651 and
     19.791 MHz, where the losses of two banks cross (10.1, 12.0 and 9.2 dB): up to 16 dB less loss just above the
     old limits; 17 m now comes through the 20 m bank (8 dB instead of 12.6 dB). Written 24 December 2026, approved
     by the owner: the S-meter corrected between the bands by the filters' extra loss (up to 10.9 dB; `rx_extra()` in
     sim/filters, the table `rxloss_tab.c` from `tools/gen_rxloss.py`, `bands_rx_extra_db`); the spectrum and the AGC
     take it too, `rx smcal` and `cal smtap` refer a band's calibration to the middle of its band, the simulator has
     the same loss and the receiver's own noise behind the filters, and the CI checks that the table is current.
     Still open from the plan: a USB product id from
     Raspberry Pi (the owner applies; until then the pico-sdk's id with the serial number `OSW-…`).
   - e. Done 23 December 2026 (the owner's wish): the mockup of the six screens is in the repository
     (`firmware/osw/tools/ui_mockup.py`, `firmware/osw/docs/ui`), on the display of osw-3d-display.png (render3d.py
     with screen3d.py) and in the 3D view (buttons for the six screens), and in the blog. The firmware's own screens
     (LVGL, M1) replace it once they exist: then screenshots of the simulator instead of the mockup.
   - f. Done 23 December 2026 (plan points 5, 20, 27, 28 and 30): the receive screen of the mockup in the firmware,
     in LVGL (status line, frequency with tap-to-step digits, S-meter, keys and sheets for band, mode, filter and
     DSP), spectrum and waterfall drawn by OSW itself (48 kHz, band plan, passband; tap and drag tune), on an FFT with
     averaging and an S-meter in dBm (`src/dsp`, `src/app/rx.c`); fonts from DejaVu (`tools/gen_fonts.py`). The
     simulator runs it on the PC (`osw_sim --gui`) and in the browser
     ([sim](https://technikweber.github.io/OpenShortWave/sim/), Emscripten 7.0.5 in the Pages workflow), its receiver
     on an invented band (`platform/host/simband.c`: SSB, CW, FT8, AM, FM, carriers on 80–10 m). The GUI tests check
     the drawn screen pixel by pixel and keep screenshots in the CI.
   - g. Done 23 December 2026 (plan point 19, the owner's go of the same day, "with sound"): the receive DSP
     (`src/dsp/rxdsp.c`): the LO 12 kHz above the dial (low IF), DC removal, I/Q correction per band from the
     calibration, decimation by 6 to 15.625 kHz, the channel filter of the filter width (Kaiser, 70 dB), the AGC in
     four steps with a look-ahead of 4 ms, SSB, CW (pitch 600 Hz), AM and FM, volume and mute. The simulator plays
     it in the browser (WebAudio, the button Sound). Console: `rx vol`, `mute`, `pitch`, `iq`, `audio` (level and
     strongest tone, so the PC can check what the radio sounds like). The key actions filter_next, agc_next, nr, nb,
     notch, mute and knob_fn work; knob_fn makes the knob set the volume, the filter or the RIT. Noise reduction,
     noise blanker, notch and squelch: item o. On the Cortex-M33 the CW filter (511 taps) may cost
     too much: then CMSIS-DSP, or fold the symmetric taps.
   - h. Done 23 December 2026 (the same go): the other five screens in LVGL, as in the mockup (firmware README, The
     display): bands as tiles with a keypad for any frequency, transmit (PWR sets the band's limit; the verdict of
     the protection), FT8 (the slot by UTC, a real waterfall of the audio), CW (a zoomed spectrum from the receiver's
     I/Q, the keyboard), the self-test (the checks of the start, REPEAT); the menu switches them, and the controls'
     menu and sheet actions reach the display. What comes later says which milestone brings it. Later: the screens'
     pixel buffer (`gk_pool`, 60 kB) can share the receive waterfall's memory if FT8 decoding (M4) needs the RAM.
     The PC tests hung after this step: LVGL's 64 kB heap ran out on the 64-bit test machine with the band sheet
     open, and LVGL's assertion looped forever. Fixed: 128 kB on 64 bits, an assertion aborts, `gui status` shows the
     heap (32 bits, as on the RP2350: 21 kB for the receive screen, 37 kB at most with the band sheet, of 62 kB);
     the CI now ends a hang after five minutes and prints its stack.
   - i. Written 23 December 2026 (the same go): the drivers of M1, compiled by the CI, not yet run on hardware
     (firmware README, The display and The receiver): the codec (registers over I2C, I2S both ways by one PIO state
     machine, endless DMA rings, core 1 runs the receiver between its ticks and writes the audio, interpolated to
     93.75 kHz, to the DAC), the ST7796S (LVGL's driver, SPI0 with DMA, two bands), the touch (XPT2046 through the
     SC18IS606, polled), with the console groups `codec`, `lcd` and `touch` for the first start. To do on the board:
     measure the load of core 1 (`codec status`; if the 511-tap CW filter is too slow: CMSIS-DSP or folded taps),
     check the picture's orientation and colours (`lcd`), calibrate the touch (MENU, Touch; step k), I and Q the
     right way round (`codec swap`), the test tone (`codec tone`). A new filter width designs the channel filter
     on core 1 in single precision (24 December 2026; before in double precision, some ms: a click). RAM: 490 of
     512 kB (the bench build 452 kB; 498 kB with the USB sound card of item m), after the screens were made to share
     one memory (`gk_pool`, 181 kB; with the drivers the firmware first needed 576 kB). FT8 decoding (M4) runs
     whatever the screen and needs its own memory; the reserves then: the display's bands (38 kB, half with 10 rows),
     the waterfall's depth, the spectrum drawn without a canvas of its own (63 kB).
   - j. The owner's decisions of 23 December 2026 on the proposals after step i: (1) a front panel in the browser
     for the real radio after M2, a static page on GitHub Pages next to the flasher and the simulator (Web Serial
     for the console and CAT, the radio's USB sound card, a headset on the PC, the space bar as PTT; Chrome and
     Edge); (2) a PTT watchdog with M2: a transmission keyed from the PC ends when the PC has sent nothing for about
     1 s; (3) done: the double push of the encoder switches the knob's function by default (a control with
     ptt_toggle acts at once); (4) done, the owner's choice of 23 December 2026 (of a pin of the TCA9555 at the
     other end of the board and GPIO1 of the touch bridge): the display's reset under the firmware's control instead
     of only R1022/C1021 (the controller has no CS, so a reset in the middle of a transfer leaves it out of step),
     from GPIO1 of U1003 through the new R1032 (1 kΩ, like R1031 in T_CS), routed on B.Cu (21 mm, two vias); DRC
     and parity clean, the layout check passes; the firmware pulses it at every start (`lcd reset`); (5) done: the
     Arm compiler's packages from GitHub's cache (`.github/actions/arm-gcc`).
   - k. Written 23 December 2026: the guided touch calibration (firmware README, The display): four crosses, the
     panel's mean raw reading of each tap, an affine map by least squares (`src/core/touchcal.c`, tested with a
     panel turned and askew, with and without a shaky finger), SAVE, REPEAT, BACK; from MENU (Touch), from CALIB. on
     the self-test screen and by `gui screen touchcal`. On the board it needs real taps and runs with the default
     map of `touch.c` even when that is far off (every tap counts while the crosses are shown).
   - l. Written 23 December 2026: the screenshot over USB (firmware README, Test program). The board has no frame
     buffer, so `gui shot` has the screen drawn once more and sends each band of 20 rows as it goes to the display
     (RGB565 in base64, one line of JSON of about 410 kB); `tools/osw.py shot` makes a PNG of it, `--wait` saves one
     at each press of the control with the action screenshot (an event while `events on`). Not while transmitting
     (core 0 would read PTT only afterwards), at most 8 s. The simulator sends the same with `gui shot stream`; the
     CI checks one band against the frame buffer and keeps the picture of `osw.py shot` (folder `screens`).
   - m. Written 23 December 2026: the USB sound card (firmware README, USB), UAC2 with TinyUSB 0.18 of the pico-sdk
     (no download): the PC's microphone is the receiver's audio, its speaker the radio's transmit audio, 48 kHz,
     16 bits, one channel each way; the serial ports keep interfaces 0 and 2, bcdDevice 1.01. The rate converters
     (`src/dsp/resamp.c`: by 3 and 128/125, flat to 4 kHz, spurs 60 dB down; tested with tones both ways) and the
     loop that follows the PC's clock (`src/app/uac.c`, tested with the PC 300 ppm fast and 500 ppm slow) run on
     core 0; core 1 takes the PC's samples at the codec's pace. `usb status`, `usb tone`, `usb monitor`. RAM about
     7 kB more. To do on the bench or the board: the PC finds the sound card (Windows, Linux), WSJT-X records the
     tone of `usb tone 1000` and plays into `usb status`; then whether a slow loop of core 0 (the display) leaves
     gaps towards the PC. On the bench Pico 25 December 2026: Windows finds it (item z8), the tone goes both ways
     through DirectShow and winmm, and a slow pass of core 0's loop did leave gaps, now fixed (item z10). The gap
     test and the long run both ways are a command of the test program since then (`tools/osw.py audio`, item
     z13). Still to do: Linux, and WSJT-X itself.
   - n. Written 24 December 2026: the measurement of the receive I/Q correction (firmware README, The receiver):
     `rx iqcal [f=] [apply]` on a steady carrier 1.5-40 kHz from the LO (`src/dsp/iqcal.c`: DFTs of I and Q at the
     carrier in 40 Hann blocks), with the image before and after and the checks that refuse a bad one; the spectrum
     and the waterfall are corrected too; `rx smcal <dBm>` sets the S-meter per band on a carrier of known level
     (`smeter_db` in the calibration). The simulator got `sim iq` and `sim carrier`, and its receiver now runs as
     core 1 would, also while core 0 waits. To do on the board: `rx iqcal` and `rx smcal` per band with a signal
     generator, then with the own transmitter through the tap once M2 can transmit (the guided calibration of M3).
   - o. Written 24 December 2026: the noise blanker (on the band's I/Q before the filters), noise reduction in three
     steps and the automatic notch (`src/dsp/anr.c`, on the audio's spectrum: minimum-statistics noise, a
     decision-directed Wiener gain; the notch on steady peaks, not in CW) and the squelch (`rx sql`, the
     loudspeaker only; SQL in the DSP sheet). First tried in Python: the pauses of speech-like bursts 10, 14 and
     18 dB quieter, the speech 0.3 dB; a carrier −40 dB, also under speech. RAM about 7 kB more. To do on the board:
     the load of core 1 with all of it on (`codec status`), and listening.
   - p. Written 24 December 2026: **milestone M2, transmitting** (firmware README, The transmitter). `src/app/tx.c`
     follows the protection: the plan of each transmission, the chain on core 1 (SSB, AM, FM, the keyed carrier),
     the microphone, the PC's audio and the test tones, the straight key and the iambic keyer A/B with the
     sidetone, CW from text and four CW memories (`cw` group, the CW screen's SEND), the hand-over of the
     Si5351's bus to the PIO and back, the PTT watchdog (a CAT transmission ends after 1 s without a word from the
     PC), events and the console groups `tx` and `cw`. `platform/rp2350/txhw.c`: the PWM ring by DMA, the PIO's
     frames in batches, the ADC stream of the microphone, FWD and REF, and a trip interrupt every 8 µs on core 1
     with the fast checks of `src/core/txfast.c` (REF against FWD; FWD below half of what V_ENV gives, rule 36, in
     48 µs; the chain late). `hal_lock` no longer turns the interrupts off; no flash write while transmitting. The
     protection now waits for CLK2 before the drive. The host simulates the PWM, the PIO's frames into the
     Si5351, the stage into an antenna and the detectors, and `osw_tests tx` transmits end to end: tones at 5 W,
     two tones, an open line (REF trips), a lost drive (FWD trips before V_ENV is up), core 1 stalled (late), CAT
     with the watchdog, PTT with the microphone at 25 W, a straight key and iambic B with the hang, CW text and the
     memories, the tuning carrier; PLL B whole at the carrier afterwards and a frequency change that waited. RAM of
     the board build: 504 of 512 KiB (98.5 %) with M2, before the ADC's ring and the microphone's FIFO were trimmed
     (1.9 kB); the reserves are those of item i. To do on the
     bench Pico (with the owner's yes for the image): the PIO's frames on the Si5351 module; on the board: the PWM
     word's latency, si_lat and env_lead (`tx cfg`) against the opposite sideband and the IMD through the tap (M3),
     the load of core 1, then the first transmissions into a dummy load at rising power.
   - q. Written 24 December 2026: **milestone M3, the calibrations** (firmware README, Calibration;
     `src/app/txcal.c`): `cal polar` (the stage's characteristic, magnitude and phase over its supply, from a stepped
     carrier through the tap, each step between two at full so the drift between the transmitter's and the codec's
     clocks drops out; the Si5351's latency from a sweep of the two-tone's distortion), `cal iqtap` and `cal smtap`
     (the receiver's I/Q balance and S-meter on the own carrier through the tap, no signal generator), `cal freq`
     (the crystal against WWV, CHU or RWM), `cal hold` with `pwr` and `venv` (a wattmeter and a multimeter), `cal
     vin`, `cal ipa`, and `cal sweep` (power and efficiency across the band: the check of the windings and the helper
     for tuning a class E stage). On the simulated board, whose stage has its own AM-AM and AM-PM (`sim pa`) and
     whose Si5351 is 115 PIO cycles late (`sim tx`): `cal polar` finds the latency (392 for 397 cycles) and takes
     IMD3 from −29.2 to −38.8 dBc, `cal freq` finds a crystal 1.5 ppm fast as 1485 ppb, `cal smtap` corrects the
     simulator's S-meter, which is right, by 0.23 dB. To do on the board: each routine per band into a dummy load.
   - r. Written 24 December 2026: the transmit screen of M3 and the speech processing (`src/dsp/speech.c`): the
     equaliser (shelves at 250 Hz and 2.5 kHz, a peak at 1.2 kHz, ±12 dB; presets flat, clear, DX, warm), the
     compressor (up to 20 dB; the gain falls back between the words), VOX with anti-VOX and hang, the monitor of the
     own signal through the tap (the loudspeaker, and the transmit screen's spectrum at 12.5 Hz a pixel), the meters
     (the microphone's level in receive, the compressor's gain in transmit). The simulator got `sim mic`.
   - s. Written 24 December 2026: four voice memories of up to 33 s (`src/app/vmem.c`, `src/dsp/adpcm.c`: 7.8125 kHz
     IMA ADPCM in the flash; record, play on the air with a CQ loop, listen; MIC on the transmit screen). Found on
     the way and fixed: the end of a memory's playing stayed set for the next transmission and faded it out at once
     (it would have hit the board as well).
   - t. Written 24 December 2026: the guided self-test on the radio (`src/gui/scr_test.c`): the touch, then per band
     `iqtap`, `smtap` and `polar` into a dummy load (asked first, with the power) and `freq` once on a
     standard-frequency station from a sheet; a good result is saved at once, each step shows the four bands. With
     it the board build ran out of RAM (the link failed by 1.3 kB): the screens now share one memory for their state
     as for their pixels (`gk_state`, 11 kB instead of 29 kB; `GK_STATE` checks the size when compiling), 507,652
     bytes after it.
   - u. Written 24 December 2026: sixteen memory channels and the scan (`src/app/mem.c`, `mem` group, MEMORY and SCAN
     on the band screen; the channels' scan and the band's in steps of the mode, stopping above the squelch or S5,
     going on 3 s after the signal), and the settings screen (`src/gui/scr_set.c`, MENU: Settings: the console's
     settings with their help, − and +, SAVE). RAM 508,304 of 524,288 bytes (97 %).
   - v. Written 24 December 2026, **milestone M4 without new libraries**: the CW decoder (`src/dsp/cwdec.c`: a
     Goertzel filter at the pitch, a threshold between a peak follower and the noise in the spaces with a gate of
     10 dB, the dit from a mark and its space, each character split at its largest step; first tried on a Python
     copy: 2 % of the characters wrong at 12 dB SNR in 160 Hz, 6 % at 10 dB, 8 to 40 WPM, `rx cw`, the CW screen),
     and SAM (`rx sam`: a PLL on the AM carrier, 30 Hz, up to 300 Hz off; the second harmonic under −40 dBc with the
     carrier faded 12 dB under its sidebands, where the envelope gives −7 dBc). Found on the simulated band: the
     decoder took the receiver's first silence for the noise and stuck with the key down; fixed (silence left out, a
     mark over 1.2 s is none). FT8 reception followed (item z3), then transmitting FT8 (item z4) and FT4 (item z5):
     M4 is written.
   - w. Written 24 December 2026, the owner's decision (1) of item j and the workshop of the plan: **the front panel
     and the workshop in the browser** (firmware README, In the browser), both on `web/lib/osw.js` (Web Serial, the
     console told from CAT by its answer to `json on`; or the firmware of `web/sim` in the page). `web/panel`: tuning
     (the wheel, a digit as the step, typed), band, mode, filter, the receiver's DSP, VFOs, split, RIT, the band's
     power limit, the meters, the protection's verdict, a console; PTT by the space bar through CAT (`cat send TX;`),
     so the PTT watchdog ends it when the page goes quiet, and the page ends it when it loses the focus; the USB
     sound card to a headset and its microphone back while PTT is held. `web/workshop`: the checks of `tools/osw.py
     check` with the same report, and the calibrations of `cal` step by step (the transmitting ones behind the box
     "dummy load", armed around the routine), with a report of the session. Tried in Chrome on the simulator: every
     step of both pages. Found on the way and fixed: the browser simulator took console lines past the hook that
     counts them as the computer's word, so the PTT watchdog ended a CAT transmission at once and a new frequency
     came into effect only at the next poll (`web_main.c`; the radio's USB console was right). To do with the radio:
     Web Serial on Windows and Linux (which port the browser offers first), the sound card's names in Chrome, the
     delay of the headset's audio.
   - x. Written 24 December 2026, asked by the owner: **the third-party notices** (`THIRD_PARTY_NOTICES.txt` at the
     top): the licences of the Pico SDK (BSD-3-Clause), TinyUSB, LVGL with TLSF and printf, the fonts (Montserrat and
     Font Awesome in LVGL's, OFL-1.1; DejaVu in our own), newlib, Emscripten with musl and three.js, in full.
     `CMakeLists.txt` builds the file into the firmware (`osw_notices`), the console command `licences` prints it, the
     release of the quick test attaches it, the web pages link it (the workflow copies it to the site). The BSD
     licence of the Pico SDK, TLSF's and the fonts' ask a binary to carry their notices; the web flasher and the
     simulator are such binaries. A new library (ft8_lib with KISS FFT) adds its notice there, and a
     release of the radio's firmware attaches the file as the quick test's does.
   - y. **Found, fixed and tried 24 December 2026:** the bench build of commit 37b7538
     restarted every one or two seconds (the owner heard Windows' sound for a new USB device every 1 to 3 s); the
     firmware of ab6367b, before the sound card, ran four hours. Marks of each core's step in the watchdog's scratch
     registers (7f6fd16) put core 0 in `tud_task` 1.13 s after the start; notes of what stopped a core, in RAM a
     reset leaves alone (7ce9e33: a panic or a fault with its address, a hang sampled through core 0's NMI; `info`
     shows them under `before_reset`, the CI's log lists the symbols), named it with the bench build of a442b08:
     TinyUSB's panic "ep %02X was already available" for 0x85, the microphone's isochronous endpoint, at
     `_hw_endpoint_buffer_control_update32`. TinyUSB 0.18.0 (pico-sdk 2.3.1) leaves an iso endpoint's buffer control
     as it was when the PC selects alternate 0; when the PC selects alternate 1 again (Windows does 1, 0, 1 while it
     starts the sound card), `dcd_edpt_iso_activate` does not clear it and the first transfer panics. Commit 39c773e
     clears both endpoints' buffer control in `tud_audio_set_itf_close_EP_cb`, which TinyUSB calls before it arms
     them again. Tried on the bench Pico (the owner's yes) with the bench build of 0101ef6: ten minutes without a
     restart, Windows lists the sound card's microphone and speaker, five recordings from its microphone (each
     starts and stops the stream, as Windows did when it panicked) passed without one, no skips, nothing under
     `before_reset`; `tools/osw.py check` 27 of 27 (`measurements/osw-check-20261224-2316`). The fault is known:
     pico-sdk issue 2236 (open since SDK 2.1.0); TinyUSB fixed it in March 2025 (pull request 2937, in 0.19.0 and
     later: `dcd_edpt_iso_activate` aborts the endpoint). Every SDK release so far, 2.3.1 too (4 September 2026),
     ships TinyUSB 0.18.0 (25 December 2024); Raspberry Pi plans the update for SDK 2.3.2 (issue 2756; in June 2026
     TinyUSB's tip did not build with the SDK, 2.3.1 has fixes for it). On that update: the fix can go, and
     0.21.0 calls `tud_audio_rx_done_isr` instead of `tud_audio_rx_done_pre_read_cb` (the PC's audio to the
     radio; the RP2350 build would not notice, it would just stay silent), while `tud_audio_set_itf_close_EP_cb`
     keeps an alias. 0.21.0 also fixes a hard fault of the RP2350 on unaligned copies to the USB RAM (pull request
     3585); it cannot hit 0.18.0 here, since TinyUSB copies the audio through its own aligned buffers (RP2040
     ports use linear buffers) and CDC and control transfers through aligned buffers as well. **Decided 25 December
     2026, the owner:** we stay with the SDK's TinyUSB and this fix until the SDK brings a later one; `usb_audio.c`
     stops the build on any other TinyUSB version and says what to look at (no flash, no RAM). The bench Pico ran
     on: 9.4 hours without a restart the next morning.
   - y2. Done 24 December 2026, the owner's yes: the DMA rings at the start of RAM (commit e57a9c7). They are aligned
     to their size (the codec's two of 8 kB, the envelope's PWM 4 kB, the PIO's 1 kB, the ADC's 512 bytes); at the
     start of `.bss` the end of `.data` decided the gap before them, up to 8 kB (the stop notes' 248 bytes of RAM code
     once took 7.9 kB, 860a7f9 got them back). `pico_add_linker_script_override_path` gives the link
     `platform/rp2350/ld/sections_default_data.incl`, the SDK's list with the rings first; CMake stops if the SDK's
     list changes, and the CI checks that the rings start RAM. RAM 510,272 bytes (97.33 %, before 97.89 %), the bench
     454,512. The start-up code clears only `.bss`: codec.c and txhw.c clear their rings.
   - z. Written 24 December 2026, **M5: the WSPR beacon** (firmware README, The WSPR beacon): the encoder
     (`src/core/wspr.c`, checked against wsprcode's symbols of K1ABC FN42 37), the beacon (`src/app/beacon.c`,
     console group `wspr`, settings wspr_dbm and wspr_pct, the WSPR dials in the band table) and its source in the
     transmit chain (4-FSK with a continuous phase, the PEP set so that the tone has the power it reports, the end
     after 162 symbols, the operator's PTT takes over). The PC tests run a whole transmission on the simulated board
     and measure the tones at the RF. The front panel and the workshop now set the radio's clock when they connect
     (the radio keeps no time while it is off). To do: a first beacon on the air once the board transmits (the
     display's sheet is in z2).
   - z2. Written 24 December 2026, **M5: the antenna analyser** (firmware README, The antenna analyser;
     `src/app/ana.c`, console group `ana`): the SWR over a band, point by point with a 1 W carrier of the tuning
     source (no trip on REF at 1.2 W or less, so it runs into any antenna), about 50 ms a point; the lowest point,
     the window of SWR 2 and its middle; the radio as before afterwards; the operator's PTT, key, TUNE or any
     transmission end it at once. The simulator has a resonant antenna for it (`sim_set_antenna_res`). On the
     display: the screen Analyser (the SWR curve as the points come, the window of SWR 2 and its middle) and the
     sheet WSPR (start, stop, the next slot or the symbol on the air), both from the menu; the front panel in the
     browser draws the curve too. To do: on the board a check of the readings at 1 W against a known load (50 ohm,
     100 ohm for SWR 2) and an antenna analyser of the owner's, if there is one.
   - z3. Written 24 December 2026, **M4: FT8 reception in the radio** (firmware README, FT8 in the radio;
     `src/app/ft8rx.c`, console group `ft8`), with ft8_lib 2.0 (MIT, the download approved by the owner; only
     its folder `ft8`, in `firmware/osw/lib/ft8_lib`, credited in THIRD_PARTY_NOTICES.txt): the receiver's audio at
     6.4 kHz, two time steps a symbol, a waterfall of 200 to 3000 Hz in 4 bits a bin (84 kB; 8 bits would need
     167 kB), ft8_lib's search in 120 steps and its decoding of each candidate, the LDPC decoder's 4.4 kB of messages
     off core 0's stack; 125 kB in all, in the part of `gk_pool` the FT8 screen leaves free. The FT8 screen lists the
     last slot's messages; the simulator's FT8 stations send real messages. In the PC tests, 20 stations a slot: all
     decoded down to −16 dB SNR, 11 of 20 at −19 dB, none at −22 dB; SNR within 1 dB, DT within 0.05 s, the
     frequency within 2 Hz; a +25 dB station beside a −5 dB one. Found in the CI: the first version kept the larger
     of two spectra a symbol to save memory, which mixes in the neighbouring symbol and lost signals of any strength
     (one spectrum a symbol did the same where a signal's symbols fall between the steps, and decoded 15 of 20 at
     −16 dB); hence two steps a symbol, in 4 bits. The 4 bits against 8, measured 24 December 2026 at the owner's
     wish (`osw_tests ft8wf`: the same slots, alike to the sample, with both, 60 stations an SNR): half decoded at
     −18.8 dB against −18.9 dB, about 0.1 dB. To do: transmitting FT8 (done, item z4), FT4 (done, item z5), and on the board the
     decoder's time per slot (the search's 120 steps of some 1.5 ms and the decoding, against the 2.5 s before the
     next slot overwrites what it needs) and a slot of the real band beside WSJT-X.
   - z4. Written 24 December 2026, **M4: transmitting FT8 in the radio** (firmware README, FT8 in the radio,
     Transmitting; `src/app/ft8tx.c`, `src/dsp/gfsk.c`, `src/app/qlog.c`, console groups `ft8` and `qso`, settings
     `ft8_w`, `ft8_hz`, `ft8_auto`): the protocol's standard messages and its QSO sequence (CQ, the call, the reports,
     RR73, 73), automatic with AUTO, by hand with a tap on a message; GFSK with BT 2 at the transmitter's 15.625 kHz
     (the source `digi` of `tx.c`), symbol 0 exactly 0.5 s into the slot, a late answer cut short at its beginning
     (DT stays 0); the decoder skips the radio's own slots. The FT8 screen got its keys CQ, REPLY, AUTO, TX Hz and
     LOG, the QSO line and the own message on top of the list. The QSO log: 1024 QSOs in 32 kB of flash above the
     settings, written in receive, ADIF for a logbook program; each record carries the parity of the log's round, as
     a log whose newest record filled a sector to its end would otherwise lose its place at a restart (found while
     writing the test). The simulator has Q1SIM, a station that answers the radio's FT8 (simband.c). In the PC tests
     (`osw_tests ft8tx`): the GFSK through the decoder, the log through two rounds and restarts, and on the simulated
     board a CQ's timing and tones at the RF and two whole QSOs with Q1SIM into the log. To do: on the board, a QSO
     on the air beside WSJT-X (its DT and frequency as WSJT-X decodes them), and the CPU time of a slot with the
     transmitter running.
   - z5. Written 24 December 2026, **M4: FT4 in the radio** (firmware README, FT8 in the radio, FT4): the decoder
     takes the protocol when it starts (FT4: 10.67 kHz, bins of 10.4 Hz, a waterfall of 208 to 3000 Hz in 42 kB, the
     search 6.58 s into the slot of 7.5 s with ft8_lib's FT4 sync score, DT −0.6 to +1.0 s); the transmitter sends
     GFSK with BT 1, the first symbol 0.452 s into the slot (the first Costas array at 0.5 s), the amplitude over the
     ramp symbols, late answers up to 1 s into the slot; the QSO and the log as for FT8 (ADIF: MFSK, FT4). The menu's
     FT4 shows the FT8 screen in FT4 on the band's FT4 frequency (none on 60 m; on 11 m FT8 27.265 and FT4 27.045 MHz,
     USB, the owner's frequencies of 24 December 2026; JS8Call on 27.245 MHz is another mode). The simulator has FT4
     stations on 40 and 20 m, and Q1SIM answers FT4 on the FT4 dial. In the PC tests: FT4 through the decoder (on
     time, begun 1 s into the slot; all decoded at −14 dB, half at −15 dB, where WSJT-X is said to reach −17.5 dB),
     on the simulated board a CQ's timing and tones at the RF (within 0.05 Hz) and two QSOs with Q1SIM into the log. To do: on the board, beside WSJT-X on the air, the timing of the first
     symbol (taken from a reimplementation that cites WSJT-X: WSJT-X's guide could not be read) and the DT that
     WSJT-X reads for our FT4.
   - z6. Done 24 December 2026, the owner's yes: the coupler's FWD at 0.1, 0.25 and 0.5 W (`coupler25.py`, then
     `limits25.py --summary` and `gen_limits.py`; sim/pa/README.md, Coupler at 25 W). Below 1 W the diodes' knee
     takes most of the voltage (0.25 W gives 0.07 V, not 0.13 V), so the analyser and FT8 at low power read their
     power too low before; the firmware's table has 11 points now. It moved the simulated two-tone's distortion by
     less than 0.1 dB, and `cal polar` found the latency 364 instead of 392 (397 true): its fit used only the flat
     bottom of the distortion. Commit a442b08 sweeps on until the distortion has risen 6 dB on both sides and fits
     the parabola through the walls: 387, IMD3 after the calibration −43.3 dBc (before −38.8).
   - z7. **Decided 24 December 2026, the owner:** no FreeRTOS. Core 0 stays in short cooperative steps (the FT8 and
     FT4 decoder too), core 1 the tick and the DSP. FreeRTOS would bring preemption and priorities, but each task a
     stack for its worst case (8 to 12 kB more RAM, with about 14 kB free), races the cooperative design rules out,
     and a port for the PC tests and the browser's simulator; nothing the firmware does needs it. To look at again if
     something stutters (the display while FT8 decodes, say).
   - z8. **Found 24 December 2026 on the bench Pico, decided and done 25 December 2026:** Windows 11 hangs its voice processing
     on the sound card's microphone: the endpoint "Mikrofon (OSW audio)" has the effect pack "VocaEffectPack"
     (Windows' Voice Clarity, with noise suppression) as stream and mode effect. With `usb tone 1000` (-12 dBFS,
     the Pico's peak 0.2499, 48 000 samples a second, no skips) every recording through DirectShow starts with the
     tone at about -20 dBFS and loses it within half a second, down to -94 dBFS: a noise suppressor takes a steady
     tone for noise. FT8 and FT4 are steady tones, so WSJT-X would decode little unless the user switches the
     effect off for that device (Settings, System, Sound, the device, Audio enhancements: Off; hams report the same
     with other USB sound cards). The descriptor presents the sound card as a headset (`AUDIO_FUNC_HEADSET`) with a
     microphone (`AUDIO_TERM_TYPE_IN_GENERIC_MIC`) and a speaker; a line input (or USB audio's terminal types for a
     radio receiver and transmitter) might keep Windows from adding voice processing; unknown, to be tried on the
     bench. Confirmed 25 December 2026: with the effect off (the owner, in Windows' settings) the tone stays at
     -12.04 dBFS and 1000.0 Hz through 30 s and twice 5 s. In the 30 s one sample came twice (the PC's rate
     matching: the Pico's converter runs at exactly 384/125, and no skips). **The owner's decision:** try other
     terminal types, and offer more than one if it helps, the better one the default. `usb card
     headset|line|radio` (uac.c, usb_descriptors.c) switches between a headset (the old descriptors), line in and
     out (line connector, function I/O box) and USB audio's radio receiver and transmitter (I/O box too); the
     serial number ends in -L or -R for the last two, so that Windows sees each as a new device and decides its
     processing afresh. Compared on the bench Pico the same day (the bench build of c0e2371): as line (serial
     ...-L) Windows names both endpoints "Line (OSW audio)" (form factor line level), hangs no Voice Clarity on
     them, and the tone arrives at -12 dBFS without any setting; from the PC, a 1 kHz tone at -12 dBFS played with
     winmm straight to "Line (OSW audio)" arrived at the Pico at 1000 Hz and -13.3 dBFS (the meter's error: -12.0
     dBFS, item z10), nothing dropped or
     missing, the stream started and stopped twice. As radio Windows names them "Radioempfänger" and "Radiosender
     (OSW audio)" and hides them (endpoint state 0x10000001: no audio device, nothing in DirectShow): no use, taken
     out (commit after c0e2371). **Line is the default** (`UAC_CARD_FIRMWARE`), headset stays a choice (Voice
     Clarity then has to be switched off). On the owner's PC the line card reads "Line (2- OSW audio)", since
     Windows still knows the headset device of the same name, and its serial ports have new numbers.
   - z9. **Found and fixed 25 December 2026:** the console takes at most `CONS_GROUPS_MAX` command groups, and the
     board registers 25 (the built-in one, 19 of the application, then usb, codec, lcd, touch and gui): with 24 the
     last, gui, was dropped without a word, and with it `gui status` and the screenshots on the board (the bench
     and the simulator register fewer). Now 32 (32 bytes of RAM), and `test_app` checks that the simulator's groups
     leave room for the board's five.
   - z10. **Found and fixed 25 December 2026 on the bench Pico, verified on it (the first try failed, below):** the sound card lost packets whenever
     core 0's main loop took longer than a millisecond, since TinyUSB ran once a pass of it. The Pico's test tone at
     1031 Hz (a prime, so that a jump of any number of samples shows) recorded for 46 s: no gap without console
     traffic; with `usb status` every 2 s three gaps, each exactly one packet of silence (49 samples inserted,
     nothing lost: the PC filled the missed packet). From the PC the same costs samples: `usb status` measures the
     PC's audio for about 3 ms (meter.c), and the loop that follows the PC's clock (uac.c) read -850 ppm with it
     every 3.5 s and +26 ppm without, which is about 41 samples a second lost. On the board it would be much worse:
     the FT8 decoder works in steps of 3 ms, and the display draws in bands. Now TinyUSB runs in a user interrupt of
     the lowest priority, which TinyUSB's interrupt sets pending (the pico-sdk's stdio_usb does the same), and the
     receiver's audio goes into TinyUSB's FIFO there; the main loop calls TinyUSB only with that interrupt held off
     (hal_rp2350.c, usb_lock), and so does core 0 holding `hal_lock`, which core 1 may wait for. During app_init
     the waits run TinyUSB as before. The interrupt adds its stack to wherever it stops the main loop: `info` now
     says how much of core 0's 4 kB nothing has reached (`stack_free`). On the bench Pico to check: the gap test
     with `usb status` every 2 s (no gap), the loop near the clocks' difference with it, an hour of both directions
     without a restart, `stack_free`; on the board `stack_free` again, with the display and FT8 running. Found on the way:
     the meter's Hann window read a tone between two bins up to 1.4 dB low (the -13.3 dBFS above was -12.0);
     meter.c now corrects it, and the ratio of the two largest bins gives the frequency exactly (Grandke).
     The first image of it (8673dd5) never got through Windows' enumeration ("Fehler beim Anfordern einer
     Konfigurationsbeschreibung"): the pico-sdk's irq_set_enabled clears the interrupt's pending bit before it
     enables it, so usb_unlock threw away every event that came while the main loop held TinyUSB off, here the
     PC's request for the configuration, and the PC gave up. usb_lock and usb_unlock now write the NVIC's enable
     registers themselves, and the main loop kicks the interrupt after 2 ms without. With it the stack guards
     (`PICO_USE_STACK_GUARDS`, the owner's approval): an overflow faults instead of overwriting the other core's
     stack. **Verified with the image of 8e9ed8d:** it enumerates as the line card; the gap test with `usb status`
     every 2 s found no gap in 46 s (three before); the loop settled at 3.5 ppm with the meter running every 3.5 s
     (-850 before); the meter reads the PC's -12.04 dBFS tone as -12.0 dBFS at 1000.1 Hz; an hour of both
     directions with `usb status` every 10 s and `info` every minute: no gap in 60 recordings of a minute, the
     samples Windows played and the samples the Pico counted kept their difference (+115 samples between the
     means of the first and the last ten readings, within the readings' scatter of +-900; the old firmware lost
     about three packets a poll, which would have been some 50 000 samples here), dropped, missing and skips 0, no restart (uptime 404 to 4003 s), `stack_free` at
     least 2120 of 4096 bytes. `tools/osw.py check` 27 of 27 (measurements/osw-check-20261225-1507), once it waited
     for PLL B, which the faster console now catches relocking after a band change (up to 16 ms). Still to do:
     `stack_free` on the board, with the display and FT8 running.
   - z11. **Found and fixed 25 December 2026:** after a new band the transmitter could start on a PLL B still
     locking. A band's new dividers reset the Si5351's PLLs, and they take milliseconds to lock again: on the bench
     Pico's module `si status` sent together with `freq` to another band found LOL_B in 2 of 10 tries, 20 ms later
     never (the faster console of item z10 let `tools/osw.py check` see it). The protection checks the lock, but
     from the status polled every 100 ms, and app_tx_request retunes right before it asks the protection (a CAT
     packet may set a frequency and key at once): the envelope would have risen about 10 ms after the reset, on a
     "locked" from before it. Now synth.c waits after a PLL reset until the status register shows the lock (at
     least 2 ms, at most 30 ms), and app_tx_request refuses when it did not come. `osw_tests tx`: the simulated
     Si5351 shows LOL for a set time after a reset (`sim_set_si_lock_ms`); 10 m and TX in one CAT packet wait
     2 x 8 ms and then transmit, PLLs that never lock are refused. Core 0 waits those milliseconds at a band change,
     which USB no longer notices (item z10). **Verified on the bench Pico** with the image of 0005b86 (the owner's
     yes): in 48 tunings across the bands, 36 with a PLL reset, `si status` right after `freq` found the status
     0x01 every time; it answered after 9.7 ms in the median, against 4.9 ms without a reset, so the wait costs
     about 5 ms a band change (measurements/osw-check-20261225-1601, 27 of 27).
   - z12. **Estimated 25 December 2026, the owner's yes:** the stacks of both cores before the board exists
     (firmware README, Layout). `tools/stack_usage.py` reads what GCC writes beside each object (`-fstack-usage`,
     `-fcallgraph-info=su`, set for the RP2350 builds) and adds the deepest chain from each core's loop and from
     each interrupt that can stop it, with the frame the core pushes for it; a call through a function pointer
     goes to the functions the sources store in a pointer of that name, if the image holds their address. The CI
     prints it (job transceiver-pico, step summary). Every chain the code allows: core 0 6048 of 4096 bytes. That
     counts what the screens never draw, so a second estimate leaves out shadows, layers, arcs, lines, rotated
     images and letters, blending into ARGB8888, and the callbacks of LVGL's classes the code never makes (the
     default theme names lv_chart_class, which brings the chart's file into the image; the screens make lv_obj,
     lv_label and lv_canvas): **core 0 4512 of 4096 bytes**, the main loop 3664 (a screenshot through the
     console's `keys`: the console's frames, then the whole redraw, a label with a missing glyph's placeholder),
     the USB worker 452 and USBCTRL 396 with their exception frames. The display's ordinary redraw leaves 116
     bytes, a screenshot by a control is 12 bytes over. Core 1: 2064 of 4096 (the transmit filter's design, 1.35
     kB of locals). The bench build, which never draws (estimated without LVGL and the screens): 2668 bytes,
     against the 1976 the bench Pico used at most in its hour of tests (`stack_free` 2120): the estimate lies
     above, as it should, since the deepest chains rarely meet both interrupts. Found on the way and fixed:
     draw_spectrum (wfall.c) kept 480 floats on the stack, 1.9 kB of a frame of 1992 bytes (commit dea47e7).
     **Decided 25 December 2026, the owner:** core 0 gets both scratch banks, core 1's stack moves to main RAM
     (item z14).
   - z13. **Written 25 December 2026, the owner's yes:** the gap test and the long run of item z10, so far scripts
     of the session, are a command of the test program: `tools/osw.py audio [--minutes N]` (firmware README, Test
     program). Both directions at once, with the console busy (`usb status` every 2 s, `info` every 30 s): the
     recording of the radio's 1031 Hz tone is searched for gaps in pieces of 10 s (a step of the tone's phase gives
     the samples lost or inserted), the PC plays a 1000 Hz tone that the radio's meter reads, and the samples
     played against those received, the radio's buffer and skips, the PC's clock, restarts and `stack_free` give
     twelve checks; report and results in measurements/osw-audio-<date>. Windows records through ffmpeg and plays
     through winmm straight to the device, Linux through arecord and aplay (written, not yet tried). `audio
     --selftest`, which the CI runs: four gaps cut into a made-up recording (48 samples lost, 48 inserted, 768 lost
     at a piece's seam, 3 inserted) are found within 5 ms with their length, a clean tone shows none, and the fit
     tells three packets lost a poll from none. On the bench Pico with the image of 0005b86: 12 of 12 in ten minutes
     (measurements/osw-audio-20261225-1712). Windows reports its playback position in steps of about 10 ms, so the
     played minus received samples scatter by some 600; the check takes the line through all polls and allows ten
     packets or three standard errors.
   - z14. **Written 25 December 2026, the owner's yes to the three proposals after item z12:** (1) core 0's stack is
     both scratch banks, 8 kB (`PICO_STACK_SIZE` 0x2000; CMakeLists.txt moves SCRATCH_Y down over SCRATCH_X with the
     pico-sdk's `pico_set_linker_script_var`, and SCRATCH_X stays empty at its end), and core 1's 4 kB are an array
     in main RAM (`plat_core1_launch`, hal_rp2350.c, paints it and starts core 1 on it): 4 kB more of the RAM.
     The CI's image of commit 8743eeb: `__StackBottom` 0x20080000, `__StackTop` 0x20082000, `g_core1_stack` 4096
     bytes at 0x2000aa80; RAM 514452 of 524288 bytes (98.1 %, 9.6 kB free; the bench build 497236). The estimate
     now leaves core 0 3680 of its 8192 bytes (4512 at worst), every chain the code allows 2144 (6048), core 1 2032.
     (2) `info` gives `core1_stack_free` beside `stack_free`, and `tools/osw.py audio` checks both. (3) The bench
     build runs the display's software too, without a display: SPI0 and its DMA send every band to no pin (GP2 and
     GP3 carry the bench's Si5351), the backlight's PWM reaches no pin either, and the touch is off (`gui tap` works).
     So `tools/osw.py shot` shows the screens as the RP2350 draws them, and the bench's `stack_free` measures the
     redraw. The stack tool reads both stacks from the image, and the CI estimates the bench with the screens.
     **Measured 25 December 2026 on the bench Pico** (the owner's yes to flash the image of 483cbfc): every screen
     drawn as on the board (measurements/osw-screens-20261225-1806, the screenshots beside the report). Core 0 used
     3932 bytes within 4 s of its start and no more on any screen, 4516 after a band change (on the console or
     through CAT, as WSJT-X makes it: so with 4 kB a band change from the PC would have restarted the radio), 4744
     with a screenshot of the transmit screen; with 8 kB 3448 stayed free. Core 1 used 200 of its 4096 (nothing
     transmitted: the estimate's 2064 come from the transmit filter's design). `tools/osw.py check` 27 of 27
     (measurements/osw-check-20261225-1808); the audio test with the screens running, ten minutes, 13 of 13
     (measurements/osw-audio-20261225-1808).
     The second estimate (4512) lies below the measurement: LVGL draws an object's children by calling itself
     (lv_obj_redraw, lv_obj_refr), about 600 bytes a level of nesting, and the estimate followed such a call once.
     Since 27 December 2026 it counts the screens' nesting (item z17).
   - z15. **The owner's wish of 25 December 2026, not started:** SSTV in the radio, both ways: sending pictures
     painted on the touch screen, and receiving them (decoding). Notes for the plan: SSTV is FM, a constant
     envelope, which suits the polar transmitter; a picture takes 36 s (Robot 36) to 114 s (Martin 1) of carrier,
     which v0.3's heat path takes (sim/pa: a long carrier keeps 23.3 to 25 W with the room at 40 °C, and the
     firmware's limits lower it themselves). Modes to begin with: Martin 1, Scottie 1 and Robot 36, each picture
     named by its VIS code at the start. Receiving: the receiver's audio (USB or LSB) through a frequency
     demodulator, the sync pulses for the lines and the slant (the sender's clock against ours), each line drawn
     as it comes. The RAM: 320 × 256 pixels in RGB565 are 160 kB, far more than is free, but they fit into the memory
     that the screens share. Keeping pictures needs the flash (a write there stops core 1, so not while receiving).
     The resistive panel suits a stylus. Until then SSTV works through the USB sound card with a program on the PC
     (MMSSTV, QSSTV). **The plan: item z19.**
   - z16. **Open at the end of 25 December 2026** (the session ended there; the bench Pico runs the bench build of
     483cbfc, with the screens). The owner asked why the stack mattered, whether freezing the display in remote
     operation ("Remote-Betrieb") would do, and whether FreeRTOS would help. Answered in the chat: the measurement
     shows that with 4 kB a band change from the PC (WSJT-X through CAT) would have restarted the radio; a frozen
     display would help only partly (the start alone takes 3932 bytes, and the USB interrupts come on top whenever a
     PC is connected) and would hide power and SWR during PC operation, so it is not needed with 8 kB; FreeRTOS
     gives each task a stack of its own sized for its deepest moment, so more RAM, not less (item z7 stands).
     **Questions to the owner** ((1) and (2) answered on 27 December 2026, both yes: items z17 and z18; (3) is open):
     (1) Optional: teach `tools/stack_usage.py` the screens' deepest nesting (the PC tests can walk every screen's
     objects and write it), so that the estimate lies above the radio again and warns when a new screen nests
     deeper. Today the second estimate (4512) lies below the measured 4744.
     (2) The direction for SSTV (z15), FreeDV and other large modes: one firmware, in which modes that never run at
     once share one work memory at run time, each while it is active ("apps", the owner's idea after F4HWN, whose
     editions were for the UV-K5's small flash and are one firmware again, "Fusion", on the newer UV-K5 V3); build
     options only as plan B, for what still does not fit. RAM is the limit, not flash: 98.1 % of the RAM in use
     (9.6 kB free), 24 % of the 4 MB flash; FT8's waterfall alone holds 84 kB that lie idle outside FT8. The linker
     already stops a build whose RAM overflows; a table of each mode's share would be easy. To be written down
     here once the owner agrees, and built when SSTV or FreeDV comes.
     (3) FreeDV (codec2) is LGPL 2.1, not MIT: in the normal firmware, or a build variant of its own so that the
     normal firmware stays MIT? FreeDV 1600 and 700D run on an STM32F4 at 168 MHz with 128 kB RAM (the SM1000), so
     the RP2350 should manage them; RADE, the newest mode, needs a PC or a Raspberry Pi 4 and runs on no
     microcontroller (freedv.org). Recommended on 27 December 2026: a build variant, once FreeDV comes, since the
     approved plan allows only permissive libraries in the firmware.
     **Still to test:** `tools/osw.py audio` on Linux (arecord and aplay, written, never run); WSJT-X itself through
     the sound card and CAT; core 1's stack while transmitting (estimated 2064 of 4096, the transmit filter's
     design; on the bench only 200 measured, nothing transmitted): on the board, or a bench transmission if the owner
     wants one. On the board: core 0's stack again with the touch and the board's devices (`info`).
   - z17. **Written 27 December 2026, the owner's yes (question 1 of z16):** the stack estimate counts the nesting of
     the screens. `GUI_NEST` in `src/gui/gui.h` is the deepest nesting of LVGL's objects, 5 with the screen counted;
     `osw_tests gui` opens every screen and every sheet and fails if the number is wrong, and `tools/stack_usage.py`
     counts LVGL's walks through the objects (ten functions that call themselves) as often as that. The CI warns once
     the second estimate exceeds a stack. It also follows LVGL's events one by one (`SEND` in the tool): before,
     a redraw could "press" a soft key, and the result depended on the order of the search. Core 0: 7112 of its 8192
     bytes (measured on the bench: 4744), core 1 unchanged at 2064 of 4096. LVGL, ft8_lib and the screens are now
     compiled with a section for each function, as the pico-sdk does it for the rest: the linker leaves out what
     nothing refers to, 874 kB of flash instead of 998 kB (21 %), the RAM unchanged.
   - z18. **Decided 27 December 2026 by the owner (question 2 of z16): one firmware.** Modes that never run at once
     share one work memory, each while it is active; build options stay plan B, for what does not fit. Most of it
     exists: `gk_pool` (`src/gui/gui_kit.h`, 181,440 bytes) belongs to the screen that is shown. The receive screen
     keeps its waterfall there, the CW screen its FFT, the analyser its plot, FT8 its waterfall and its decoder. A
     new large mode follows the same rules: it works in `gk_pool`, and a `_Static_assert` checks that it fits; it
     runs only while its screen is shown; outside the pool it takes at most about 1 kB of RAM (9.6 kB are free).
   - z19. **SSTV:** the plan of 27 December 2026, approved by the owner that day; what came of it is z28.
   - z20. **The three GitHub issues and the receiver's noise, 27 December 2026.** Written on 9 and 11 December about
     v0.2 (5 W), which `main` showed then. The receiver, the synthesizer and the band-pass are the same on v0.3, so
     issue 2 (the unequal load of the detector, lower resistors for less noise) and the two parts of issue 3 (OPA1612,
     drive of the Si5351) hold for it too; issue 1 (no relays) and the rest of issue 3 (cost, one band first) are
     about the whole radio. The answers are posted since 27 December 2026; all three stay open.
     - **Found on the way** ([sim/qsd](sim/qsd/README.md)): with the 4.7 kΩ of the board the noise figure at the
       antenna is 24–27 dB, not the ≈ 20 dB assumed since 6 December. Behind the band-pass a sampling capacitor gets
       0.41 of the source's open-circuit voltage, not 0.9.
     - **Done on the 25 W board, 27 December 2026,** on the same pads: R403, R404, R407 and R408 470 Ω instead of
       4.7 kΩ; R405, R406, R409 and R410 47 kΩ instead of 470 kΩ; C413 and C414 150 pF C0G instead of 15 pF. The noise
       figure drops by 10 dB to 14–17 dB. The 5 W board gets them with its next revision (z23). On the first board both
       sets are measured, and the image with `rx iqcal` before and after the correction.
     - **Done in the firmware the same day:** the S-meter starts from the full scale of sim/qsd for each band
       (`RX_DBM_FS`: −28.1, −27.7, −26.9 and −25.2 dBm instead of −36 dBm for all of them), the self-calibration from
       its tap levels (`RX_TAP_DB`), and the simulator has the same levels and the new noise figure.
     - **For the first board:** the level of the TCXO at XA of the Si5351 (0.8–1.2 Vpp by the TCXO's data sheet; the
       Si5351 allows 1.3 V at most, and its data sheet shows 1 Vpp; R307 has room for a series resistor); an OPA1612
       in place of the LT6231 (same pinout).
   - z21. **One repository for all versions: decided by the owner on 27 December 2026, both boards always kept up**
     (the owner's idea: the 5 W version, the 25 W version and perhaps later a classic linear one side by side).
     - M1. **One branch `main` for all versions**, no branch per version: a shared change would have to be made twice
       there. The tag and the release `osw-v0.2` stay as they are; the branch `osw-5w` can go once its board is in
       `main` (its only commit of its own, 963f597, holds notes).
     - M2. **Folders:** `hardware/osw-5w` (from the tag, not by a merge) and `hardware/osw-25w` (today's
       `hardware/osw`), each with its KiCad project, README, LAYOUT, BUILD-OPTIONS, PROCUREMENT and images; `lib`,
       `datasheets` and `tools` shared; `hardware/README.md` compares the boards.
     - M3. **Shared circuits once:** a common part of `design.py` for the receiver, the synthesizer and the band-pass
       (the same on both boards today), the codec, the MCU and the front, and one file per board for the rest. A
       change of a shared sheet goes into a board with its next revision; a report lists what a board still lacks.
     - M4. **One firmware for both boards** (item z18). Pins, port expander, ADC, Si5351 and codec are wired alike. All
       that differs goes into one table per board: the scales of current, power and tap, the limits, the heat model
       and the power steps. The tests and the simulator run for both. **Done 27 December 2026** (z25).
     - M5. **Board ID, on the 25 W board since 27 December 2026:** P00 of U203 (pin 4, pull-up inside) lies on GND at
       pin 3 beside it, 0.65 mm of track. ID low: 25 W; open, as on v0.2: 5 W. The firmware transmits only if the ID
       agrees with the board chosen when setting up. Without it the wrong table is dangerous: both boards reach full
       power at about 11 V of V_ENV, so the table for 5 W would drive the 25 W board to 25 W and read a fifth of its
       current; the table for 25 W would allow the BS170 (60 V) mismatches they do not survive.
       For three versions the free inputs P00, P01 and P15 give eight codes: all open 5 W, P00 low 25 W, P01 low the
       classic one, the rest free.
     - M6. **The transmit path is the seam:** everything up to the finished speech or tone signal is common; the polar
       conversion, the envelope and the phase of the Si5351 follow behind it. A linear board would get another end
       there. Nothing is built for it now.
     - M7. **The classic version not with the MRF101AN:** NXP has discontinued it (notice 202603037DN of 31 March 2026:
       last orders by 30 September 2026, last deliveries by 30 September 2027, no replacement named), and it is
       characterized for 30 to 50 V, so it would need a boost converter. If GaN fails: the linear stage of docs/01
       §5.1 (class AB, IRF530N or IRF510 at 13.8 V, by the estimate of 15 December 20–25 W of loss at 25 W against
       about 8 W in polar). Until then one line in the README, no folder. Rather four IRF510 than two IRF530N: the
       gate has 180 pF instead of 650–900 pF, which decides on 10 m. The kit of
       [QRP Labs](https://qrp-labs.com/linear) makes 20 W at 13.8 V with two of them, 3–30 MHz. DigiKey lists both as
       active (27 December 2026).
     - M8. **Versions and releases per board:** tags `osw-5w-vX.Y` and `osw-25w-vX.Y`; `hardware.yml` and `release.yml`
       run for each board. The firmware has its own version.
     - M9. **Documents:** a table of the versions and their state at the top of the README; docs/01 for what is common;
       NEXT.md only for what is open, its history in a HISTORY.md; issue forms that ask for the board, and labels.
     - M10. **Order:** first what the 25 W board needs before ordering (M5, z20); then, with the owner's KiCad edits
       committed and KiCad closed, the folders in one commit without other changes; the 5 W board from the tag; the
       table per board in the firmware; the shared part of `design.py` (proof: both schematics come out unchanged);
       the documents. Links from outside into `hardware/osw` break with the move, those of the blog post too.
     - M11. **For the move, from comparing the tag with `main`, 27 December 2026.** From the tag come back: the
       footprints `L_Toroid_T37_Vertical` and `L_Toroid_T50_Vertical`, eleven models of `osw.3dshapes` (T37, T50,
       T68-6 with 14 and 22 turns, FT50-61, Fuse_1812) and four KiCad models (C_2220, L_Bourns_SRR1260, SOIC-20W,
       TO-92_Inline). `L_Toroid_T68_Vertical` differs only in the line of its model; every symbol of the tag is in
       `osw.kicad_sym` of `main`. In `design.py` the synthesizer, the band-pass (`_bpf`, `BPF`), `band_relay`,
       `jk_divider` and `opamp` are the same word for word, the receiver but for the values of z20; the codec, the
       low-pass and the MCU differ in a few lines, power and front in more; envelope, PA, networks and RF output are
       different circuits. The path of the KiCad project stands in 27 files outside `hardware/osw` (`git grep -l
       'hardware/osw\|osw\.kicad_'`), above all `HW / "osw"` in nine scripts of `schgen`, hardware/LAYOUT.md and the
       workflows hardware.yml, release.yml and flasher.yml. There are no issue forms yet.
   - z22. **The start with USB alone: found and done on 27 December 2026** (z25). The rule under Next (item 8) says that
     the clock of the front buck, the display's SPI and the backlight wait for the 13.8 V. The firmware started them at
     once: with only the USB cable plugged in, as at the first flashing, SCK, MOSI and D/C fed the unpowered display
     module through 33 Ω each (R209–R211). And the Si5351 and the codec were set up only once, at the start of the
     Pico: when the 13.8 V came after the USB cable, the receiver stayed silent until a reset. Now the firmware waits
     for VIN_SENSE and sets them up each time the supply comes.
   - z23. **What the 5 W board needs to reach the state of v0.3:** compared part by part on 27 December 2026 at the
     owner's request; the list, and what came of it, stands in z27.
   - z24. **Mounting of the 25 W board, 27 December 2026** (the owner asked for the hole under the heat sink). The front
     right corner has none on purpose: MP804 and MP805 hold the board there, through the heat sink's base. H3, H5 and
     H7 carry the display above and a column below. **The weak spot is the rear edge:** 267 mm from H1 to H2 without a
     column, the antenna jack in the middle. By the plate of sim/mech 20 N on the jack bend the board there by
     2.9–4.5 mm (screws tight to loose). **Done 27 December 2026,** three more holes, from the rear left corner: H9
     (178, 4) mm beside the jack, H10 (119, 4) mm on the rear edge, H11 (216, 52.5) mm between the low-pass bank and
     the PA networks: 0.05–0.16 mm now ([sim/mech](sim/mech/README.md)). The modules of the stack keep these places free
     too.
     - H9 took the place of the text RF OUT: RF OUT stands left of the jack now and 50Ω right of the hole, both 1.2 mm
       high instead of 1.5. To look at again in the fine placement of the texts.
     - **5 W board:** (119, 4) mm is free there too and comes with its next revision (z23). Beside its jack parts are in
       the way; without a hole there 20 N bend it by 1.3–2.3 mm, with one by 0.17–0.40 mm. (These numbers were wrong:
       1.1–2.0 mm without and 0.5–0.9 mm with it. The hole stands beside the jack now, z27.)
   - z25. **Step 4 of the list at the top, done on 27 December 2026:** one firmware for both boards, and the start with
     the 13.8 V ([firmware/osw](firmware/osw/README.md#two-boards), the sections Two boards and Without the 13.8 V).
     - **Limits of the 5 W stage:** `sim/pa/limits5.py` ([sim/pa](sim/pa/README.md#firmware-limits-at-5-w)). Two results
       matter for the board's next revision (z23): if the drive stops at a V_ENV of 11 V, the drain rises to 88–276 V
       even into 50 Ω, and the BS170 stands 60 V, so the delay of the drive is necessary; and into an open line on 11 m
       only 0.8 W are safe, not 1.2 W as on the 25 W board, so each board has its own trip levels.
     - **The board:** `core/boards.c` holds every number that differs, `core/limits_tab.c` the limits of both. The
       table follows the ID at the start; the protection transmits only when the ID, the setting `board` and the table
       agree. A radio with settings from before has to be told once (`set board 25w`, `set save`, or the button on the
       workshop page).
     - **The 13.8 V:** `supply_poll` in `app/app.c` decides, `hal_supply` starts and stops the clocks, the codec and
       the display on the RP2350. The simulator pulls the plug with `sim supply 0`.
     - **Tests:** the protection, the transmitter and the calibration on both boards, the plug in and out, also while
       transmitting; the test program runs against both.
     - **To try on the first board:** USB alone (+3V3F, +3.3VA and +5VF near 0 V, no light), then the 13.8 V (picture,
       receiver), out and in again, with the PC connected all the time.
     - **Found, not changed, for the owner to decide:** (1) VIN_SENSE sits behind the fuse and the reverse-polarity
       part on both boards, but the supply formula in txguard.c subtracts the drop of this input path (`sup_r_input`)
       once more: up to about 0.18 V too careful at full power. (2) If the start of a conversion at the ADS1115 fails on
       the bus (`hk_poll` in hk.c), the next result counts once for the wrong channel. Proposal: take a result only
       after a start that was acknowledged.
   - z26. **Step 5 of the list, done on 27 and 28 December 2026: one repository for both boards** (the decisions: z21).
     - **Folders:** `hardware/osw-25w` (commit c9479e5, only moved) and `hardware/osw-5w` (735d30e), each with its KiCad
       project, documents and images. The 5 W board comes from the tag `osw-v0.2` byte for byte in the schematic; its
       Gerbers, drill files, position file and BOM equal those of the release. The library has the footprints and
       models back that only this board uses (M11 of z21).
     - **One set of scripts** (9cfc6db): each takes its board with `--board 5w` or `--board 25w`. `design.py` and
       `sheets.py` hold the circuits that both boards share, `osw_5w/` and `osw_25w/` what only one has, `boards.py` the
       changes of shared circuits that a board does not have yet. Proof: `redraw.py` writes both schematics exactly as
       they were, the netlists agree (205 and 237 nets), ERC, DRC and the layout check are clean on both boards, and the
       generator of the placement (`osw_25w/placement.py`, before `board.py`) gives the same board as before the split.
       `gen.py`, which made the first draft of 3 December, is gone. `layoutcheck.py` takes 30 s instead of 3.5 minutes
       (1b59801) and checks the heights under the front plate on both boards.
     - **CI and releases:** hardware.yml checks both boards and compares the schematics with the scripts; release.yml
       takes the tags `osw-5w-vX.Y` and `osw-25w-vX.Y` and can still build `osw-v0.2`.
     - **Documents:** [hardware/README.md](hardware/README.md) compares the boards and holds what is common (open it,
       work on it, checks, fabrication files, releases); the scripts, the router and the library have READMEs of their
       own; the table of the versions at the top of the README; docs/01 for both boards; NEXT.md for what is open and
       this file for the rest; issue forms that ask for the board, and the labels `5 W board`, `25 W board`, `firmware`
       and `simulation` on GitHub (the three open issues concern both boards).
     - **Found on the way:** the 25 W board keeps the 0.75 mm between the Si5351 clocks and the RF and analog copper,
       although its rules, unlike those of the 5 W board, do not ask for it (question to the owner in NEXT.md).
   - z27. **Step 6 of the list, done on 28 December 2026: the 5 W board v0.3** brings the board to the state of the 25 W
     board ([what changed](hardware/osw-5w/README.md#what-changed-from-v02),
     [layout](hardware/osw-5w/LAYOUT.md#v03-28-december-2026)). v0.2 was routed on 15 December 2026, never built, and must
     not be ordered. What the comparison of 27 December (z23) asked for:
     - **Delay of the drive** (R805 10 kΩ, C806 47 nF, U804 74LVC1G17 with C807, R806 1 kΩ, test point TP803) between
       PA_EN_N and the enable inputs of the 74ACT244. Necessary: if the drive stops at a V_ENV of 11 V, the drain rises
       to 88–276 V even into 50 Ω, and the BS170 stands 60 V. Its 1 kΩ also cures a second fault: with USB alone the
       Pico drove PA_EN_N high straight into the unpowered 74ACT244
       ([data sheet](https://www.ti.com/lit/ds/symlink/sn74act244.pdf): VCC + 0.5 V, or 20 mA through the clamp).
     - **The half bridge of the 25 W board** in small: the UCC27282 behind R706 (47 Ω) and D702 (SMAJ15A), the bootstrap
       capacitor C711, two IRLML0030 with R707 10 Ω and R708 2.2 Ω at their gates, C713 beside C703. A surge at the
       input, which D102 clamps only at up to 26 V, no longer reaches the driver (the TC4428 was rated 22 V) or the gate
       of Q701 (±20 V). No pads for a snubber: TP701 has room for one.
     - **C906 200 pF** instead of 180 pF: directivity of the coupler 27–53 dB instead of 22–28 dB.
     - **The display with USB alone:** R1031 (1 kΩ) in T_CS; its reset from GPIO1 of U1003 through R1032 (1 kΩ).
     - **The receiver's I/Q amplifiers:** 470 Ω, 47 kΩ and 150 pF: noise figure 14–17 dB instead of 24–27 dB.
     - **The hole at the rear:** the list said (119, 4) mm and 0.17–0.40 mm of bending under 20 N at the jack. Computed
       again for this board, a hole there leaves 0.5–0.9 mm of the 1.1–2.0 mm. So H9 stands at (153, 4) mm, 9.5 mm beside
       the jack, which leaves 0.02–0.09 mm; R907, the bleeder of the antenna line, moved to the other side of the jack
       for it. `sim/mech/plate.py` computes both boards now (`results/25w`, `results/5w`); the numbers of the 25 W board
       come out as before.
     - **The board ID** stays: P00, P01 and P15 of U203 open. The firmware needs no change: the UCC27282 takes the two PWM
       lines with the polarity that the TC4428 and its P-channel transistor took.
     - **The numbers:** 345 parts instead of 332 (340 fitted), 374 footprints, 214 nets; ERC, DRC with parity and
       `layoutcheck.py --strict` clean; ten more ground vias, seven of them beside signal vias of v0.2 that had none near.
       `CHANGES` in `boards.py` is empty and the old variants in `design.py` are gone; the schematic of the 25 W board
       comes out byte for byte as before.
     - **The version** is v0.3 as on the 25 W board; the tags will be `osw-5w-v0.3` and `osw-25w-v0.3`. As "v0.2" and
       "v0.3" no longer name the boards, the documents say 5 W board and 25 W board; older texts in this file keep the
       names of their day.
   - z28. **Step 7 of the list, SSTV in the radio**, written on 28 December 2026 after the plan of 27 December (z19): five
     modes from one table; the picture in the memory that all screens share; receiving on core 0 with every line drawn
     as it comes; sending as a source of its own in the transmit chain; painting with the finger; eight kept pictures in
     the flash; the IARU frequencies; the console and `tools/osw.py`; a station in the simulator; tests in the CI. Left
     out: the PD modes and digital SSTV. Still open, in NEXT.md: the first board, and the sender in an SSTV program on a
     PC. In the order in which it was written:
     - **The table, the sender's tones and the receiver** (`src/dsp/sstv.c`, how it works and the numbers in
       [the firmware README](firmware/osw/README.md#sstv-in-the-radio)): Martin 1 and 2, Scottie 1 and 2, Robot 36. What
       the measurements on the PC changed on the way: the sync pulse is correlated together with the tones beside it
       (alone it came up to 0.3 ms late and shifted the picture by almost a pixel); the header's leader is kept while a
       start bit waits for its code (else a third of the headers was lost); the tuning error is taken from products
       3.8 ms apart, where the noise of the channel has nothing in common; the scan's filter follows the signal over
       noise; the end of a broken-off picture is judged by single pulses, so that no noise stays below it.
     - **Against pySSTV 0.5.10** (downloaded with the owner's yes, MIT, only for the generator of the reference): the times
       of all five modes agree with the table. Where it differs from the Dayton paper: no pulse before Scottie's first
       line, Scottie's pixels 1.1 % shorter, 160 pixels a line in Martin 2, the brightness of Robot 36 from 0 to 255
       instead of 16 to 235. The receiver takes all of it.
     - **The screen that receives** (`src/app/sstvrx.c`, `src/gui/scr_sstv.c`, the console's group `sstv`): the thirteenth
       entry of the menu. The dial can be turned during a picture: what it moves is taken out of the tones at once. The
       band's table has the SSTV frequencies, 15 m too, which the radio only receives. In the simulator Q1TV sends test
       pictures on 80, 40, 20 and 10 m; the voice that stood on 7.165 MHz moved to 7.168 MHz. `osw_tests sstvrx` takes
       pictures from the detector to the display.
     - **The CI runs the groups of `osw_tests` side by side** (`osw_tests --list`), as one after the other they came to
       3.7 of the 5 minutes at which a hang is stopped.
     - **Painting and the kept pictures** (`src/gui/paint.c`, `sstv_paint.c`, `sstv_pics.c`, `src/app/pics.c`): the SSTV
       screen has four views now, receiving, painting, the pictures and one of them. Decided on the way: a ninth place in
       the flash for the painting under way, as receiving and every other screen need its memory (1476 kB instead of the
       1.3 MB of the plan); a broken-off picture is kept too when it has half of its lines; a painting is the list of its
       strokes, so UNDO goes back to its beginning and the eraser brings back what lies under it; nothing painted goes
       without a question. A screen can now ask for time before the next one is built (`ready` in `gui_kit.h`): the
       painting goes into the flash first. What the tests found: a picture written over the newest one got its number
       again, so the views and the painter did not notice the change; now no number comes twice. `tools/osw.py sstv`
       carries pictures to the PC and back.
     - **Sending** (`src/app/sstvtx.c`, `src/gui/sstv_send.c`, the source `sstv` in `tx.c`). Decided on the way: what is
       sent is always what a painting is, the picture in memory with the operator's callsign stamped anew, so a kept or
       a received picture becomes a painting without strokes first; SEND shows the picture, a second press sends it, but
       not within 0.6 s of the first; after a whole picture the radio receives again by itself, for the answer, and a
       painting that is in no place goes into the ninth one before that; after STOP or a trip the view stays and says
       why. Leaving the screen ends the transmission first, as the picture lies in the memory that the next one takes.
       What the measurements found: without a tail the fade took the last 10 to 20 pixels of Martin and Scottie, so 30 ms
       of black follow the last line. The transmitter adds little to the error of the colours (Martin 1: 0.9 instead of
       0.8 of 255), and a whole Martin 1 stays below the limit of the heat on every band of both boards, into SWR 2 with
       the sensor at 60 °C as well (117 and 123 °C of 125 °C).
     - **Q1TV hears** the radio in the simulator with a receiver of its own and sends a whole picture back, 4 s later and
       in the same mode: in the browser one paints a picture, sends it and sees it come back. The CI had built the
       browser's simulator but never run it; now `test/web_smoke.mjs` does all that with it, for both boards, before the
       page is published.
   - z29. **The hand-wound toroids computed, and the owner's twelve answers of 28 December 2026.** The winding guide that
     was promised before the first build needed the real inductance of the coils, and that showed a fault of both boards:
     - **The turns were too many.** They came from A_L × turns², which holds for many turns spread evenly over the whole
       core. With 2 to 24 turns on iron powder of a permeability of 4 to 10 much of the flux closes around the single
       turns through the air: the coils come out 5 to 64 % too high even when they are spread as wide as they go, and
       pushing the turns together only raises them. The 25 W board would have given 4–8 W on 40 and 20 m and 2–3 W on
       10 m, the 5 W board 2–4 W on 40, 20 and 10 m.
     - **[sim/toroids](sim/toroids/README.md)** computes the real windings with a field model of its own (boundary
       elements for the core, Biot and Savart along the wire's path). Against published measurements it is within 4 % on
       15 windings on a T37-6 (QRP Labs) and 3 % high on one on a T106-2 (DK3BA). No measurement was found for the mix 17
       of 10 m. The [winding guide](hardware/WINDING.md) takes its turns, the readings to trim to and the wire from it.
     - **The coupling between the coils** was put too low until now: 10⁻⁴ was written, up to 0.0016 between the outer two
       coils of a low-pass and 0.009 with the middle one come out. Together they lift the highest harmonic by 2 dB at
       most (−63.7 dBc on 80 m). On the 25 W board the three coils of a filter stand behind each other on one axis, not
       crosswise, as its layout guide said. And a T106 with two or three turns does not hold its field better than an air
       coil (sim/pa said so); the owner's decision for the T106 of 21 December 2026 does not hang on it.
     - **Data sheets read on the way:** the IPD50P04P4L-11 is as in the model. For the PSMN7R5-30YLD only distributors'
       figures could be read, which agree, but its gate charge of 11.3 nC is the typical value. The Samsung
       CL21B334KBFNNNE exists; two second sources from Murata do not.
     - **The owner's answers, all twelve points approved on 28 December 2026,** with the numbers they had in NEXT.md:
       - 8. **One or two turns fewer** on 16 toroids of each board, four of the class E stages and twelve of the
         low-passes. 25 W board: T106 with 6, 5, 3 and 2 turns, the low-passes 20/21/20, 16/17/16, 11/11/11 and 7/8/7.
         5 W board: T68-6 with 20, 15, 12 and 7 turns, the low-passes 22/23/22, 21/22/21, 14/15/14 and 10/10/10.
         Schematics, 3D models, parts lists and documents of both boards; ERC, DRC with parity, netlist and layout check
         clean. The footprints and the copper stay as they were. `update.py` now also takes over the 3D model of a
         toroid whose turns changed.
       - 9. **T901 in the 3D models** is wound in the sense it needs. Computed from the footprint, the model and the nets
         of both boards: from pad 3 to pad 4 the wire passes the hole as the line does from pad 1 to pad 2, so forward
         is at D902.
       - 10. **Second sources:** KEMET C1206C221J1GACTU and C1206C331J1GACTU (C0G, 100 V, 1206) in place of the two Murata
         parts that do not exist. They stand only on the 5 W board (C1123, C1221, C1224).
       - 5. **The rule of 0.75 mm** between the Si5351 clocks and the RF and analog copper is now in the 25 W board's
         `osw.kicad_dru` too. The copper kept it already; the closest place has 0.79 mm (CLK_TX to I_PA).
       - 11. **The CI** runs `sim/toroids/toroids.py --check`: the model against formulas and measurements, and the turns
         of both schematics against its results.
       - 2. **The supply formula of the protection** takes VIN_SENSE as it is: V_ENV stays below 0.94 × VIN_SENSE −
         I × 49 mΩ (5 W board: 475 mΩ). The drop of the jack, the fuse and the reverse-polarity part no longer comes off
         twice, which gives up to 0.2 V more V_ENV on both boards when the supply is low.
       - 3. **The ADS1115:** a result counts for its channel only when the start of its conversion was acknowledged; a
         start that failed is tried again for the same channel. The test showed a second way to the wrong channel: the
         firmware waited two ticks of the millisecond counter for the conversion, which may be hardly more than one
         millisecond, and the ADS1115 needs up to 1.32 ms. Now it waits 2 ms by the microsecond counter. The simulated
         ADC takes its time for a conversion too, and `osw_tests app` tries both, with a loop of uneven length and a bus
         that loses a start now and then: 160 of 1056 readings went to the wrong channel before, none now.
       - 6. **Both boards in the 3D view** (https://technikweber.github.io/OpenShortWave/3d/): two buttons switch between
         them, and `?board=5w` in the address opens the 5 W board. The check boxes and the chosen screen count for both.
         After a switch one of the three views shows the whole of the other board; a view that the user has turned stays,
         for comparing the two. `export3d.py` writes each board into a folder of its own, flasher.yml exports both. The
         5 W board has no heat sink and no "all bands" there, as it is built with every band; its five fallbacks are an
         object of their own. Tried in Chrome in the size of a desktop and of a phone, in English and German, also with
         switching to and fro while the models load.
       - 1. **The branch `osw-5w`** is deleted. Its last commit, 963f597, is that of the tag `osw-v0.2`, which stays with
         its release.
       - 4. **FreeDV,** if it comes, becomes a build variant of its own, because codec2 is under the LGPL 2.1.
       - 7. **The hole H9 of the 5 W board** stays at (153, 4) mm.
       - 12. **The blog post** gets a paragraph on the turns once the first coil is measured. The owner has no core yet;
         the measuring, in the lab with a calibrated meter, and photographs of the wound cores stand in NEXT.md.
   - z30. **Standard parts first, and both boards ready for assembly at JLCPCB, 28 December 2026.** The owner asked for
     the cost of both parts lists, for standard parts where they make sense, and for files JLCPCB can take as they are;
     the proposal had twelve points, answered one by one the same day. All of them are in both boards:
     - **The sources turned round** (points 1 to 4, 8, 9 and 11). First the standard part: Yageo for the resistors, Yageo,
       Samsung, Murata, TDK and KEMET for the capacitors, Panasonic for the electrolytics, Bourns for L701 and L702 of the
       5 W board. Würth Elektronik stays first for the antenna jack and the DC jack (the owner: they are to be good), the
       terminals, the encoder, the spacers under the heat sink, the film capacitors and the inductors of the envelope
       filter (25 W), of the front buck and of the band-passes. Until then it was "Würth first" (5 December 2026). The
       special ICs are bought as originals from Mouser; whether parts from LCSC do as well can be tried later.
     - **Every resistor and capacitor has a number,** from one table in `design.py` (`RC`); a value without an entry stops
       the script. In the RF path stand Yageo's 1 kV types of C0G in 1206, the same on both boards.
     - **New fields** (point 10), and columns of the BOM: "LCSC Part #", "LCSC MPN" (the part behind the number) and
       "Assembly" (who places the part).
     - **JLCPCB places 210 parts of either board:** the 0805 resistors, the X7R and X5R capacitors, five values of C0G,
       the small diodes and transistors (points 1, 2, 3 and 7) and, on the owner's wish, the band relays (point 6), which
       cost 1.05 $ there instead of 4.67 $ at Mouser. The other C0G capacitors, one or two of a kind, are soldered by hand:
       each type costs 3 $ extra there. `fab.py` writes the parts list and the position file; release.yml attaches them.
       The rotations (SOT-23 180°, relay 270°) follow the tables of three plugins for KiCad and agree with pin 1 of the
       footprints. Checked for both boards: every pad of the 210 parts, computed from the position file, meets its opening
       in the paste layer of the Gerbers.
     - **Found on the way** (point 12): the SRR1260-121M of L701 (5 W) does not exist, the SRR1260-121K does. Of the
       Murata second sources GRM21BR71H104KA01L is discontinued, GRM2165C1H… and GRM32DR71E106KA12L are not for new
       designs. The Vishay CRCW0603 of 2.7 Ω was not to be had anywhere: the gate resistors are ROHM ESR03 now (4.7 Ω
       Vishay). KEMET's 1.2, 1.8 and 2.7 nF of 100 and 200 V are hardly in stock: TDK's 630 V types stand there. D904
       carries the name of its first source as its value, USBLC6-2SC6.
     - **No cheaper jack with the holes of the Würth BNC jack** was found (point 9): Pasternack PE51240 and Fairview
       FMCN44287 have the same pattern in their drawings, with the front 4.45 mm further out. Würth stays for now.
     - **On the boards only fields changed,** of 409 and 345 parts, and the value of D904: no pad, no net, no copper. ERC,
       DRC with parity, netlist and layout check clean on both.
     - **Cost** (estimate): the standard parts save about 63 € on a 25 W board and 71 € on a 5 W board, 37 and 44 € of it
       the relays. The assembly, parts included, comes to about 66 and 64 $ for two boards.
     - **Decided on the way:** no oven and no stencil; the owner has a rework station with hot air, heated from below too,
       a dispenser and an iron for the rest.
     - **The last of the cheap parts,** five more points, answered the same evening:
       - The 21 capacitors of 10 µF in 1206 on each board come from Samsung at JLCPCB (CL31B106KAHNNNE, C14860: 0.16
         instead of 0.24 $, 949,000 instead of 129,000 in stock); Murata stays the first source elsewhere.
       - F101 of the 25 W board is the Littelfuse 2920L500/16MR (C207091: 0.38 instead of 1.95 $, 5,767 instead of 86 in
         stock), with the same values as the Bourns MF-LSMF500/16X-2, now the second source.
       - For whoever builds the boards from LCSC, a number there for the screw terminals (Degson DG350-3.5-02P: pins of
         0.8 mm, 8.5 mm high like the Würth part), the buttons (Alps SKHHAJA010) and F901 (TECHFUSE nSMD010); the first
         two checked against the drawings of their makers. The Bourns number of F901 did not exist without its voltage: it
         is the MF-NSMF010/30X-2.
       - The inductors of the envelope filter stay as they are, on the 25 W board Würth WE-HCI: very good parts, and the
         owner gets samples of them.
       - The owner's question whether the DC jack carries 25 W: yes, Würth rates it 5 A, and a 25 W carrier draws 2.7 A
         from 13.8 V and 3.0 A from 12 V. The weak place is the plug on the cable: a common one is rated 3 A.
     - **The 10 m low-pass with 120, 220, 220 and 120 pF** (point 5, approved by the owner the same evening): C1231–C1234
       had 110 and 200 pF, which hardly anybody sells as C0G for 200 V in 1206. Now Yageo's 1 kV types stand there, with
       the same coils. Computed again for 11 and 10 m, on both boards: the filter ends at 31.5 instead of 33 MHz and keeps
       the harmonics 3.5 dB lower, for 0.05 to 0.15 dB more loss in reception.
       - 25 W board: 28.9 instead of 29.9 W at 28.0 MHz, 23.3 instead of 25.1 W at 29.0 MHz, 18.9 instead of 19.5 W at
         29.7 MHz; 11 m runs a little cooler, 115 instead of 118 °C at the junction with the room at 40 °C.
       - 5 W board: 6.1 W at 28.0 MHz as before, 4.85 instead of 5.36 W at 29.7 MHz.
       - Firmware: the limits of both boards, the loss of the receive filters, the limit between the banks of 20 and 10 m
         (19.803 instead of 19.791 MHz) and the measurement tap on 10 m (1 dB lower). On the 5 W board 5 W on 10 m now
         stand for V_ENV = 11.0 instead of 10.63 V: `limits5.py` stops at 11 V, as `limits25.py` does.
       - On the way: the tables of the 25 W stage in README.md and docs/01 had the stage before it was routed; they have
         it as routed now, as sim/pa has.
     - **The order list of the 25 W board,** in
       [PROCUREMENT.md](hardware/osw-25w/PROCUREMENT.md#the-order-list): what to order now and what with the board, with
       the stock and the prices of the day; the owner got it as a spreadsheet, with files for the BOM tools of the
       distributors. A script compared it with the BOM: the 138 parts that are soldered by hand, 91 numbers, each once.
       - DigiKey had none of seven numbers: LMG1020YFFR, Si5351A-B-GTR, UCC27282DR, SC18IS606PWJ, INA180A1IDBVR,
         TLV9062IDR and 1N5711WS-7-F. They are ordered now, not with the board.
       - The T106-17 of L1131 is sold out or not listed at most dealers; the other cores Reichelt has in stock.
       - Infineon discontinued the number IPD50P04P4L11ATMA1 of Q101 in 2024; the same part is IPD50P04P4L11ATMA2 now. The
         status of 30 other ICs, transistors and connectors was looked up as well: all active.
     - **The order list of the 5 W board** in [its PROCUREMENT.md](hardware/osw-5w/PROCUREMENT.md#the-order-list), with
       two quantities: for this board alone, and on top of two sets of the 25 W list (29 lines, about 95 €). Compared
       with the BOM in the same way: 130 parts by hand, 94 numbers.
       - The stock of every C0G capacitor in 1206 was looked up for both boards. Short: the 3.3 pF (49), the 820 pF
         (201), the 6.8 pF, the 2.7 nF and the 68 nF of the first source; the second sources are there. Not at DigiKey:
         F101 and R703 of the 5 W board, R901 and R902 of the 25 W board (a proposal in NEXT.md).
       - Two pin headers 1 × 20 for the Pico 2 were missing in the list of the 25 W board: it comes without pins.
     - **The print at 1:1 of both boards,** `osw-print-1to1.pdf`, drawn by `print1to1.py` from the board file: pads, holes
       in their finished size, the silkscreen, the outline of the display, the bodies of the parts to check with their
       numbers, a list to tick off and two scales of 100 mm. Laid over KiCad's own export at a scale of 1 it agrees within
       0.05 mm; the outlines measure 275.0 × 150.0 and 225.0 × 120.0 mm.
     - **The papers for the reviews of both boards,** `REVIEW.md`: what the board is, how the signal runs, ten critical
       points with numbers and questions, how to answer; then a walk through the board in KiCad to tick off, for the
       owner. The pictures show the copper from the board file with a colour for each function (`reviewpics.py`). What
       the walk says about nets, widths and vias was compared with the board files by a script.
     - **The way of soldering** for the parts JLCPCB does not place, in the [ordering
       instructions](hardware/README.md#the-parts-soldered-by-hand): the order of work, the GaN transistors after EPC's
       own guide for assembly by hand.
     - Found on the way: the neck of the drain at the four GaN stages gets warm on 80 m (a proposal in NEXT.md), and both
       READMEs still said that C1231–C1234 have no part number.
   - z31. **The last changes before the order, 28 December 2026.** The owner answered the five proposals of NEXT.md (four
     approved, one not) and asked for an alternative to the T106-17, a test of the solder joints of the GaN transistors,
     the accessory port of the 5 W board on the bottom and both boards without the internal microphone at first.
     - **25 W up to 29.7 MHz, by the firmware alone** (proposal 1): on the 25 W board the ceiling of V_ENV rises from
       11 V at 28.33 MHz to 12.6 V at 29.7 MHz, where the stage gave 18.9 W
       ([sim/pa](sim/pa/README.md#the-top-of-10-m)). The table of the firmware has the two numbers for every band
       (`limits25.py`, `gen_limits.py`); guard, heat estimate, power setting, calibration and simulator use them. Full
       power needs 13.7 V at the jack there, less gives what it gave before. The middle coil of the low-pass runs 43
       instead of 36 K above the air there in a long carrier. The 5 W board stays at 11 V: 4.85 W at 29.7 MHz are
       0.13 dB less than 5 W.
     - **Q101 is IPD50P04P4L11ATMA2** in the schematic and the BOM of the 25 W board (proposal 2).
     - **Wider copper at the drain bumps of the four GaN stages** (proposal 3): 0.3 mm only between the bumps, from
       0.15 mm behind the outer one 0.5 mm and more to the left. At the bottom of 80 m the copper up to the first
       capacitor loses 1.1 instead of 1.4 W and gets 40 instead of 60 K warmer than the board, at 7.0 MHz 0.44 instead
       of 0.55 W and 16 instead of 24 K. The proposal had promised 27 K with copper closer to the gate capacitors than
       the 0.6 mm of the net class; the first shape broke them in seven places, the DRC found it. 0.03 pF more at the
       drain.
     - **The transistors and drivers of 80 and 40 m stay unfitted** in the first build (proposal 4, not approved): should
       the board have a fault of its own, they would be lost with it.
     - **Second sources** in the parts lists (proposal 5): F101 and R703 of the 5 W board, R901 and R902 of the 25 W
       board.
     - **`cal stage`, the first power on a PA stage before its heat sink goes on:** the current at rest, at 0.3 V and at
       1.9 V and the forward power tell a good stage from a short, from an open joint of the transistor or its driver and
       from a fault behind it. A single poor bump among several it cannot see. In the simulator `sim stage` makes the
       faults, the tests and the workshop page have the step ([firmware](firmware/osw/README.md#calibration)).
     - **An air coil in place of the T106-17** (L1131 of the 25 W board): three turns of 1.0 mm wire wound on an 11 mm
       drill stand in the two holes of the core and lose as little, 0.66 W ([winding
       guide](hardware/WINDING.md#l1131-without-the-t106-17),
       [sim/pa](sim/pa/README.md#air-core-series-inductors-at-25-w)). So the first coil to be measured is L1121 on a
       T106-6, which the board needs anyway.
     - **J903 of the 5 W board on the bottom,** at its old place, as on the 25 W board since 22 December, so that a
       tuner or a PA can go under the radio.
     - **The internal microphone MK1001 with C1016 is not fitted** on both boards. So JLCPCB places 209 parts instead of
       210: C1016 was one of them.
   - z32. **Plain mounting holes, and no loudspeaker at first, 28 December 2026.** The owner did not want hex standoffs
     from below: the board has to lie flat in a case and be screwed down like any other, without more parts.
     - **25 W board: three more holes.** H12 at (51, 146) between the microphone and the phones jack, H13 at (171.6,
       146.6) between SW1003 and the heat sink, with the 5.5 mm ring of KiCad's ISO 14580 hole, as the usual 6.4 mm do
       not fit there, and H14 at (276, 146) in the front right corner. For H14 there was no place: the heat sink ends
       3 mm from the right edge, and the relays behind it leave no room to move it back. So the board grew by 5 mm at
       the right edge, to 280 × 150 mm; H2 and H4 moved along with the edge, thirteen ground vias stand along it, one in
       the place of H14 is gone. No track moved. The GitHub line at the front edge got smaller and moved right.
     - **5 W board: H10 at (51, 116),** the same place between the jacks.
     - **So ten and six holes belong to the board alone;** four carry the display, and MP804 and MP805 hold only the
       heat sink, with the same screws as the other three spacers. H14 leaves 0.005–0.04 mm where 5 N on the corner of
       the heat sink bent the board by 1.1–1.4 mm, H12 0.01–0.05 instead of 0.24–0.56 mm at the microphone jack
       ([sim/mech](sim/mech/README.md), [figure](hardware/osw-25w/README.md#fastening-in-the-case)).
     - **The loudspeaker amplifier is not fitted** in the first build of both boards: U1002, J1006, R1018–R1021 and
       C1017–C1020. The headphones do not need it: their buffer is the second half of U1001, whose first half amplifies
       the microphone. JLCPCB places 201 parts instead of 209; 336 of 409 parts are fitted on the 25 W board, 328 of 345
       on the 5 W board.
     - **The rule on the firmware is eased** (CLAUDE.md): it may be changed without asking as long as no protection and
       no limit gets looser.
   - z33. **The accessory port out on both boards, and one board to build, 28 December 2026.**
     - **The accessory port is not fitted on the 5 W board either** in the first build (J903, U901, F901, D904,
       R912–R917, C912–C916), approved by the owner. One flag for both boards, `ACC_PORT` in `design.py`, takes the
       place of `ACC_FITTED`. On the board only the DNP marks of the 15 footprints changed; ERC, DRC, the netlist and
       the layout check find nothing. The 5 W board has 313 of 345 parts fitted now, 190 of them by JLCPCB; the 25 W
       board had it so since 22 December. The 3D view of the 5 W board shows the port as an object of its own, hidden at
       the start, as that of the 25 W board.
     - **The owner builds the 25 W board only, and one of it;** the samples from Würth are meant for two. The order list
       is for one board now, with a few spares: about 150 € now and 80 € with the board, instead of 304 € for two sets.
       The shipping decided how it is split: Mouser delivers free from 75 € since April 2026 (below it 25 €), DigiKey
       from 50 € (18 €). Six common ICs take the Mouser order over its limit, and all that comes from DigiKey is one
       order with the board. The list of the 5 W board stays, for whoever builds one.
     - **Wire of 0.75 mm for the 0.7 and the 0.8 mm,** which Reichelt does not have: every coil on a T68 of both boards
       meets its value at the same angle, within 1°, and the RF chokes read the same and lose 0.14 instead of 0.12 W in
       the copper at 2.7 A ([winding guide](hardware/WINDING.md#what-you-need)). Würth's screws M3 × 6 turned out to be
       nylon: steel ones come from a hardware shop.
     - **The air coil L1131 needs no meter,** the owner's question: wound on its drill it is right within about 10 %,
       and even 15 % off the stage loses 1.6 W at most in the first `cal sweep` at 5 W; 5 % of inductance are about 1 dB
       of power, which the radio sees ([sim/pa](sim/pa/README.md#air-core-series-inductors-at-25-w), `aircoil25.py`).
       A meter is for the low-pass coils, whose three must match.
     - **JLCPCB makes five boards at least and assembles two of them at least:** so there is a spare with parts, and
       bare ones to practise the soldering of the EPC2052 on.
   - z34. **Labels on the silkscreen of both boards, 28 December 2026** (the owner's wish: which coil is for which band,
     what is low-pass and what is not, and the other areas named like the receiver). 45 new texts on the 5 W board and
     47 on the 25 W board, only on F.Silkscreen; the designator of R910 on the 25 W board moved. Placed by a search for
     free room that keeps clear of pads, parts, holes and other texts, then looked at; a script checked that the nearest
     coil of every band label belongs to that band, and that every label at a test point names the net of that point.
     DRC, parity, netlist and layout check find nothing on either board, and of the Gerbers of the 25 W board only the
     one of the front silkscreen has changed. Where they stand:
     [5 W board](hardware/osw-5w/LAYOUT.md#v03-28-december-2026), item 7,
     [25 W board](hardware/osw-25w/LAYOUT.md#routing-of-v03-from-22-december-2026), item 17.
   - z35. **Both boards released as v0.3, 29 December 2026** (the owner's wish: everyone shall have the BOM and the
     files for JLCPCB that belong together): the tags `osw-25w-v0.3` and `osw-5w-v0.3`, from the same commit, built by
     `release.yml` as pre-releases. They come before the reviews are in and before anyone has built a board, and their
     text says so; from now on a change of a board raises its version.
   - z36. **A case for a 3D printer for both boards, a first draft, 29 December 2026** (the owner's wish: bottom and
     lid, a place for the loudspeaker, a wedge down to the display, slots, extensions for the buttons, a knob with a
     hollow for the finger, a hole for RESET, and all of it to be shown and hidden in the 3D view):
     [hardware/CASE.md](hardware/CASE.md). `case.py` builds it from the board file with Open CASCADE, so it follows a
     moved hole or jack; `case.py --check` looks at the files, in the CI too.
     - The lid ends 0.5 mm above the glass of the display and opens with a wedge of 45°. The lid has all four walls and
       comes down over the jacks; tongues of the bottom close the walls under them. The screws sit at the sides and at
       the rear, ridges hold the front edge.
     - The first button stands 18.4 mm from the axis of the encoder, too close for a cap beside a knob of 28 mm. So both
       caps sit 4.9 mm further forward and 1 mm further right, each on a foot that reaches back onto its switch.
     - The bottom has bosses with heat-set inserts under the holes of the board, and rings under the four standoffs of
       the display, so that a press on the touch does not bend the board.
     - On the 25 W board one could reach through the wide gap between the fins of the heat sink to the choke behind it,
       which carries RF: a small wall of the lid closes the gap at the rear. Over the cutout there is still no grille
       (22 December 2026).
     - The one-piece 25 W case needs a bed of 300 × 300 mm; so bottom and lid come in halves as well, for 180 × 180 mm.
     - Checked: every part one closed body, no supports, at least 0.4 mm to every part of the board, 1 mm round the heat
       sink. Neither board needed a change. Not printed yet.
   - z37. **The case after the owner's word, a short main page, and the releases v0.3.1, 29 December 2026.**
     - **The case:** its look, colours, texts and flat feet stay. New on both: seven holes of 1.6 mm in the front before
       the internal microphone MK1001, and a hole with a tube for BOOTSEL beside the one for RESET. Bottom and lid in
       one piece are the case; the halves are an option in a folder of their own, `case/optional-halves`. Halves and
       not the whole lid standing: that of the 25 W board would fit onto a bed of 256 × 256 mm only across the corners,
       one long wall would hang free at a height of 157 mm, and the layers would run across its thin top. Two cones now
       centre the halves, and a fine groove makes a line of the seam. `casepics.py` draws the case from inside and the
       halves, with labels.
     - **The main page:** 1 400 words instead of 10 500, as the owner feared that it scares people off. Nothing went
       lost: the research in short, the story of the 25 W board, the roadmap, the longer design and a page with every
       picture are documents 03 to 07 in [docs](docs/README.md), which has an index now, and
       [sim/README.md](sim/README.md) shows every calculation with its answer and the diagrams.
     - **What a radio costs** stood there as 60–80 €, the estimate for the parts of a small series. The order lists for
       a single one say about 195 € (5 W) and 230 € (25 W) without VAT and boards, and so does the main page now.
     - **The first screen of the 5 W radio** offers 5 W, no longer 25 W, in the pictures and in the 3D view
       (`screen1-5w.png`).
     - **The releases** `osw-25w-v0.3.1` and `osw-5w-v0.3.1`: the same boards as v0.3, with the case as a zip and
       pictures of the board in its case and bare. The owner's rule from now on: wherever a board is shown, it is shown
       in its case as well. The Gerbers of both are those of v0.3, but for their date; the parts lists and positions are
       identical.
     - **The blog post** has an update with both boards and the case. Five of its links, dead since the folders moved on
       27 December, lead to their files again: after moving a file, look at the links of the blog post too.
   - z38. **Every screen on the main page, a tidier 3D view, both output stages in the drawing, 29 December 2026.**
     - **The drawing of the transmitter** on the main page showed the 25 W stages alone, since the one of the 5 W board
       had given way to it. It shows both now, one or the other behind the same phase and envelope.
     - **The screens:** `firmware/osw/tools/ui_tour.py` uses the simulated radio of either board as somebody would
       (tunes, talks, makes a contact in FT8, paints an SSTV picture, sends it and gets it back) and takes 20 screens,
       their overview and an animation of 44 s. They are on the main page, in the firmware's README and on the display
       of the 3D pictures and of the 3D view, where the mockup of 23 December stood until now. The CI takes them again
       on every push and fails if one is out of date or the menu has an entry without a picture.
     - **What the tour found in the firmware:** the power meter of the transmit screen jumped with every syllable, and
       "24.9 W" touched its bar. It shows the peak envelope power now and holds it for a second, as the SWR; the bars
       are a little shorter. No limit and no protection has changed. The simulator has somebody at the microphone
       (`sim mic voice`) and a clock that can start at a given second (`--utc`), and its host build is optimised, which
       halves the time of the tests.
     - **The 3D view,** as the owner wants it: 25 W or 5 W, "Full" with every part or "Light" as the first build, no
       more checkboxes for the parts of the board; the case, its bottom, its lid; every screen. The buttons, the knob
       and the loudspeaker belong to the lid.
     - **Two findings of the CI.** The check of the case failed, since the accessory port had become part of the full
       board in the 3D view and stood in the floor of the case: it is a model of its own again. And Ubuntu's C library
       rounds its sines a little differently, which moves the peak of a spectrum, the order of two FT8 lines and the
       noise of a picture: `ui_tour.py --check` compares the interface closely and the invented signals roughly now,
       and the CI keeps what it drew when the check fails.
     - **Measured beside computed:** `measurements/phase_path.py` draws the phase path of the Si5351, measured on 19 and
       20 December, over the line of `sim/polar`. The figure stands in the quick test, in the comparison of the three
       ways, with the measurements and with the calculations.
     - **The blog post** is new, dated 29 December, at the same address: the complete radio and the links at the top,
       then the project day by day with its research, calculations and measurements, and the links again at the end. Its
       pictures are the English originals; `docs/blog_pictures.py` copies them again after a change. The post of
       6 December with its updates is deleted, as the owner asked; the history of its repository keeps it.
     - The owner's rule from now on: whatever is added, everything that shows it is updated in the same go.
   - z39. **The encoder moved, a larger knob, sunk into the lid, 29 December 2026.**
     - **The places** (the owner's wish, approved from a proposal with pictures): the encoder in the middle between the
       display and the first button, 9 mm to the left and 4 mm to the rear on both boards, H6 and four small parts with
       it. The terminal of the loudspeaker, which stood in between, is behind the display on the 25 W board, right below
       the loudspeaker, and beside the rear right corner of the display on the 5 W board.
     - **The copper:** besides ground six nets were routed again on the 25 W board and seven on the 5 W board, those of
       the encoder and of the loudspeaker, +3V3 and a short piece of I2C_SDA; no RF, clock, PA or envelope line. The
       lines to the loudspeaker are shorter, 45 and 32 (25 W) or 81 and 63 (5 W) instead of 116 and 79 mm. The ground
       planes have as much copper as before or a little more (In2 +1.2 and +0.6 cm²). ERC, DRC, parity, the netlist and
       the layout check find nothing, the last one with the same figures as before.
     - **The board bends as little as before** at the encoder, at most 0.09 mm at 10 N, since H6 moved with it
       (`sim/mech/plate.py` again).
     - **The knob** has 34 instead of 28 mm. The owner had noticed that a hand which paints for SSTV or taps on the
       display lies right on it: so it is sunk into the lid now, flush with it, with 1.25 mm of room all round, and sits
       on the shaft without a coupler. For its grip the lid became 3.6 mm thick and lies 1 mm above the glass; the case
       is 39.9 instead of 38.8 mm high. At the 5 W case three slots of the vents end in a bow round it.
     - **As an option** a raised knob of 36 mm, 13 or 8 mm high, on its coupler, with a lid that has a small opening; a
       ring makes the opening of the standard lid small, also of the one in halves, which got a screw under the knob,
       since the opening cuts its edge.
     - **Shown anew:** the 3D view, the 3D pictures, the pictures of the case with a third one of the knobs, the floor
       plans, the layers, the prints at 1:1, the pictures for reviewers, how the board is fastened, the blog post.
     - **Not in a release yet:** the new version of the boards waits for the owner's word. The workflow `release.yml`
       would pack the raised knob into the zip of the case as well.
     - **Found beside it:** `stitch.py` would add three ground vias on the 25 W board that were missing before; for the
       owner to decide (NEXT.md). Two wishes for the firmware stand there too.
   - z40. **Both boards released as v0.4, 29 December 2026.**
     - The owner's yes to the two open points of z39: `osw-25w-v0.4` and `osw-5w-v0.4`, with the version in the title
       blocks of schematic and board and on the silkscreen. The releases hold the case that fits these boards, the
       halves and the raised knob in folders of their own; v0.3 and v0.3.1 stay as they are, with the case that fits
       them.
     - **Three more ground vias on the 25 W board:** the way back beside a via of ENV_PWM_L, and two at PA_OUT.
       `stitch.py` asks for no other one now, on neither board. ERC, DRC, parity, the netlist and the layout check find
       nothing, the last one with the same figures as before.
     - **The parts are the same,** so the parts lists stay as they are; in the positions for JLCPCB only the four small
       parts beside the encoder stand elsewhere than in v0.3.1 (C1001, C1002, R1001, R1002).
     - The note at the controls in both schematics names the lid of the case now, no longer a front plate with a shaft
       extension.
     - **Found after the release:** the assembly drawings in it have the right revision in their title block, but a line
       below it still says "Draft v0.3". The files for the order are not concerned. It is corrected on `main`, and
       `boards.py`, which the CI runs, now fails if a title block or a text names another version than the revision.
   - z41. **Is polar SSB above 5 W out of reach? The objections checked, 29 December 2026.**
     - The owner showed a text that says so, for five reasons, and asked whether we can manage it all the same. Point
       by point, with our own model and with what others have built:
     - **The phase path is the bottleneck,** as the text says, but it is the part that is measured: −50 dBc at 16,000
       updates a second, −57 dBc at 24,000. The Si5351 need not jump by 180°: 7.8 kHz beside the carrier for 64 µs do
       it, placed around the null of the envelope.
     - **A delay of 10 to 100 ns does not spoil speech.** That holds for signals about 1 MHz wide. With two tones 1.2 kHz
       apart 100 ns give −141 dBc and 10 µs −61 dBc. The QMX sets its delay in steps of 3 µs ([Bringing SSB to
       QMX](https://qrp-labs.com/images/qmx/fdim/G0UPL.pdf)).
     - **The converter need not switch at 500 kHz to 1 MHz:** 384 kHz here, for 0 to 11 V at 3 A, with 0.8 W of loss.
       The Polar Explorer of K1LI and K1KP made 55 W on 40 m with 124 kHz in 2017
       ([QEX](https://www.arrl.org/files/file/QEX_Next_Issue/Mar-Apr2017/MBF.pdf)), 39 dB below PEP after its
       correction. What stays to be measured are the harmonics of the 384 kHz.
     - **Not only research does it:** the FlexRadio Aurora transmits 500 W with polar modulation, with a predistortion
       that adapts and a tuner built in, as it is "more sensitive to impedance mismatches than a linear amplifier"
       ([FAQ](https://www.flexradio.com/faq/)).
     - **The AM-PM of the stage is where the text is right,** and there a question was open here too (docs/02 §6, 4):
       what is the calibration from the dummy load worth at an antenna? `sim/pa/antenna.py`, new, gives the answer for
       both boards: −29 to −35 dBc at the worst angle of SWR 2 on the 25 W board, instead of −45 to −50 dBc;
       calibrated at the antenna −43 dBc or better. The firmware can do that without a change of a board (NEXT.md, a
       proposal).
     - On the way: the ringing between drain and network, which `pa25.py` hardly damps, puts ripples on the phase into
       a mismatch that belong to the model. `steady()` has an option for it now (`rp_lr`, off by default, so that the
       results of the other scripts stay as they are), and `polarsim.PA` takes a calibration made elsewhere
       (`cal_table`).
     - **`stitch.py`** asked for a fourth ground via on the 25 W board after the three of z40, at (170.05, 59.45),
       against what z40 says: it did not count a ground via that it had itself put a little beyond its distance. It
       adds none any more where one stands as close as the nearest free spot. Now it asks for none, on neither board.
     - **The two wishes of the owner for the firmware** (the knob quiet while the display is touched, CB channels on
       11 m) are kept for later (NEXT.md).
   - z42. **The calibration follows the antenna, CB channels on the knob, the knob at rest under the hand, 29 December
     2026.** The owner approved the proposal of z41 and both wishes, with the channels 41 to 80. All of it is firmware,
     so both boards have it.
     - **First the simulator:** its stage was ideal and did not care for the antenna. `antenna.py --curves` writes what
       the class E stages of both boards put out at 17 loads per band, `gen_simpa.py` takes it into the simulator (`sim
       pa real`, `sim antenna swr= deg=`), with the filter of the envelope. The simulated codec took its samples of the
       tap at uneven times; now it averages evenly.
     - **Two faults of the predistortion** came to light with it. Between the points of the calibration magnitude and
       phase ran straight instead of the phasor, which is wrong near V = 0, where the phase turns by up to 90° and
       hardly anything comes out. And below the calibration's power the largest envelopes were cut off, because full
       scale was worth the supply and not the output there.
     - **The method** (`pdtrack.c`, `txfollow.c`; [the firmware's
       README](firmware/osw/README.md#the-calibration-follows-the-antenna)): stretches of 5 ms of what is sent and what
       the tap hears, a least-squares fit of the stage itself to the last 40 of them, every third one a new table for
       the transmitter. The stage and not the error that is left, so nothing can build up. Smooth from point to point,
       so that a low voice does not bend the top; how smooth follows from what stays unexplained.
     - **What was missing at first:** at a few angles the calibration into 50 Ω, which happened to fit there, was
       better. The antenna also shifts the delay of the envelope's filter, by a few microseconds. That is measured where
       the envelope rises and falls, and corrected through the latency of the Si5351: up to 3 dB at the worst angle.
     - **Result** in the simulator, at the worst of eight angles of SWR 2, after two seconds of speech: −45 to −47 dBc
       on the 25 W board instead of −32 to −36 dBc, −42 to −46 dBc on the 5 W board instead of −33 to −37 dBc. With a
       receiver that has a DC offset, an image at −26 dB, noise at −50 dB and a crystal 0.8 Hz off, −42 dBc or better.
       Silence, a whisper, steady tones, AM and FM teach it nothing; an antenna that changes while somebody speaks is
       learnt within a second. The power stays the same, and no limit has changed.
     - **CB channels:** 1 to 80 on the knob, the channel large on the display. 41 to 80 lie below the band in `bands.c`
       and stay receive only; that table has not changed. The scan of the band searched 11 m in FM between the channels,
       in steps of 10 kHz from 26.970 MHz; now it goes from channel to channel. From SSB the band begins in FM, and the
       next band in its usual sideband again.
     - **The knob rests** from the touch until half a second after it. Whatever ends a transmission still works, and a
       touch of more than 10 s does not count.
     - **Shown:** the CB channels are a new picture in the tour of the screens, in the animation and in the 3D view; FT8
       and FT4, which look alike, share one in the overview.
     - **Found on the way, not changed,** as both concern the protection or the power: the SWR trip can be a false alarm
       on a falling envelope, and into a mismatch the stage gives another power than the one set
       ([NEXT.md](NEXT.md#firmware-open)).
   - z43. **CB channels 41 to 80 transmit like 1 to 40, and the power into a mismatch is held, 29 December 2026.** Two
     decisions of the owner on z42. All of it is firmware, so both boards have it.
     - **One lock for all 80 channels.** That 41 to 80 only received was the caution of z42, not the wish of the owner.
       The band 11 m in `bands.c` now begins at channel 41, on 26.565 MHz: with JP203 cut and `set tx11 1` the radio
       transmits on 1 to 80, without both on none. It receives on all of them, always.
     - **Computed first,** on both boards, from channel 41 instead of channel 1 on
       ([sim/pa](sim/pa/README.md#cb-channels-41-to-80)). No part changes. With 25 W on channel 41 the transistor loses
       4.3 instead of 3.2 W: speech keeps its 25 W, a long carrier comes down to 21 W when the room is at 40 °C. After
       an open line the trip leaves the junction at 142 °C at most, against 138 °C on 80 m (rated 150 °C). The 5 W board
       gives 5.6 W there, and into SWR 3 its V_ENV goes down to 8.0 instead of 8.3 V for the drain.
     - **A straight line that lay too low.** The firmware takes the loss of the transistor from three frequencies a band
       and draws straight lines between them. On the way from 11 m to the middle of 10 m the loss bends above such a
       line: up to 7 % at SWR 3 with the first point at channel 41, and up to 5 % already before, unnoticed, with the
       first point at channel 1. So both scripts now also compute the loss at five frequencies in between, and the table
       begins as much higher as the line needs to lie above all of them. No limit is looser than before, on no
       frequency; one is tighter: on the 5 W board the tuning carrier that does not trip goes up to 0.75 instead of 0.8
       W, so that its drain stays below 54 V on channel 41 as well.
     - **The power held,** for the moment ([how](firmware/osw/README.md#the-power-towards-the-antenna)): the firmware
       compares FWD with what V_ENV gives into 50 Ω, and takes V_ENV back until no more than the power set goes towards
       the antenna. A carrier into SWR 2 at the worst of eight angles, in the simulator with the stages as computed: 25
       instead of up to 43 W on the 25 W board, 5 instead of up to 7.8 W on the 5 W board. In loud speech V_ENV is there
       after about 8 ms and rests from then on.
     - **Two weaknesses found by the tests:** another antenna in the middle of a transmission was learnt only within
       half a second, as the mean still held the old one; now a millisecond more than 15 % off begins a new mean, and
       V_ENV is there after about 10 ms. And an SWR trip threw away what it had just seen; now the next transmission
       begins with it.
     - **What it costs:** with less V_ENV the calibration that follows the antenna leaves up to 1 dB more, −41 instead
       of −42 dBc at the worst angle of SWR 2 (the 5 W board on 10 m).
     - **The false alarm of the SWR trip** (z42) is as good as gone with it: in the loudest speech into SWR 2 none of 16
       angles trips any more, on no band, where 4 to 6 did on the 25 W board. What is left is a first word into an
       antenna not known yet, 4 of 384 of them, on 80 and 40 m. So the trip stays as it is. Should the board need it all
       the same, the proposal of z42 was this: when the envelope falls fast, FWD and REF still fall behind their RC of
       50 µs and keep their ratio, but the limit for REF belongs to the smaller FWD of that moment and is tighter there.
       The check of every sample would take the limit for the largest FWD of the last 100 µs. An open or shorted line
       would trip as fast as now, for there REF rises while FWD stays; only while the envelope falls would a trip come
       up to 100 µs later (`txg_fast_build` in `txguard.c`, `txfast.h`).
     - **To try the lock without a board:** `sim jp203 cut` cuts the jumper in the simulator. And `channel 19` from
       another band now begins in FM, as the band itself does; it had stayed in SSB.
     - **Found while trying it:** the receive screen and the CW screen said RX during a transmission and showed an
       S-meter. Now a red TX stands there, and in the place of the S-meter the power and the SWR.
     - **Kept for later,** as the owner wishes: what the power into a mismatch is to be in detail
       ([NEXT.md](NEXT.md#firmware-open)).

   The approved plan, for reference (30 points in the chat and the mockup of six screens at 480 × 320, now in
   `firmware/osw/docs/ui`): one firmware for operation, tests, calibration and
   diagnosis; core 1 for the DSP, the transmitter and its protection (the rules of sim/pa in one module that every
   transmit command passes, the test commands too), core 0 with FreeRTOS for the display (LVGL), USB, FT8 and the
   settings (written without FreeRTOS, kept so: item z7); only permissive libraries (pico-sdk, TinyUSB, LVGL,
   FreeRTOS, ft8_lib, CMSIS-DSP); the firmware as a
   simulator on the PC and in the browser; USB with a console (text or JSON, input injection, screenshots), CAT like
   a TS-480 and a sound card; a Python test program that writes reports into `measurements/`, a workshop page next
   to the web flasher (Web Serial) and a guided self-test on the radio; a black box of the last seconds before a
   trip; calibrations of the touch, the frequency (against a standard-frequency station), the receive I/Q, the polar
   transmitter, the S-meter (through the tap), power and SWR, the ADS1115 and V_ENV; a check of the windings and a
   helper for tuning the class E stages; USB, LSB, CW, AM, FM, FT8/FT4 without a PC and digital modes over USB (no
   WFM: the filters end at 33 MHz, the codec gives about ±46 kHz); milestones M0 (skeleton, console and simulator,
   on the bench Pico with the Si5351 module) to M5. From the software side the board needs no change: a USB keyboard
   on OTG would need 5 V at the Pico's USB socket (VBUS is not connected), Bluetooth a Pico 2 W.
2. **S1** (below): **done** on 24 December 2026, with the labels of v0.2: the DRC finds nothing at all.

## v0.3 routed, 23 December 2026

**Routed, 23 December 2026.** Steps 1–14 of
[Routing of v0.3](hardware/osw-25w/LAYOUT.md#routing-of-v03-from-22-december-2026) are done: the four stages, the drivers'
supply, the PA networks with PA_OUT and V_ENV, the copper taken over from v0.2, RF out, the envelope converter, the
power distribution (the input, +VIN and its branches), the supplies, the envelope PWM, CLK_TX (129.5 of 135 mm), the
remaining signals (item 12), the ground stitching (item 13) and the owner's decisions P1–P5 (item 14; all five
approved by the owner on 23 December 2026). 2939 tracks (12.3 m) and 1370 vias, 840 of them ground. DRC without
errors and without unconnected items, the schematic parity clean; `layoutcheck.py --strict` passes, and
`ROUTED: "true"` in hardware.yml makes the workflow hold that. Since then: R1032, the display's reset from GPIO1
of U1003 (step j above), the silkscreen (routing item 15; 58
warnings left in the gate loops, S1 below, done in routing item 16 with the labels of v0.2), the layer pictures (`hardware/images/osw-layer*.png`), the floor plan
and the schematic PDF, P3: the PA computed with the inductances of its copper as routed (below), the 3D images and
the blog; the 3D view on the web page has switches of its own for the bare board, its parts and the accessory port,
which is hidden at the start (asked by the owner, 23 December 2026: hiding the board took the fitted parts with it).
The 80 m network searched again with the stage as routed (`pa25.design`, 23 December 2026) comes out as it is
(2.7 nF, 33 nF, 680 nH, 3.3 nF). Next: the list above. Found while routing and decided (P1–P3 below, all three
done):

- **S1, the silkscreen outlines in the gate loops:** the parts of each gate loop sit 0.15–0.2 mm
  apart, closer than the silkscreen outlines of their footprints allow, and the outline of the heat sink HS801 crosses
  the pads of C8x2: 58 DRC warnings, no errors. The board house leaves silkscreen off the pads, so nothing breaks.
  Proposal: copies of these footprints in `lib/osw.pretty` without the outlines that collide (U8x1, Q8x1, C8x1,
  C8x2, R8x1–R8x4: the pin-1 marks stay) and the heat sink's outline broken at C8x2, like the jacks at the edge on
  v0.2; or leave them. **Done** (24 December 2026, asked by the owner together with the labels of v0.2, routing item
  16 in [LAYOUT.md](hardware/osw-25w/LAYOUT.md)): the DRC finds no errors, no warnings and no unconnected items.
- **P4, the width of PA_OUT:** the bus from the PA relays to K901 (0.8 mm on B.Cu over the In2 ground, about 165 mm)
  has about 32 Ω instead of 50 Ω. Over its length it turns the 50 Ω of the low-pass filter into about SWR 1.24 on
  10 m, 1.22 on 11 m and 1.10 on 20 m at the stages, which detunes them a little. 0.4 mm would give about 50 Ω but
  warms up by about 16 K more at 25 W; 2 mm over a cut-out in In2 (In1 is then its ground) gives about 49 Ω.
  Proposal: 2 mm over the cut-out, or 0.5 mm as a compromise; it stays at 0.8 mm until decided. **Done** (2 mm
  over the cut-out, routing item 14): a two-dimensional field solution with the solder mask gives 46 Ω instead of
  the 49 Ω estimated (1.7 mm would give 50 Ω); on 10 m that is SWR 1.03 at the stages instead of 1.24.
- **P5, VIN_RAW before the fuse:** the placement planned VIN_RAW about 20 mm on B.Cu under U101, but the rule area
  `U101 thermal copper` forbids tracks there. It now runs on B.Cu around the U101 copper (routing step 8): about
  76 mm from J102 to F101 and 12 mm from J101, 2 mm wide (1.1 mm over 5 mm), 0.25 mm or more from ground. A short
  there is protected only by the fuse of the supply lead. Proposal: keep it so, as the lead needs its fuse anyway;
  the alternative is to move F101 next to J101 and J102, a change of the placement at the input. **Decided:** it
  stays so.

## v0.3 placed and reviewed, 22 December 2026

**Placed for routing, 22 December 2026 (evening).** E1–E3 and W1 of the review below are done (approved by the
owner that day): R806 1 kΩ, R1031 1 kΩ in T_CS, HighCurrent 2.0 mm and the class Switch (1.2 mm) for SW_ENV and
SW_5VF; `route.py` and `layoutcheck.py` check v0.3, and `board.py` draws the rule area `U101 thermal copper`. Before
routing, the gate loops were placed tight ([layout guide](hardware/osw-25w/LAYOUT.md), Tier 1, item 1). The first placement
gave 6.2 nH turn-on and 4.5 nH turn-off; now it is 3.0 and 3.1 nH. The shunt capacitors now fill the drain row from
the die (on 40 m two of them were in the far rows). DRC: no errors; the layout check passes. Found while placing,
for the owner to decide:

- **P1, gate resistors on 80 m (and 40 m):** the model of `sim/pa` assumed 1 nH in the gate loop and 0.3 nH from
  the drain to the shunt capacitors. With what the layout reaches (3.3 and 1.1 nH) the gate peaks at 5.74 V on 80 m
  into 50 Ω and at 6.10 V into SWR 3, at a 5.2 V supply (the L78M05 gives 4.8–5.2 V). The gate is rated 6 V at most.
  The peak comes from ringing at the drain after the turn-on, which couples into the gate. Raising both gate
  resistors brings it down: 3.9 Ω gives 5.53/5.71 V, 4.7 Ω gives 5.45/5.57 V. The efficiency stays at 0.80–0.81 and
  the transistor's loss rises by only 0.06 W: in class E the transistor turns on at zero volts, so a slower edge
  costs almost nothing. 40 m with 2.7 Ω: 5.33/5.73 V, with 3.9 Ω 5.28/5.52 V; 20 and 11+10 m stay at 5.4 V or
  below. Proposal: 4.7 Ω in R811/R812, 3.9 Ω in R821/R822; same footprint, so the placement stays. Then give
  `pa25.py` a gate resistance per band. **Done** (`design.py`, the board's values; `pa25.py`, see P3).
- **P2, bump 3 of the EPC2052:** it is a source bump between the drain strip, the Kelvin bump 2 and C8x1, and no
  ground track reaches it without narrowing the drain strip or widening the gate loop. Left without a track, the
  bump is soldered but unconnected in KiCad's eyes, which DRC would report. Proposal: bump 3 joins SKb in the symbol
  (`symbols.py`, stacked on SK). C8x1 then returns straight into bump 3, which shortens the turn-on loop a little, and
  the drain current keeps the three bumps 7–9. SKb still meets ground only inside the die. **Done** (routing item
  14): a link of 0.48 mm on F.Cu from bump 3 to the SK track at C8x1. The loop does not get shorter after all: bump 3
  lies farther from the G track, 3.14 nH through it against 3.08 nH through bump 2, about 3.1 nH with both.
- **P3, the firmware limits with the layout's drain inductance:** with 1.1 nH at the drain the peak into SWR 3 at full
  V_ENV rises from 67–69 V to 77–81 V on 80 m and up to 93 V on 40 m (7.0 MHz). That is still below the 100 V rating,
  but `limits25.py` derived the V_ENV limits from 0.3 nH. Proposal: once the PA is routed, extract the gate-loop and
  drain inductances from the copper and rerun `pa25.py`, `limits25.py --summary` and `clamp25.py` with them. **Done**
  (23 December 2026; [sim/pa](sim/pa/README.md#transistor-and-driver), [firmware
  limits](sim/pa/README.md#firmware-limits-at-25-w)): `LAYOUT` in `pa25.py` holds each stage as routed, 3.1 nH in the
  gate loop (11+10 m 4.1 nH), 1.1 nH from the drain to the first row of shunt capacitors and the gate resistors of P1
  (11+10 m keeps 0.3 nH: there the 1.1 nH add to the series inductor, which is tuned on the bench), and the whole chain
  from `pa25.py` to `clamp25.py` ran again. Into SWR 3 at 11 V the drain reaches 77, 89, 75 and 68 V, within the 90 V
  that `limits25.py` allows, so the heat still sets the limits; the gate peaks at 5.25 V (5.6 V into SWR 3 at a 5.2 V
  supply). At the bottom of 80 m the transistor loses 3.73 W instead of 3.49 W at 25 W, and with the room at 40 °C a
  long carrier there keeps 23 W instead of 25 W; speech is not affected. Into an open or shorted line at 11 V the drain
  reaches 104–122 V (before 100–116 V), on 40 m 2 V above the 120 V that the EPC2052 allows in pulses (at the V_ENV of
  25 W 119 V); the model damps the ringing at the drain only with 2 mΩ, so these are upper estimates, and the trip ends
  them within about 45 µs. When the drive stops, the drain reaches 119–203 V from a carrier and 30–47 V from SWR 30 at
  0.5 V (before 16–42 V): the rule to stop the drive only below 0.5 V holds. `parts25.py` now takes out the DC level
  that a capacitive load leaves undetermined behind the series capacitor (it had put up to 110 V on the output capacitor
  of 40 m into SWR 2; on the board it is 0). The shunt capacitor of 80 m now carries 12.6 A rms instead of 8.7 A, 0.30 W
  in each of its four 1206 instead of 0.14 W (an upper estimate, as the model hardly damps the ringing; 80 m is not
  fitted in the first build), that of 40 m 6.5 A instead of 4.7 A (0.14 W each); the low-pass and output capacitors see
  at most 150 V into SWR 3, so C0G 200 V stays.

**Review before the routing, 22 December 2026** (asked by the owner that day: the electrical side above all, and every
document, the blog included). The four findings, approved by the owner that day and done (above):

1. **E1, DRV_DIS with USB alone (new in v0.3):** R205 holds PA_EN_N high, so U804 on +3V3 drives DRV_DIS to 3.3 V
   into IN− of the four LMG1020, whose +5VP is off. The current runs through their input diodes into the rail,
   limited only by R806 (100 Ω, up to 27 mA in all); the data sheet allows VDD + 0.3 V. Proposal: R806 1 kΩ, at most
   2.7 mA. Enabled, IN− then stays at 0.21 V or less (four pull-ups of at least 100 kΩ against 1 kΩ) against VIL of at
   least 1.1 V, and the edge becomes 4 µs (1 kΩ and 4 × 1 nF) against the 0.38–1.9 ms of the delay. 10 kΩ would put
   IN− at up to 1.4 V.
2. **E2, T_CS with USB alone (since v0.2):** U1003 drives its chip select T_CS high from its reset on, straight into
   the touch controller of the unpowered display module (+3V3F). Proposal: 1 kΩ in series in T_CS at U1003, as R1028
   and R1029 sit in T_CLK and T_DIN. The firmware rule (CS0 as a GPIO, low) stays, but it does not hold in BOOTSEL.
3. **E3, track widths for 3 A:** HighCurrent (1.2 mm) was sized for the ≈ 1 A of v0.2. v0.3 carries about 3 A at a
   25 W carrier, up to 7 A for milliseconds into SWR 3, on +VIN, VIN_RAW, VIN_F, ENV1, VENV_F and VENV; 1.2 mm on an
   outer layer warm up by about 12 K at 3 A and drop 0.12 V over the 118 mm from R703 to the farthest choke.
   Proposal: 2.0 mm for these nets, on the outer layers only, and SW_ENV and SW_5VF in a class of 1.2 mm of their
   own, so that the switch nodes stay small (`CLASSES` in `board.py`, regenerated while nothing is routed).
4. **W1, the routing tools are still partly v0.2:** `route.py` names the parts of the PA of v0.2 in the regions that
   other nets avoid (Q801–Q803, C805, L801, C702, the net DRAIN) and stops with an error on v0.3; it lacks the class
   Gate and the fine-pitch parts of v0.3 and needs the rule area `U101 thermal copper`. `layoutcheck.py --strict`
   checks the hot loop of the envelope buck with C702 (on v0.3 a capacitor at the supply of U701) and with pad 2 of
   Q701 (a source pin of the LFPAK56), no longer checks the source vias (`SOLID_GND` is empty on v0.3), and forbids
   ways that the [placement notes](hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026) plan: the choke's end of
   the drain strip and the Kelvin sense on B.Cu, CPL_A and CPL_B on B.Cu, LPF_OUT on In2. Proposal: bring both tools
   to v0.3 before routing; no change to the board.

Done in the review (documents and figures, asked for with the review): the [layout guide](hardware/osw-25w/LAYOUT.md)
describes v0.3 (quick guide, net classes and rules, the critical spots, V_ENV and PA_OUT on the outer layers, the
measurements of the routed v0.2 marked as such); the block diagram of the transmitter in the README is new (one stage
per band under one heat sink, no hybrid); the research in the README and the figure of the three ways carry the 5 W
of their date; sim/pa, sim/tuner (with the power into the antenna at 25 W) and sim/filters (the T68 of v0.3) tell
v0.2 and v0.3 apart; CONTRIBUTING, the firmware README and CLAUDE.md name v0.3; the firmware notes under Next
(item 8) follow v0.3; the blog's line at the top names the update of 22 December. Checked and fine: the pinouts and
footprints against the data sheets (EPC2052, LMG1020 in YFF, UCC27282, SC18IS606, Q101, Q701 and Q702, U702, U802,
U804, U805), the inputs between the supply domains with USB alone (74AHCT08, TBD62083A, UCC27282, PCM3060, RP2350,
the clock of the front buck behind R220), the 3.3 V levels into the 5 V drivers (LMG1020 VIH at most 2.6 V, UCC27282
2.4 V, AHCT 2.0 V), the LMG1020 on the L78M05 (4.75–5.25 V, recommended up to 5.4 V), the power-up (IN− pulled up
while U804 has no supply, the PAN lines pulled down), the I²C addresses, the coupler, the tap and the ADC ranges.

**v0.3 on `main`, v0.2 archived, 22 December 2026; next: routing.** The plan of the owner of 22 December, with a
release for every board, is done:

1. v0.2 finished on `main` (the two counts of its READMEs) and archived: the branch `osw-5w` and the annotated tag
   `osw-v0.2` on its last commit, with a note at the top of its READMEs; its notes M1–M3 (the drive at a reset, C906,
   a surge against U701 and Q701), which v0.3 solves, stay in its NEXT.md for anyone who builds v0.2.
2. The release [OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) (a pre-release) has the
   Gerbers as a zip, the BOM, the position file, the schematic and the assembly drawing as PDFs, the 3D model as STEP
   and GLB, and `SHA256SUMS`. The new workflow `release.yml` builds it from any tag `osw-vX.Y` that matches the revision
   of the board, after the ERC and the DRC; the tag message gives the title and the text (hardware README, Fabrication
   files).
3. The branch `osw-25w` went into `main` through pull request #4 with a merge commit (3f06d3a). Before that, on the
   branch: the README, docs/01, the hardware README, CLAUDE.md and the other documents describe v0.3, the links to
   the files of v0.2 point to the tag and the release, and `fab.py` names the zip after the revision of the board
   (`osw-v0.3-gerbers.zip`).
4. After the merge: the 3D view on the web page shows v0.3, the branch `osw-25w` is deleted, and the blog post has
   the update of 22 December (v0.3 at the top, the links to the files of v0.2 in the archive).

**Case at the heat sink, decided by the owner on 22 December 2026:** the display stays as it is (17 mm standoffs, its
glass flush with the flat plate); the fins go up through the cutout of about 99 × 40 mm, 3.4 mm above the plate,
without a cover or grille (a printed grille was proposed and set aside); vent slots in the front wall right in front
of the heat sink feed the fin channels with room air, as the heat path assumes
([layout guide](hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026)). The 3D view can hide the heat sink
(`export3d.py`, `heatsink.glb.gz`), and models hidden in KiCad stay hidden in its export (the variants of the Pico's
model, which a local export showed).

**Accessory port and heights, decided by the owner on 22 December 2026:** the box header J903 moves to the bottom of
the board, behind the controls (`BOTTOM` in `board.py`): in the stack the tuner sits under the radio and nothing goes
on top, so the ribbon goes straight down. J903 and its parts (U901, F901, D904, R912–R917, C912–C916) are not fitted
in the first build (`ACC_FITTED` in `design.py`); nothing else on the board needs them (checked against the
netlist). The 3D models of the film capacitors C704 and C705 stand at the heights of the Würth parts, 16.5 and 11 mm
instead of 21 and 15 mm (`SCALE3D` in `board.py`), and `layoutcheck.py` checks every part outside the display and the
heat sink against the underside of a 2 mm front plate with 1 mm of air (19.65 mm; the tallest, a T68, 18.8 mm). The
dies stay 2 mm inside the rear edge of the heat sink, next to their networks: in its middle they would run only about
1.5 K cooler (`heat25.py`: 115.5 instead of 117.0 °C on 80 m), but each drain would need about 17 mm more track, some
2–4 nH and 4–7 pF that the class E network would have to absorb.

**Board v0.3 placed, not routed, 22 December 2026.** `design.py`, `sheets.py` and `board.py` hold
v0.3: schematic (ERC 0, `check.py` 235 nets without a difference), the board placed on 275 × 150 mm (DRC without
errors, silkscreen warnings only, parity clean, 499 connections to route), `layoutcheck.py` passes with every way
straight from pad to pad within its target. New: the four 3D images, the floor plan figure, the 3D view with a switch
"all bands" (`export3d.py`, the stages the first build leaves out), the heat path with the placed positions
(`heat25.py`: 117 °C on 80 m and 118 °C on 11+10 m at a 25 W carrier with the room at 40 °C, `P_LIMIT` 3.5 W holds),
the bending on the holes of v0.3 (`plate.py`: nine columns, the encoder 0.006–0.033 mm, the buttons 0.009–0.027 mm),
and the documents reviewed for v0.3 (hardware README, layout guide with the
[placement of v0.3](hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026), build options, procurement, sim/pa,
sim/mech, the library READMEs). The owner asked on 21 December what a short or an open line at the antenna does:
answered in the chat (with the firmware protection the junction stays at 135 °C at most; tuning at 1 W withstands any
load).

**Deviations D1–D31 from the approved points, approved by the owner on 22 December 2026** (numbered as in the chat of
that day):

1. D702 SMAJ15A (TVS, Würth 824500151) with R706 47 Ω feeds U701, instead of a 15 V Zener on 10 Ω (12): a Zener in
   SOD-123 would take 1.1 A from a 26 V surge through 10 Ω; the TVS stands surges, 47 Ω drop about 0.5 V.
   `supply25.py` takes the driver supply 0.5 V below the input: the converter loses 0.78, 0.84 and 0.93 W at 12, 13.8
   and 16 V.
2. C704 1.5 µF PP and C705 330 nF PET, Würth film capacitors, instead of 1.8 µF and 390 nF (13). `pa25.py` computes
   with them and with the 89 nF at the chokes (20 nF in the first build): −1.7 to +0.1 dB up to 20 kHz, −3 dB at
   42.5 kHz, 80–83 dB at 384 kHz; IMD3 after predistortion −61, −57, −51 and −50 dBc, within 1 dB of before.
   `limits25.py` and `clamp25.py` take the filter from `pa25.py`; with it and the heat path of the placed board, D = 0
   35 µs after an open or shorted line keeps the junction at 134 °C on 80 m and 135 °C on 11 m.
3. The T106 cores in three mixes: -2 on 80 m, -6 on 40 and 20 m, -17 on 11+10 m (2 named only the size).
4. U805, a 5 V regulator of its own (+5VP) for the four LMG1020 and U802: on 11+10 m the driver draws about 120 mA,
   which would take U101 to 3.3 W.
5. U802 SN74AHCT08 passes CLK_TX only to the stage whose network relay is on (PANxx).
6. U804 (74LVC1G17 with R805 10 kΩ and C806 47 nF) delays the disable of the drive by 0.38 ms at least, 0.8 typical,
   1.9 at most (26 said about 0.3 ms); enabling takes 0.4–0.8 ms, so the firmware raises V_ENV only 1.5 ms after
   PA_EN_N.
7. R707 10 Ω in the high-side gate, R708 2.2 Ω in the low-side gate, bootstrap C711 100 nF; the snubber R709/C712 DNP.
8. The Kelvin source of each stage as a net of its own (SK80, SK40, SK20, SK10) with a PWR_FLAG for the ERC.
9. ENIG instead of HASL in the board setup: flat pads for the die and the DSBGA.
10. WA-SMST 9774010960R (through-hole) instead of WA-SMSI 9774010360 (SMD), M3 × 6 screws from below into threads in
    the base; the screws put the heat sink at ground.
11. H4 back on the right edge (x 271, y 50.5) instead of the front right corner; MP804 and MP805 stand on the case as
    columns, with male-female M3 hex spacers (34).
12. Series capacitors 30, 20, 9.4 and 4.4 nF (two 1206 each) instead of 33, 22, 10 and 4.7 nF; the turns of the series
    inductor take up the difference when the power is tuned.
13. R703 (20 mΩ, 2512, 1 W) stays generic: Würth has none; Vishay WSL2512R0200FEA fits.
14. R911 1.2 Ω in 1206 (Würth 560112132010).
15. The 1 nF 0402 at IN− of the drivers stays generic: Würth 885012205061 is discontinued.
16. Shorter sheet titles.
17. Placement: the dies at 2.67, 33.17, 63.67 and 74.63 mm along the heat sink instead of 24.25 mm apart, where the
    lanes of 30.5 mm put the drains; 0.2–1.6 K warmer, `P_LIMIT` holds.
18. The heat sink 4 mm further to the rear than in the floor plan (x 175–272, y 108–145.5); U803 2 mm in front of its
    front edge, in the middle (19).
19. The LMG1020 on the IPC level C land pattern of KiCad (the same lands, a tighter courtyard), so that its
    capacitors and gate resistors sit at the balls.
20. Each driver 2.3 mm to the right of its die instead of 4.5 mm in front of it: a shorter gate loop; the board beside
    the driver runs 6–8 K warmer (82 °C on 11+10 m with the room at 40 °C; the LMG1020 about 91 °C, rated 125 °C).
21. The blocks that v0.3 leaves as they were keep the hand placement of v0.2 (`placement-v02.json`).
22. The low-pass bank two bands per row, the T68 crosswise.
23. The spacers MP801–MP803 between the stages at x 195.7, 226.2 and 262, MP804 and MP805 at x 180 and 267.
24. A rule in `osw.kicad_dru` lets the pad ring of the WA-SMST reach its 4.4 mm hole, as KiCad's land pattern has it;
    to check with the board house's DFM.
25. A net class Gate, 0.3 mm, for the gate loops.
26. C833, the bypass of the 20 m choke, in front of its relay, about 13 mm from the choke.
27. F101, Q101, D104 and R103 right of U101 (VIN_RAW about 20 mm on B.Cu under U101, as planned; routed around the
    U101 copper instead, P5 above); R901 and R902 in a row under
    T901; R207 and JP203 moved for the envelope converter.
28. `sim/bands.py` stays at v0.2 (5 W). Done: CLAUDE.md names `NET` of `sim/pa/pa25.py` for the networks of v0.3
    and keeps `LPF` and `BPF` equal to `sim/bands.py`.
29. Done: the workflow `hardware.yml` has `ROUTED: "false"` while v0.3 is not routed, so unconnected items do not fail
    it and `layoutcheck.py` runs without `--strict`; the steps say v0.3. Set it to `"true"` once the board is routed.
30. Done: `fab/` (Gerbers, zip, position file) and the layer pictures of v0.2 left the branch; the tag `osw-v0.2`
    and its release keep them, and the READMEs link them there.
31. Done: the four models only v0.2 used (C_2220, TO-92, SOIC-20W, SRR1260) left `lib/kicad-3dmodels`, and
    `footprints.py` retires `L_Toroid_T37_Vertical` and `L_Toroid_T50_Vertical`; the tag `osw-v0.2` keeps them.

**Next:** the owner looks over the repository, the blog and the board first (22 December 2026); then fine placement
and routing of v0.3 in KiCad (from then on the KiCad files are the source for good, never
`--force`), the routing notes in the layout guide. Claude routes, the RF-critical paths first (the owner, 22 December
2026): the gate loops, the drain nodes and the lines to the relays, the low-pass bank with the coupler and the
antenna path, the half bridge of the envelope converter and its filter, then the clocks, the supplies and the rest;
after the RF-critical part the layer pictures go to the owner for a look, and KiCad stays closed while Claude routes.
Then `ROUTED: "true"` in the workflow, `fab.py` and `layers.py` for v0.3, and the tag `osw-v0.3` when the owner wants
its release. Before ordering: the footprints at 1:1 with the heat sink on its spacers, the MOSFET values from the
data sheets, the expert review of the schematic.

## 25 W in the radio, 20 and 21 December 2026

**Board v0.3 begun, 21 December 2026 (branch `osw-25w`).** The owner decided on the numbered proposals for 25 W in
polar inside the board; v0.3 replaces v0.2:

1. **Transistor and driver:** one EPC2052 (EPC, GaN) and one LMG1020 (TI) per band. The gate loop has a Kelvin source
   (the return of the driver on its own track to the source bump next to the gate) and 2.7 Ω in OUTH and in OUTL.
2. **Heat sink:** one standard extruded aluminium heat sink lies on the four transistors, over a soft insulating Würth
   WE-TGF pad; Würth WA-SMSI SMD spacers with M2/M3 screws set the gap. Only flat parts under the heat sink. The heat
   sink is at ground; its capacitance at the drain belongs to the 10 m network.
3. **First build:** the receiver on all bands, the transmitter stages of 20 m and of 11+10 m. The stages of 80 and
   40 m (driver, transistor, network, band relay) are DNP. README and blog images show all bands; the 3D view gets a
   switch "all bands" next to "display" (`export3d.py` OBJECTS, `web/3d/viewer.js`), after placement.
4. **Order:** v0.3 without v0.2 first; parts that only v0.2 needs are not ordered.
5. **Power:** set continuously with V_ENV; less power automatically on SWR, heat and low supply. 11 m and 10 m: as
   much as the heat allows, 18 W or more welcome.
6. **Networks:** weighted to the segments used most: the bottom of 80 m (CW, FT8), 28.0–28.5 MHz, and 11 m.

The 25 W model has the EPC2052 and the weighted networks now ([results](sim/pa/README.md#25-w-for-board-v03); since
23 December with the stages as routed, P3 above): at least 25.2 W at V_ENV = 11 V on 80, 40 and 20 m, 25–30 W from
26.965 to 29.0 MHz and 19.5 W at 29.7 MHz; with a 25 W carrier at most 7.4, 4.7, 4.1 and 7.1 W of heat on 80, 40, 20
and 11+10 m (in the transistor 3.7, 1.1, 0.5 and 3.4 W, each at the lower edge of the band), 2.1–2.3 A at 13.8 V, IMD3
after predistortion −62 to −50 dBc; at 5 W 1.2–2.2 W of heat. The Kelvin source keeps the gate at 5.25 V on 80 m
(7.1 V without it, rated 6 V); into SWR 3 the drain reaches 89 V at most.

**Next, in this order** (commit and push after each, the owner's wish):

- a. Done, 21 December: the networks of 80 m and 11+10 m weighted as in 6
  ([segments](sim/pa/README.md#where-the-bands-are-used)); at the lower edge of 11 m the transistor loses 3.4 W at
  25 W instead of 5.7 W, 29.7 MHz gives 20 W. Open, for the owner: an 80 m network that may fall to 20 W at 3.8 MHz
  (2.2 nF, 714 nH) would halve the loss of the transistor at 3.5–3.6 MHz (2.5 instead of 4.3 W at 11 V); the heat
  sink must stand the 3.4 W of 11 m anyway.
- b. Done, 21 December ([parts at 25 W](sim/pa/README.md#parts-at-25-w)): at a 25 W carrier the series inductors
  lose 1.0–1.2 W (T106 size), the low-pass inductors 0.38–0.47 W (T68; the T37 would reach 86–94 °C), the low-pass
  and output capacitors see up to 160 V into SWR 3 (200 V), series and output capacitors 3 A, the shunt capacitor of
  80 m 8.7 A; the RF choke carries 3.1 A (7 A into SWR 3), too much for the FT50-61. Proposals to the owner.
- c. Done, 21 December ([coupler at 25 W](sim/pa/README.md#coupler-at-25-w)): with v0.2's 4.7 kΩ FWD reaches the
  3.3 V of the ADC at 16–17 W; R904/R906 10 kΩ with 10 kΩ to ground give 2.0 V at 25 W and full scale at 63–65 W.
  C906 200 pF instead of 180 pF: directivity 27–53 dB instead of 22–28 dB. R901/R902 dissipate 0.12 W at 25 W and
  0.21 W into SWR 2: 2512 instead of 0805. At 1 W the diodes cannot see below SWR 1.5. Proposals to the owner.
- d. Done, 21 December ([v0.3 at 25 W](sim/filters/README.md#board-v03-at-25-w)): R911 1.2 Ω instead of 2.7 Ω lowers
  the tap and the K901 leak alike by 7 dB; R908 4.7 kΩ in 2512 with R909 120 Ω keeps the division and halves the load
  on R908 (0.26 W, 0.58 W into SWR 3; the 2.2 kΩ 1206 would see 0.56 and 1.25 W). Level and leak as on v0.2 at 5 W:
  6.2–11 dB below full scale. The receiver needs no more protection. Proposals to the owner.
- e. Done, 21 December ([converter and supply](sim/pa/README.md#envelope-converter-and-supply-at-25-w)): half-bridge
  of two PSMN7R5-30YLD (LFPAK56) with a UCC27282, Würth WE-HCI 22 and 15 µH, film capacitors, R703 20 mΩ (0.4 V/A,
  full scale 8.25 A), F101 MF-LSMF500/16X, a P-channel MOSFET instead of D101 (the SS34 would lose 1.5 W). The
  converter loses 0.7–0.8 W at 25 W; the radio draws 2.6 A at 13.8 V, 3.0 A at 12 V, briefly 5–6.6 A into SWR 3;
  supply 13.8 V for 5 A. MOSFET values from listings, to check. Proposals to the owner.
- f. Done, 21 December ([firmware limits](sim/pa/README.md#firmware-limits-at-25-w)): up to SWR 3 the heat sets
  the limit, not the drain (69 V). At the lower edges of 80 m and 11 m a long carrier keeps at least 14–15 W at
  SWR 1.2, 8 W at SWR 1.5 and 4 W at SWR 2 (worst phase), in the middle of the bands 19–21 W at SWR 1.5. An open or
  shorted line at 11 V: 58–81 W of loss, 100–116 V at the drain (120 V allowed in pulses of 5 ms). The drive must
  never stop while V_ENV is up: from 25 W into 50 Ω the drain would reach 110–203 V, from an open line 385–702 V;
  below 0.5 V it stays at 16–42 V. A trip sets the converter to D = 0 and keeps the drive running until V_ENV is
  below 0.5 V (70–114 µs); with 35 µs to D = 0 the junction stays at 134 °C, so the firmware suffices. A reset of the
  RP2350 stops the drive at once (R205): v0.3 needs a delay of about 0.3 ms there, or a clamp at the drain. Junction
  estimate: U803 plus three low-passes of the loss (10 ms, 50 ms, 5 s; 19 K/W in all). 25 W from 12–12.5 V on, 19 W
  at 10.5 V. Tuning: 1 W into any load, 5 W below SWR 3; relays only with V_ENV at 0 and the drive off. Proposals to
  the owner. The 80 m network of a. would leave more room for mismatch at the bottom of the band.
- g. Done, 21 December ([floor plan of v0.3](hardware/osw-25w/LAYOUT.md#floor-plan-of-v03-proposal-21-december-2026)): the
  board grows to 275 × 150 mm. The four stages sit under the heat sink at the front right corner, their networks
  behind it in lanes of 30 mm (T106 lying flat, T68 chokes standing); the relays K1101–K1131 move from the drain to
  the network outputs and join on PA_OUT. K901 and the low-pass bank stay as on v0.2 (the receiver takes the antenna
  through the low-pass of its band). The G6K carries 2 A, the path 0.71 A at 25 W. The envelope converter leaves the
  room under the display (the WE-HCI is about 12 mm high) for a place next to the networks; J903 moves behind the
  controls. Option to compute: air-core series inductors for 20 m and 11+10 m. Proposals to the owner.
- h. Done, 21 December, before f, which needs its limit ([heat path](sim/pa/README.md#heat-path-at-25-w)): Fischer
  SK 04 (37.5 mm) on the four dies, WE-TGF 40115005 (0.5 mm, 5 W/(m·K)) in pieces of 4 × 4 mm, five WA-SMSI
  9774010360 (M3, 1 mm). 20.6–21.0 K/W from junction to room, two thirds through the pad; a 25 W carrier takes 80 m
  and 11 m to 116 °C with the room at 40 °C. `P_LIMIT` 3.5 W (4 W at 25 °C) in `pa25.py`. U803 behind the heat sink;
  the firmware adds 19 K/W × the loss. The gap (0.35–0.45 mm) is checked at assembly; the gate resistors of
  11+10 m need 0.14 W (two 5.6 Ω 0603 in parallel). Hot stages in the middle. Proposals to the owner.

**The owner approved all 35 proposals of a to h, 21 December 2026** (numbered as in the chat):

- a. 1: the 80 m network stays as computed (25 W across the band).
- b. 2: series inductors on cores of the T106 size, lying flat (a footprint to draw: both winding ends side by side
  at the gap of the winding); 3: low-pass inductors on T68, standing; 4: every capacitor of the networks and the
  low-passes C0G 200 V; 5: series and output C two 1206 in parallel, the shunt C four on 80 m and three on 40 m;
  6: RF chokes T68-2 with 23 turns (3 µH).
- c. 7: R904/R906 10 kΩ with 10 kΩ to ground at the ADC; 8: C906 200 pF; 9: R901/R902 in 2512.
- d. 10: R911 1.2 Ω; 11: R908 4.7 kΩ in 2512 with R909 120 Ω.
- e. 12: half-bridge of two PSMN7R5-30YLD with a UCC27282 on 10 Ω and a 15 V Zener; 13: L701/L702 WE-HCI
  74435582200 and 74435571500, C704/C705 film 1.8 µF and 390 nF; 14: R703 20 mΩ in 2512; 15: F101
  MF-LSMF500/16X, the P-channel MOSFET IPD50P04P4L-11 instead of D101; 16: four 10 µF 25 V X7R (1210) at the
  half-bridge; 17: a supply of 13.8 V for 5 A.
- h. 18: Fischer SK 04 (37.5 mm), WE-TGF 40115005 in pieces of 4 × 4 mm, five WA-SMSI 9774010360; 19: the hot stages
  in the middle, U803 2 mm behind the heat sink; 20: gate resistors of 11+10 m two 5.6 Ω 0603 in parallel in OUTH
  and in OUTL; 21: the gap measured at assembly, the heat sink at ground.
- f. 22: a long carrier limited by the junction estimate (125 °C); 23: SWR classes with the thresholds of the
  coupler; 24: a trip through the converter (D = 0, the drive on until V_ENV is below 0.5 V, then PA_EN_N); 25: the
  drive stops only below 0.5 V, relays switch only at V_ENV = 0; 26: PA_EN_N delayed by about 0.3 ms at a reset (RC
  and Schmitt trigger); 27: compute a clamp at the drain as the alternative to 26; 28: no transmission below 10.5 V
  or above 16 V; 29: tuning with 1 W into any load, 5 W only below SWR 3.
- g. 30: the board 275 × 150 mm; 31: the stages under the heat sink at the front right, the networks in lanes of
  30 mm, K1101–K1131 at the network outputs (both contacts in parallel) on PA_OUT, K901 and the low-pass bank as on
  v0.2; 32: the envelope converter next to the networks; 33: J903 behind the controls; 34: after the placement the
  holes, the bending of the board and the cutout in the lid; 35: compute air-core series inductors for 20 m and
  11+10 m as an option.

**The owner decided the two options and approved 36, 21 December 2026:**

- 27: **no clamp at the drain**; the firmware protects the stage (24, 25) together with the delay of PA_EN_N (26).
  [Computed](sim/pa/README.md#clamp-at-the-drain-at-25-w): a fast diode and a TVS to V_ENV would hold the drain at
  92–107 V instead of 110–203 V when the drive stops in a carrier into 50 Ω, but into an open or shorted line only
  at 130–204 V.
- 35: **the T106 stays**; air coils only as a fallback if the T106 runs warmer than computed.
  [Computed](sim/pa/README.md#air-core-series-inductors-at-25-w) for 20 m and 11+10 m: 0.70 and 0.55 W instead of
  the 1.09 and 1.03 W of a T106 at Q 150 in a carrier, next to nothing in speech, against a field that is not held
  inside and an inductance that moves with every touch.
- 36, approved: the converter goes to D = 0 when FWD falls below half of what V_ENV gives into 50 Ω. A transistor
  that fails as a short, or a drive that is gone, would otherwise draw up to about 73 A from a battery until I_PA is
  read (1 ms); with this rule 41–48 A for 0.1 ms. Firmware only.

Next (done 22 December 2026, above): v0.3 goes into `design.py`, `sheets.py` and `board.py`, placed and not routed;
then new 3D images, the 3D view, and a review of the documents on this branch (what is gone, new or changed). The
three findings that concern v0.2 (M1–M3: the drive stopping at a reset, C906, a surge against U701 and Q701) were
tasks in NEXT.md on main; they stay as notes in the archive of v0.2 (branch `osw-5w`).

The owner also asked for the concept of a robust class AB transceiver with large parts, perhaps as a second project
next to OSW; answered in the chat of 21 December (OSW core with a class AB PA module, or v0.2 with an external PA on
J903; the TO-220 types for 25 W on 10 m at 12 V are discontinued or weak). Not decided.

**Four corrections built in, 21 December 2026, night.** The check before ordering of 20 December found four faults
that ERC and DRC cannot see: the coupler without a path for direct current (both detectors near 0 V), K901 with the
footprint of the G6K-2P under a G6K-2P-Y, the three SS34 with a part number for the SMC package on SMA pads, and U702
clipping at 0.66 A. The owner approved the corrections the same night. ERC 0; DRC with parity 0 violations, 0
unconnected, 0 parity; `layoutcheck.py --strict` passes; `fab.py`, `layers.py` and `render3d.py` ran again.

1. **L901, 100 µH, CPL_V to GND:** Würth WE-GF 74476420 (1210), second source Murata LQH32CN101K23L. With it FWD is
   1.7–1.8 V at 5 W into 50 Ω and REF at most 0.04 V (ngspice, choke 100 µH with 5 Ω and 3 pF). On the board above
   C906, at the place of the label "50Ω", which moved onto the line of "RF OUT" (now "RF OUT 50Ω"); a 0.36 mm track
   joins it to C906, its ground pad goes to the via beside it. The coupler's space has no other free spot.
2. **K901 is a G6K-2P-Y:** footprint `osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm` (footprints.py), KiCad's -Y footprint
   with 1.6 mm contact pads: at the 2.2 mm pitch of the -Y, KiCad's 1.7 mm pads leave 0.5 mm between LPF_IN and its
   neighbours, the net class RF_PWR asks for 0.6 mm. Six pads moved by 0.02–0.66 mm; their tracks follow. All 13
   relays are now -Y, the type that is in stock.
3. **D101, D103, D701:** value SS34 as before; Vishay SSA34-E3/61T, second source Diodes B340A-13-F. Any SS34 in SMA
   fits (Vishay's own SS34 is the SMC package, so the MPN of 5 December mixed two parts).
4. **U702 is an INA180A1** (gain 20, same pins): I_PA is 2 V/A, so the ADS1115 reads up to ≈ 1.6 A at 3.3 V
   instead of 0.66 A; the PA draws up to 0.69 A into 50 Ω and 1.5 A at SWR 3. No firmware has the scale yet.

Before ordering, still: the footprints at 1:1 (the print of 20 December shows K901 with the old footprint; print it
again), the first display module measured, the expert review of the schematic (owner).

**The owner's idea for 25 W (20 December 2026), not decided yet:** rework the whole board for 25 W in polar, inside,
first on a branch; 10 m perhaps with less power, the first tests at 5 W. My answer: a branch makes sense (main keeps
v0.2, git cannot merge the KiCad files of the two, so fixes go over by hand); order the 25 W board after v0.2 is
measured; less power on 10 m and 5 W for the tests come from V_ENV alone; 11 m is CB, no amateur band. The open
points of the 25 W board went to the owner as numbered proposals; waiting for the owner.

**25 W stage computed, 20 December 2026, night** (point 1 of the proposal of 15 December, below). Polar works at 25 W
on all four bands with two CSD19538Q3A (TI) and one ISL55110 per band: at least 25.6 W at V_ENV = 11 V, 79–89 % drain
efficiency. With a 25 W carrier the transmitter makes 5.7 W of heat on 40 and 20 m, 8.4 W on 80 m and 10.0 W on 10 m,
and draws 2.2–2.5 A at 13.8 V. IMD3 after predistortion: −59, −54, −49 and −45 dBc on 80, 40, 20 and 10 m, 2.5–7 dB
worse than v0.2 at 5 W. What it takes: a pair of transistors, a driver and a network of its own for every band, because
relays at the drain would ring with the transistors; an envelope converter for 3.5 A; thermal vias to a heat sink or
the case. TO-220 transistors fail on 10 m: four IRF510 make 17.7 W of heat, an IRF530N does not work. Class AB with
four IRF510 makes 11.9 W at best, 20 W at the 55 % of docs/02. **Waiting for the owner:** the direction. My
recommendation stays: v0.2 as it is, 25 W in polar on the next board.
[Results and limits](sim/pa/README.md#25-w-for-board-v03)

## The Si5351 on the bench, 18 to 20 December 2026

**SYS_INIT explained, 20 December 2026, evening.** The flag of the four-band test comes from PLL B, which the quick-test
firmware never sets up: unlocked, it makes status bit 7 pulse for ≈ 0.19 ms every 9.74 ms, with and without playback and
at 400 kHz as at 2 MHz. With PLL B at 750 MHz it never came (0 of 4,500 reads, against 88 of 4,500), not even in register
1, which latches it. No bus error and no restart: registers 2–187 unchanged in all 100 runs, the phase of CLK0 the same.
With both PLLs locked neither lost lock in 30 s per band at 24,000 updates/s. The scope test is dropped. The rule for the
firmware is in Next, item 8. [Report and raw data](measurements/sys-init-20261220/report.md)

**Four-band Si5351 bench test, 20 December 2026.** The Pico captured the replacement module's CLK0 phase at
24,000 PLL updates/s over 2 MHz I²C on 3.65, 7.1, 14.2 and 28.4 MHz. After nearly five hours without USB power,
the four band means ranged from −57.32 to −57.00 dBc using the modeled envelope. After the four 150 s
dwells, the means ranged from −57.53 to −57.10 dBc. The largest change on one band was 0.28 dB. The first 150 s run on 80 m
and the third alignment on 40 m in both warm runs returned `SYS_INIT=1` with `LOL_A=0`. On the final pass
the bit cleared by the 50 ms recheck and CLK0 counted 7.1008 MHz. All 10,000 separate write checks matched.
The flag is explained above. Next, repeat on the assembled board before selecting the update rate, then measure the envelope stage
under load and the transmitter's two-tone spectrum. [Four-band report and raw data](measurements/four-band-20261220/report.md)

**Si5351 update-rate sweep, 19 December 2026.** On the replacement breakout, CLK0 followed 34,800 PLL updates/s
at 2 MHz I²C and 50,400/s at 3 MHz on the original two-tone pattern. A shorter pattern reached 66,250/s at
3.75 MHz. At 67,500/s the transfer no longer fit. The separate bus check failed all 1,000 readbacks at 4.286 MHz.
At 2 MHz, 24,000/s is a candidate for a longer run across the intended bands before choosing a transmitter rate.
The 16,000/s nominal baseline remains available. [Measurements, limits and raw captures](measurements/rate-sweep-20261219-195511/report.md)

**Replacement Si5351, 19 December 2026.** The replacement locked at 14.2 MHz on the same Pico 2. Firmware 0.1.0
still lost I²C readback after one PIO write. Both idle lines measured 3.29 V. Rebooting only the Pico restored
access to the powered chip, whose PLL registers had changed. [Replacement baseline](measurements/quicktest-20261219-153520/report.md)

The diagnostic build `0.1.0-diag-i2c1` reinitializes I²C1 at 100 kHz after returning SDA and SCL from PIO.
It read back all 1,200 writes at six bus speeds (100 kHz to 3 MHz). With a nominal 14.2 MHz carrier and 16,000
updates/s, the two-tone IMD3 derived from measured CLK0 phase with null-synchronous timing and envelope
projection was −50.0 dBc for both PLL and output-divider updates. [Full bench report](measurements/quicktest-20261219-154715/report.md)
A second full run after a Pico restart also passed all 1,200 readbacks. It gave −50.1 dBc (PLL) and −50.0 dBc
(output divider) under the same conditions. Each run saved 36 captures. [Repeat run](measurements/quicktest-20261219-194731/report.md)
The transmitter output and its envelope stage still need their own measurements on the assembled board.

**Si5351 bench test, 18 December 2026.** The first CJMCU-5351 (marked 25 MHz, 3.19 V at the chip) answered at
`0x60`. CLK0 measured 20.4909 MHz with 14.2000 MHz requested. Both PLLs also reported loss of lock with the CLK0
cable disconnected. In a separate PIO test, all five 1 MHz writes failed readback. Setup stopped before phase or
IMD could be measured. [Bench report and logs](measurements/quicktest-20261218-173807/report.md)

The replacement comparison above completes this bench test. The cause of the first module's loss of lock remains open.

## v0.2 routed and ready to order, 15 December 2026

**PCB cost badge, 16 December 2026.** The README's badges show the price of a bare board: ≈ 8 $ each, net (41 $ for
five at JLCPCB, without shipping and taxes; hardware/README.md, Fabrication files). The number is kept by hand: if
the price changes, change the badge and the paragraph together. The owner's decision: no PCBA badge, since there is
no reliable figure for it. **Open:** a badge for the parts cost, once a complete BOM with prices exists.

**German working versions removed, 15 December 2026, night.** The owner's decision: everything in the repository is
English, German only in the blog post. The German working versions in docs/de/ (00, 01, 02) are deleted; they held
nothing the English documents lack (headings and figures compared), and the git history keeps them. They had stayed
because CLAUDE.md, since 4 December, called docs/de/ "the owner's blog", so every session kept docs/de/01 in step.
Now CLAUDE.md (Languages), CONTRIBUTING (Language), the README, the headers of docs/00–02 and docs/01 (§1, open
point 5) say so. The blog's four links to docs/de/ point to the English documents (blog commit a3c2ef0).

**Open, nothing to change yet: 25 W on the main board? (15 December 2026, night).** The owner asked whether the 25 W
PA should go onto the main board instead of the PA25 module, and said to change nothing yet, only to keep the
thoughts. Nothing of it is decided; v0.2 stays as it is.

- **The PA25 as a module, earlier that evening** (answers to the owner's questions):
  - 25 W is the natural level at 13.8 V: push-pull with a 1:4 transformer (12.5 Ω drain to drain) gives 22–24 W; the
    G90 has 20 W. 10 W saves little (filters, relays and power entry stay). 50 W is only +3 dB for ≈ 6.6 A, ≈ 40 W
    of heat (a fan), a 1:9 transformer and a tuner computed anew. 100 W was set aside on 6 December.
  - Architectures: (A) linear class AB with 4 × IRF510 and no driver stage, since the radio gives up to 5 W (the
    IRF530N has 650–900 pF at the gate, 6–8 Ω on 10 m, the IRF510 ≈ 30 Ω); (B) polar as in the radio, which needs the
    envelope on pin 9 of J903 (not wired on v0.2) and a sample path back to the receiver; (C) RF LDMOS such as the
    RD16HHF1 of the Xiegu X108G, end of life since 12/2022 and often counterfeit. Recommended for a module: A.
  - The module would cost 80–110 € (six relays, twelve toroids, heat sink, power entry, board); the 25–40 € of
    docs/01 §11 counted a single low-pass.
- **For the main board:**
  1. Cheaper: the PA25 would duplicate the low-pass bank with its relays, the T/R relay, the SWR bridge, the I²C
     parts, the power entry, the jacks, a second board of 225 × 120 mm and the cables. On the main board come only
     bigger transistors, a stronger envelope converter, bigger cores, stronger relays and a heat path to the rear
     panel: roughly 30–50 € more.
  2. Cleaner: the measurement path R908–R911 taps the antenna line, so a PA on the board lies inside the
     self-calibration and its predistortion. The radio cannot see the output of an external PA25, whose −30 to
     −36 dBc IMD3 (linear, from the research) would be 7–13 dB worse than the −43 dBc of the radio alone.
  3. Cooler if it stays polar: a bigger class E stage on the same envelope converter, if it keeps ≈ 80 % (to be
     computed), loses ≈ 8 W at 25 W of FT8, against 20–25 W in class AB, and draws ≈ 2.7 A at 13.8 V, against a good
     4 A. A small heat sink or the rear panel is enough, without a fan and without a bias to set.
  4. One radio, like the G90: no stack, no cables between radio and PA, 30–35 mm lower than with the PA25 stacked.
     Protection and measurement exist (V_ENV limit from the SWR, loss limit from P_dc − P_out, U702, U803); QRP is a
     firmware setting.
  5. The reasons of 6 December (§5.1: heat sink, ≈ 4 A, case size, price) were those of a linear PA, and the
     "separate, elaborate envelope stage" of §3 was that of a module. In the radio the envelope converter exists and
     only grows.
- **Against:**
  1. Time: v0.2 is routed, and 25 W would redo the transmit section, for weeks: the PA and its driver (the 74ACT244
     cannot drive the gates of large transistors at 30 MHz); the four class E networks, whose relays K1111–K1141
     switch at the drain, where ≈ 3 A of RF would flow; the low-pass filters (T50/T68 instead of T37); the relays of
     the transmit path (25 W are 0.7 A in 50 Ω and 1.2 A at SWR 3; corrected on 20 December: the G6K-2 carry 2 A by
     their datasheet, 1 A is the limit for switching); the envelope converter
     (SOT-23 FETs and 1 A inductors today, ≈ 3 A then); the power entry (F101 holds 1.5 A); the measurement path
     (6.7 dB of headroom on 10 m at 5 W, so it would clip at 25 W); placement and routing of the right half.
  2. Two risks on one board: the biggest open risk is the phase over the Si5351. With a new 25 W stage on the same
     first board, one would not know which of them failed; at 5 W mistakes are cheap.
  3. 10 m is demanding: the drain load falls from ≈ 14 Ω to ≈ 2.8 Ω, where every nanohenry of the transistor leads
     counts. Whether long-lived TO-220 parts do it cleanly needs the computation; if not, 10 m gets less power.
  4. Heat and RF next to the receiver: ≈ 8 W and 7 dB more RF on the board with the Si5351 and the receiver, under
     the display. Solvable (the PA at the right rear edge, its transistors screwed to the rear panel, as in
     commercial radios), but new layout work.
  5. QRP-only builders pay 30–50 € more and carry a little more weight, and an external PA25 would also have served
     other QRP radios.
- **My recommendation, not approved:** build v0.2 as it is, as the cheap test bed of the polar idea (a second board
  follows the first build anyway). 25 W on the next board, polar: a bigger class E stage and a stronger envelope
  converter; the PA25 module, and with it phase 2b, dropped. Fallback, should 10 m not work cleanly in polar at
  25 W: a class AB stage with 4 × IRF510 on the board behind the 5 W stage, also inside the calibration loop, but
  with 20–25 W of heat on FT8. The tuner stays a module; its chain shrinks to J903 → tuner (sim/tuner: J903 is
  enough).
- **Proposed:** (1) compute in sim/pa a 25 W class E stage on all four bands with two or three long-lived
  transistor types: the driver, the place of the network relays, the envelope converter for 3 A, the heat, and the
  IMD with and without predistortion, with the class AB stage on the board for comparison. Done on 20 December
  (above). (2) Waiting for the owner: once decided, write the direction into docs/01 (overview, §5.1, §11, §12).

**Ribbon cable chain recorded, 15 December 2026, night** (commit 9e41cf2). Decided by the owner: each ribbon cable
joins two neighbours (J903 → PA25 → tuner). Every module header has the pins of J903; the PA25 passes I²C and TR on
and feeds the tuner's 5 V; the tuner holds its relays while TR is high; every module protects its end of the cable.
The cable: Würth IDC sockets 61201023021 on the flat cable WR-CAB 63911015521CAB. A ready-made 2 × 5 cable was not
found at Würth; the owner may have a part number. In docs/01 §5.3 (EN and DE), §4.11, §5.1 and sim/tuner.

**Documents checked, 15 December 2026, late evening.** README, hardware/*.md, docs/01 (EN and DE), CONTRIBUTING
and the blog went through for consistency after the routing: the status badge says "PCB routed, not built", the
counts are those of the board (358 footprints; 326 of the 331 parts of the BOM fitted, five DNP), the broken
Hackaday link is fixed, and the phrases "before or after the routing" and "in research" are gone. The first board
is assembled by hand; the README names an assembly service such as JLCPCB as the other way. The workflow
hardware.yml is strict now, as planned for the routed board: unconnected items fail the DRC step, and
`layoutcheck.py` runs with `--strict`. The GitHub description says the board is routed and its Gerbers are ready.
PROCUREMENT.md was checked against the BOM line by line (every Würth part and count matches); its list of the
Würth parts still to order has a column for two boards now. The blog shows the current board at the top
(picture 12, the 3D view with the display), and picture 01 moved to the section of 6 December.

**Labelled and ready to order, 15 December 2026, evening.** The owner labelled the board in KiCad: 28 texts on
F.Silkscreen (the title block with name, version, bands, modes, author and repository, the connectors and controls,
the jumpers, the input polarity and range, the speaker polarity) and moved the designators of J901, C415 and C416.
Every label sits at its part, and the polarities match the nets: the barrel jack centre positive, J102 "+" at
VIN_RAW, J1005 "+3V3" at pin 1 and "T_IRQ" at pin 14, the speaker "+" at SPK_O2 (VO2 of the LM4871, in phase with
its input). The eight DRC warnings that came with them are fixed (approved by the owner): the six small texts
("SMPS off", "3V3 ext", "11m TX lock", "TUNE + BTN", "+3V3", "T_IRQ") have 0.15 mm strokes like the designators
instead of 0.1 mm, JP201's designator sits above the jumper beside TP105's ("SMPS off" below it is its label),
TP103's 0.9 mm to the left, off the title block; "Reiceiver" is "Receiver". DRC without errors and warnings, parity
clean, `layoutcheck.py --strict` passes. `fab.py` wrote the files again (only the top silkscreen changed, the BOM and
the positions stay), `render3d.py` the 3D images (the front view stays), and the blog's picture 10 is new (the blog
repository is now cloned on the Windows machine too, next to this one). Seven labels lie under the display (MIC INT,
MIC/PTT, PHONES, KEY, TFT, +3V3, T_IRQ): readable while building, hidden in the finished radio. `fab.py` runs
kicad-cli in English since then (a temporary KiCad configuration, KICAD_CONFIG_HOME; the owner's settings stay
untouched), so Windows and Linux write the same files; before, a German KiCad wrote decimal commas into the legends
of the drill maps and "Nicht bestücken" into the BOM. Next: the owner's checks before ordering (hardware/LAYOUT.md,
Check before ordering: the footprints at 1:1, the display measured), then the order.

**PCB handover, 15 December 2026, evening: ready to order.** On branch `main`. The owner reviewed the routing by
hand in KiCad (small changes on DISP_DC, DISP_MOSI, FWD and I2C_SCL, committed as they were). A review for the board
house followed, approved by the owner: 23 vias whose hole lay in an SMD pad or within 0.07 mm of it moved beside
their pads (their tracks along, a stub to the pad; the three in C204's pad became one); only the thermal vias of
U101 and U107 and the one in D101's large pad stay. `stitch.py` added two ground vias. ERC clean; DRC without errors
and warnings, no unconnected items, parity clean; `layoutcheck.py --strict` passes. `fab.py` wrote the fabrication
files again (Gerbers, drill files, positions, the zip); the README links them (since that night in its section
Production data at the end of the board chapter, with a quick link under the badges). New:
`tools/schgen/layers.py`, the four copper layers as pictures (hardware/images/osw-layer-*.png and osw-layers.png),
in the README and the blog. The 3D images are rendered again. Next: the owner orders the board (JLC04161H-7628,
hardware/README.md, Fabrication files), the Si5351 quick test, the expert review of the schematic. The routing stays
unlocked (the owner's review); `routeio.py` still locks what it adds (`--nolock` leaves it free). After any change:
DRC with parity, `layoutcheck.py --strict`, the via-in-pad check (LAYOUT.md, Check before ordering), `stitch.py`,
then `fab.py` and `layers.py`. The history of the routing follows. Routed: the critical ways, the supplies (section a), section b (the relay coils with U205 and the
BAND/PAN/TX11_EN lines from U203), section c, the control lines: ENC_A, ENC_B, ENC_SW, BTN1_N, BTN2_N, TEMP_PA,
PA_EN_N, RUN, CODEC_RST_N, FWD, REF, KEY_N, KEY2_N, PTT_N, TR to R207, and I²C to U203 and U501, section d, the
front audio (microphone amplifier, AF filter and amplifier, phones, speaker amplifier U1002 to J1006, DAC_IP from the
codec, MIC_ADC to the Pico), and section e, the accessory port. **Every connection is routed:** DRC without errors
and without unconnected items, parity clean, `layoutcheck.py --strict` passes. Then the ground stitching (section
f): 174 vias 0.6/0.3 mm, 30 along the board edge (about every 6 mm, counting the ground vias already there), 33
along clock and RF tracks (a ground via within 4 mm of every point), 111 where the ground fill of F.Cu, In2.Cu or
B.Cu had no ground via within 10 mm (measured inside the fill). They bring back most of the fill that KiCad had
removed as islands (F.Cu 489 of 577 mm², In2.Cu 303 of 311 mm², B.Cu 37 of 66 mm²). Placed with the clearances of
`route.py`, outside every courtyard, not under the Pico, not in the U101 copper, 2 mm apart and 1.5 mm from the
ground vias before. **Fewer vias (15 December, afternoon):** six control lines were routed again with a via cost
of 10 to 25 (`route.py`), one after the other on the board with the new ways of the ones before: PA_EN_N 156 mm with
13 vias → 174 mm with 6, TR 212 mm/9 → 177 mm/6, REF 150/7 → 157/5, BTN2_N 124/6 → 131/1 (B.Cu almost all the
way), ENC_SW 107/6 → 105/3, TEMP_PA 53/6 → 54/4 (its hand escapes at U204 pin 6 and U803 pin 2 kept; without them
the router finds no way out of U204). 25 vias instead of 47 at about the same length; MIC_ADC stays (the router's
ways with fewer vias were 28 mm longer). Then `stitch.py`, now in `tools/schgen`, put four ground vias into fill
the old ways had cut. **The silkscreen is clean (15 December, afternoon):** the designators of D101, TP104, U104,
JP201, SW201 and U106 moved off pads and outlines, that of U101 off the rear edge (left of its pins: between the
pins and the tab it would sit under the body). The jacks J1002–J1004 and J101 reach over the board edge, and their
KiCad footprints draw the outline over it and over the notch of the 3.5 mm jacks (20 warnings). They now take copies
in `lib/osw.pretty` (`footprints.py`, `EDGE_PARTS`) whose silkscreen lines end 0.25 mm inside the edge and beside
the notch; design.py and the schematic name them, and the board footprints match their library: the DRC reports
nothing, no error and no warning. (Excluding the warnings in the project would not have helped: kicad-cli 10.0.8,
and with it the CI, ignores the DRC exclusions of the `.kicad_pro`, as KiCad's own demo projects show.)
Section e: the router took the short
lines at the port (ACC_5V 0.5 mm from F901 through C915 to J903 pin 1, with a branch to D904 pin 5; ACC_SCL hops
under ACC_5V on In2 at D904 and crosses ACC_SDA once between D904 and J903, as planned: 3 vias). SCL runs from R204
through the gap between VENV_SENSE and VENV beside the PA, under VENV on B.Cu and along y ≈ 140 to U901 (111 mm,
2 vias). SDA cannot follow it: around U204 the vias of TEMP_PA, SCL and ground and the In2 way of TR close the
entry into that gap, and In2 stays free under I_PA and VENV_SENSE. So SDA leaves the bus at the end of its diagonal
by R203, runs down the left side of the +3V3 line, under C706/U702 on B.Cu (In1 shields it), over VENV_SENSE, under
VENV on In2 and along the front to U901 (140 mm, 4 vias). TR from the via by R207 to Q901 through the gap between
the receiver filters and the PA, and to R917 down beside SCL and along the front edge on B.Cu (188 mm, 7 vias).
D904 pin 2 got its own ground via (the SDA and SCL tracks to J903 cut its pour off); the router's needless fanout
via at U901 pin 3 is gone. Section d: VCOM at U501 moved one lane outwards so that DAC_IP (pin 20) gets out between the pins and the
+5VA capacitors; MIC_ADC leaves the Pico under its body on In2 between pins 7/8 (82 mm, 6 vias; the router's own way
went round the end of the Pico, 109 mm with 7 vias); the speaker lines avoid the PA current monitor U702 and its
shunt R703 (the router first ran them between U702 and C706); a stitching via beside R1020 moved by 1 mm for the
via of the feedback branch of SPK_O1. SPK_O1 first ran its own way along the front edge between H8 and the end of
VENV_SENSE, away from SPK_O2: a loop of the bridge current. On 15 December (afternoon) it was routed again in a
corridor along SPK_O2 (`route.py` with the other nets masked): under SPK_O2's F.Cu diagonal on B.Cu, then beside it
along the front edge to J1006 (SPK_O1 116 mm with the feedback branch, 8 vias; SPK_O2 unchanged, 79 mm, 4 vias). Two ground pads that the new tracks cut off from the pour
(U1001 pin 4, C1007 pin 2) got their own vias: after a section, look for such pieces (KiCad lists them as
unconnected zone pieces of GND). How c was
done: first a ground via for every ground pin of U203, U204 and U501; then short escapes by hand, checked against
the clearances of `route.py`, out of the tight spots (U203, U501, U204 pin 6, U803 pin 2, the Pico pins 21/22); the
router did the rest. The encoder lines leave the Pico under its body (ENC_A on B.Cu, ENC_B on In2, past the antenna
keep-out), come out between pins 16/17 and 18/19 and run on B.Cu below the envelope stage along the front edge
(ENC_A 167 mm with 3 vias, ENC_B 157 mm with 5): a way through the middle crosses four walls (+VIN on B.Cu, +3V3 on
In2, VENV_SENSE on B.Cu, VENV on F.Cu) and needed seven vias. For review: some router ways have more vias than a
hand route would (PA_EN_N 13, BTN2_N and ENC_SW 6, TEMP_PA 6, REF 7; since the afternoon fewer, above). Lessons:
place the ground vias of an IC before routing around it; the router searches a window around the nearest points of
two islands, so an escape must end on the side of its target; on `--raster 0.1` a gap of 0.2 mm (between two pins)
closes, so take such pins out by hand; a via in a narrow ground strip can starve a thermal relief (it happened at
U201 pin 18: DRC after every step); a net routed again goes around the present ways of all others, so route
several one after the other.

**The board is OSW v0.2, the product board** (the owner's
decision of 10 December): every part fitted, no hybrid path, the codec DAC for the audio, a synchronized front buck,
the socket for a 4″ display, one TCXO footprint, test points as pads; the KiCad project is called `osw`. The tag
`devboard-v0.1` marks the development board before these changes. **Fine placement and routing have begun.
The KiCad files are now the source** (CLAUDE.md). Continue from `hardware/osw/osw.kicad_pcb`.
The floor plan
for the 4″ display is placed (approved in the evening, below), and the three proposals that followed it are built
in: GP4 ↔ GP20, H7 as a seventh column of the stack, layoutcheck.py in the CI. On 11 December the display went up
above the toroids, for a flat front plate, and the three terminals became low ones (below). The owner confirmed the
Si5351 quick test, 1:1 footprint checks and display measurements. The PA drain and source returns are approved.
The envelope hot loop, filter through L801, D701 clamp and Kelvin connections to R703 are routed and reviewed.
All seven Tier 1 items are routed, including U107 and the three PA gates. The 25 MHz reference and the three
Si5351 clock paths are routed and checked. CLK_RX and CLK_MON stay on F.Cu. CLK_TX changes to B.Cu at the PA,
with a ground via within 0.96 mm of each signal via. The four PA matching networks and the common PA_OUT bus
through K901 pin 14 are routed and checked. The four low-pass filters are connected from K901 pin 11 to T901
pin 1. Their estimated direct bypass capacitance including the relay allowance is 0.38–0.40 pF, against the
1 pF budget. T901 pin 2 now runs straight to J901. The mirrored coupler detectors, R908–R911 tap,
K901 receive-contact bridge and local flyback loop are routed and checked. The 50 Ω receiver path is routed
from K901 pin 21 through all four band-pass filters, the D401 clamp and C403 to U402 pin 7. The K901 copper
coupling estimate with the receiver input in place is 0.037–0.039 pF. The U401 divider and its feedback, the four
U402 sampling phases, VBIAS, U403 and RX_I/RX_Q to U501 pins 25/26 are routed and checked. Both ADC tracks
measure 30.193 mm on F.Cu. The four I²S lines and SCKI are routed between the Pico and the PCM3060.
The Si5351 control bus is routed with R201 and R202 beside U301 and connected to its local 3.3 V rail.
The display SPI, reset, backlight, touch bridge and both envelope PWM inputs are routed. The protected input
feeds C703 and the front buck. I_PA and VENV_SENSE reach U204, and the Pico shares SDA/SCL with U204 and U1003.
All Tier 1–3 signal paths and the U101 thermal copper pass `layoutcheck.py --strict`. U101 has 23 GND vias
and 6.587 cm² of local ground copper across the two outer layers after the supply routing. TP101 and the
local R101/R102/C104 input-voltage divider are connected. VIN_SENSE still needs the connection to U204 pin 5.
On 14 December the supplies and the relay lines followed (below): 101 outstanding connections, 28 silkscreen
warnings and no schematic parity differences.
The owner orders the parts: hardware/PROCUREMENT.md, ordering notes in hardware/README.md (Bill of
materials). The board also turns in the browser now, the display can be hidden (below); the enclosure is to be
designed with the owner as its next object.

## Accessory port and supplies (14 December 2026)

- **Accessory port, decided by the owner:** the minimal way. J902 (RCA keying), Q902, C911, D905 and the net TX_OUT
  are gone, and so is the terminal at the rear edge. J903 is a 2 × 5 box header (Würth WR-BHD 61201021621, second
  source TE 5103308-1) at the front right, in the former reserve, for a ribbon cable to an external PA; the RF stays
  on its own BNC cable. Pins: 1 ACC_5V, 3 SDA, 5 SCL, 7 TR, 9 free, the even pins GND. TR goes through R917 (1 kΩ)
  with C916 (1 nF C0G) to ground; it is the 3.3 V logic level, so other amplifiers need an adapter (transistor or
  relay). U901 with its pull-ups, series resistors, D904, F901 and C915 moved into the corner next to the header;
  R913/R914 turned so that their +3V3 ends face C912 and SCL and SDA leave U901 without crossing the supply. The
  3D model of the header is in `hardware/lib/kicad-3dmodels/Connector_IDC.3dshapes`. Docs: README, hardware/README,
  LAYOUT, docs/01 (§4.11, §5.1, §5.3) and docs/de/01, PROCUREMENT, BUILD-OPTIONS, sim/tuner.
- **Section a, the supplies, routed** with the new router `route.py` (and `routeio.py`, its KiCad side): +VIN to
  U103, +5V, +5VA, +3.3VA, +3V3, +5VF, 5V_LDO_IN, 3V3_EXT, 3V3_EN, VIN_SENSE (to U204 pin 5), in the widths of the
  net classes (Power 0.5 mm, mostly on In2, vias 0.8/0.4 mm). C112, C115 and C117 moved so that the supply runs
  through their pads; U202 with C201, C202 and JP202 moved between SW201 and TP202, out from under the display. A
  ground via with a short track at every regulator and decoupling capacitor of the section (C202 sat on a ground
  island before). One +VIN piece by the ground tab of U103 is 0.3 mm (clearance). DRC without errors, parity clean,
  `layoutcheck.py --strict` passes, U101 copper 6.59 cm².
- **Pitfall:** pcbnew's `SaveBoard()` without `aSkipSettings=True` writes default rules into `osw.kicad_pro` next to
  the saved board (net classes gone, hole to hole 0.25 mm); a DRC there is too lax. `routeio.py` saves without it.
- **Proposals for the owner:** (1) drop the RCA and 4-pin terminal footprints and models from `footprints.py` and
  `parts3d.py`, which v0.2 no longer uses; (2) the blog post: an update on the accessory port; (3) the rear area
  where the accessory port sat is free now.

## The 3D model in the browser (11 December 2026)

The owner wanted the board to turn in the browser, on a phone as well, with each object to hide on its own: the
board, the display, later the enclosure. Approved as five items and built:

1. **The page** https://technikweber.github.io/OpenShortWave/3d/ (`web/3d`): three.js 0.187.0, the files of its npm
   package unchanged in `web/3d/lib/three` (MIT), no CDN, so the page loads nothing from another server. A check box
   per object of `models/models.json`, buttons for the views slanted (as osw-3d-display.png), top and front; turn,
   zoom and move with the mouse or the fingers. German labels when the browser asks for German.
2. **`export3d.py`** exports each object with `kicad-cli pcb export glb` from a temporary copy of the board and
   merges its parts (18 000 for the board, one draw call each) into one mesh per colour, with 16-bit points, 8-bit
   normals and gzip: the board 3.1 MB with 454 000 triangles, the display 11 kB. The pads are left out: they lie
   under the parts nearly everywhere and would add half as many triangles again. kicad-cli writes the colours of
   the models linear but those of the board's layers as seen; the script converts the latter.
3. **README:** "3D model" in the link row, "→ Interactive 3D model" under the picture; hardware/README.md and the
   start page of the site link it as well.
4. **Blog:** a link under the top picture of the post.
5. **Workflow:** flasher.yml, now "web page and release", also runs on pushes to main that change `web/`, the board,
   `hardware/lib` or `export3d.py`. It exports the models in the KiCad container (they are not in the repository),
   and the web flasher keeps the UF2 of the latest release, checked against its SHA256SUMS; only a tag builds the
   firmware. A run by hand did build a development version before; now it takes the release as well.

Checked in Firefox (headless, WebGL) on a desktop and a phone-sized window: all three views, the display hidden and
shown, the German labels. Next with the owner: the enclosure, as a new object of the 3D view, parametric (build123d,
say) from the outline and the holes in board.py. To decide first: material, front plate, how the boards stack,
ventilation.

## The display above the toroids (11 December 2026)

The owner wants a flat front plate; raising the case over the toroids is dropped. So the display stands higher than
the toroids, on a longer socket and longer standoffs, and the tall green terminal J1006 next to it becomes a low
Würth one. The encoder gets a shaft extension with a knob and the buttons a plunger with a cap each, so they may sit
lower. The owner's answers:

1. **Height:** 15 mm standoffs on an ESW-114-12 would have left 1.9 mm between the glass and the T68 toroids, too
   little for a winding that sits a bit higher or a case top of 2 mm. A bit more room: the elevated socket Samtec
   ESW-114-23-G-S (13.59 mm; no Würth socket is higher than 8.5 mm) and four Würth WA-SSTII 970170321 (M3, 17 mm, hex
   5.5 mm, female at both ends). The glass lies 22.65 mm above the board, 3.9 mm above the T68 toroids (≈ 18.8 mm
   with their winding); a 2 mm plate that holds the display flush keeps 1.9 mm. The pins of the module's header go
   4.9 mm into the socket (Samtec: 3.68–6.35 mm), the plastic of the header ends 0.91 mm above it. The socket's
   tails stick out 3.2 mm under the board. Samtec's catalog and print agree on 13.59 mm for lead style -23 (the
   title of the product page says .635″, the height of lead style -33). Samtec had 38 ready to ship, DigiKey none.
2. **J1006** (loudspeaker): Würth WR-TBL series 2141, 3.50 mm, 691214110002, second source Phoenix Contact 1751248.
3. **J102 and J903 as well:** J102 the same part, J903 series 2109 at 2.54 mm, 691210910004 (the 2141 has no 4-pin
   part), second source Phoenix Contact 1725672. All three are 8.5 mm high instead of up to 18 mm; the cable entries
   of J102 and J903 stay 0.55 mm inside the rear edge.

Built in: `footprints.py` draws the terminals from their datasheets (`terminal_wurth(order)`) and the socket from
the Samtec print and its recommended layout (`socket_esw`, holes 1.04 mm); `parts3d.py` has their models and the
17 mm standoff, zinc-plated; `design.py` and `board.py` use them. The 2535 footprints and models and the KiCad model
PinSocket_1x14 are gone. Regenerated: ERC clean, DRC only silkscreen warnings, parity clean, check.py without a
difference, layoutcheck.py unchanged (the drain node 63.2 mm straight, as before). The smaller J102 and J903 left
room that the placer filled: 37 parts of the power, accessory and receiver groups moved with them. The designators
of J102, J903, J1005 and J1006 are back at the default, because their footprints changed: the owner places them
again. The BOM says "DNP" again; an export from a German KiCad had written "Nicht bestücken". `DISPLAY_MAX_H` stays
7 mm, although the parts on the back of the module now reach down to only ≈ 14 mm: it could go up to about 12 mm if
a part needs it.

Then approved by the owner: `draw.py` rounds the score of the automatic net labels to 1 µm, so that a tie goes to
the first spot on every machine. Before, the last bit of a float decided it, and Windows put TCXO_VDD (sheet
Synthesizer) elsewhere than Linux with the same scripts. 26 labels in 8 sheets moved to the other of two equal spots;
ERC, parity and check.py unchanged, no overlap in the lint. On the next run on Windows: the scripts should change
no .kicad_sch file. The six KiCad models the board no longer used are gone from lib/kicad-3dmodels.

Then approved as well: the front view as the fourth 3D image, `hardware/images/osw-3d-front.png`, shown in
hardware/README.md (Front and accessory port) and linked from LAYOUT.md. `render3d.py` draws the right part of the
board straight from the front without perspective and marks the top of the display glass and of the tallest toroid.
It takes the scale from the board's front edge in the render (its width and thickness, 17.46 px/mm), the heights
from the 3D models (`layoutcheck.height`: the glass 22.65 mm, L1101 18.77 mm), warns if the outline of the render
disagrees by more than 0.2 mm, and puts the labels where the render leaves room. `--blog FILE` writes the same view
with German labels: the blog's 08-platine-3d-von-vorn.jpg comes from it. KiCad's raytracer is not deterministic, so
every run changes the pixels of every image a little: commit only the images whose view has changed (this time the
new one only).

## OSW v0.2 (10 December 2026)

The owner approved the product analysis "OSW v0.2" of 10 December, items 1–6 and 8a:

1. **Name and version:** OSW, board v0.2. The project `hardware/osw-devboard` became `hardware/osw` (commit
   13db3a4), with every reference.
2. **Hybrid path out:** the hybrid sheet (DAC buffers, QSE, limiter), the drive selector U801, the shield can SH601,
   J601, R302/TP302 and TX_SRC with R206 are gone. The PA takes CLK2 directly (U802 inputs on CLK_TX, R804 holds
   it low).
3. **Audio from the codec DAC:** VOUTL+ (4 Vpp around 2.5 V) → R1015/R1016 (halve it to 2 Vpp, around VMID through
   C1010), C1009 (1 nF, ≈ 32 kHz) → the headphone buffer U1001 → break contact of J1004 → LM4871 at a gain of 3
   (R1020 33 kΩ): ≈ 0.56 W into 8 Ω. The front buck took GP20, the audio PWM of v0.1, and moved to GP4 in the
   evening (below).
4. **Dev-board options out:** the buck option of the main 5 V (U102, L101, FB101, C108–C111, JP101), JP102, the OLED
   header J1001, capacitive touch (R1025/R1026) with JP1001, X302 and Y301 with R306, R308 and R309.
5. **Everything fitted:** `FITTED = BANDS`, `not_fitted()` is gone. DNP are only U105/C118 (linear fallback of the
   front buck) and U202/C201/C202 (the Pico LDO option, which stays as decided). MK1001/C1016 (internal electret)
   were DNP as well until the evening, when the owner decided to fit them (below).
6. **Test points as SMD pads** (`TestPoint:TestPoint_Pad_D1.5mm`), off the BOM like H and JP (`not_bought()` in
   build.py).

8a. **Front supply: a synchronized buck.** U107 LM63610-Q1 (orderable LM63610DQPWPRQ1, TI): VSEL = VCC (fixed 5 V),
   RT on AGND (2.1 MHz without a clock), EN on VIN, behind FB103 with C124 (10 µF 25 V) and C125; C126 220 nF at
   CBOOT, C127 1 µF at VCC, L102 4.7 µH Würth WE-MAPI 4030 (74438357047), C128/C129 22 µF, C119 10 µF, C120 100 nF.
   SYNC/MODE from GP4 through R220 (1 kΩ): 150 MHz ÷ 70 = 2.1429 MHz, inside the 250–2200 kHz the datasheet allows
   (§6.7, minimum on and off time 100 ns); the harmonics fall between the bands, on 10 m 143 kHz below the band and
   300 kHz above it. Not 2.5 MHz as first proposed: that is above the sync range. An internal 100 kΩ holds
   SYNC/MODE low while the Pico boots (auto mode). Fallback U105 linear (not fitted), never both.
   - Footprint `Package_SO:HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm`: the PWP0016K drawing in TI's
     datasheet has the same land pattern (copper 3.4 × 5 mm, mask opening 2.46 × 2.30 mm). The variant with
     thermal vias has 0.2 mm drills, below the board's minimum; the routing adds at least 4 × 3 vias of 0.3 mm (TI:
     4 × 3 of 10 mil). The KiCad library has no model for this variant: board.py gives it the model of the same
     package without the mask suffix (`SAME_BODY`).

Also decided: the TCXO only in 3.2 × 2.5 mm (X301 = Würth 830410011101, second source CTS 525L25010ITR); U202 stays
not fitted; the board stays 225 × 120 mm; plan for the 4″ display (ST7796S, MSP4021), which plugs into the socket
J1005 (Würth 61301411821) and stands on 11 mm standoffs (since 11 December the Samtec ESW-114-23 and 17 mm, above).

### Floor plan for the 4″ display (10 December 2026, evening)

The owner approved the proposal as an image, items 1–4, and decided to fit the internal electret:

1. **Floor plan** as in the image (hardware/LAYOUT.md, Floor plan; `GROUPS` in board.py): the display MSP4021 over
   the front left (outline on User.Comments, `DISPLAY_AT`, parts below at most `DISPLAY_MAX_H` = 7 mm), the Pico
   behind it (`PICO`), codec, synthesizer and port expander in a row in front of the receiver, the front buck under
   the display, 95 mm from the mixer U402.
2. **Pins swapped:** the display SPI0 on GP2/GP3 (LCD_SCK, LCD_MOSI), the Si5351 bus on GP18/GP19 (SI_SDA, SI_SCL):
   display lines ≈ 33 mm instead of ≈ 175 mm, the Si5351 bus ≈ 55 mm instead of ≈ 100 mm. The quick test keeps
   GP2/GP3 on the breadboard.
3. **Envelope buck under the display;** L701 and L702 are the tallest parts there, 6.0 mm.
4. **H5 moved** to x 106, y 61.1 mm, under the rear right corner of the display. H7 (x 4, y 61.1) and H8 (x 106,
   y 116) are new and hold only the display, which stands on H3, H5, H7 and H8. With H6 the encoder gives the same
   0.007–0.04 mm as before ([sim/mech](sim/mech/README.md)).

- **MK1001 and C1016 fitted** (the owner has no microphone with a 3.5 mm plug). MK1001 sits at the front edge under
  the display, its capsule at x ≈ 28.5 mm: the front panel needs a sound hole there.
- **Built in with it:** J1005 and the display holes from the module's drawing (header 2.00 mm from the short edge,
  pin 1 towards the rear; to be checked on the first module); R301, R303, R304, TP301 and TP303 fixed right at the
  Si5351 outputs; the pull-ups R201/R202 near U301, where +3.3VA is; `tools/schgen/layoutcheck.py`, item 11 of the
  approved proposal (a target length per critical way, the distance U107–U402, the heights under the display);
  sim/mech with a press on the touch: 5 N over H7 bend the board by 0.17–0.37 mm, over H8 by 0.08–0.18 mm, on the
  six columns of the stack.

Then the owner approved the three proposals that came with it, built in the same evening:

5. **GP4 ↔ GP20:** CLK_MON on GP20, next to SI_SCL on GP19, so the firmware can sample SCL and the clock together
   as the quick test does on GP3/GP4 (tools/qt_analysis.py); CLK_5VF on GP4 (PWM2 A, the same slice and channel as
   GP20). R220 sits one row in front of GP4, turned towards SYNC/MODE of U107: the front buck clock ≈ 46 → ≈ 20 mm,
   CLK_MON ≈ 84 → ≈ 62 mm from R304 to the Pico.
6. **H7 is the seventh column of the stack:** the touch over H7 gives 0 instead of 0.17–0.37 mm, the other numbers
   stay as they are; the PA25 and the tuner get the hole at x 4, y 61.1 mm as well. H8 holds only the display.
7. **layoutcheck.py in the workflow hardware.yml,** without `--strict` until the board is routed: the distance
   U107–U402 and the heights under the display fail the job, a way over its target only shows in the table.

State after the regeneration: 12 sheets, ERC 0 violations, DRC without errors (54 silkscreen warnings), parity
clean, check.py 205 nets without a mismatch; 360 footprints, 333 parts in the BOM, 328 of them fitted.
layoutcheck.py: every way within its target but the drain node (63 mm of straight lines against 55 mm, Step 0 of
LAYOUT.md: C805 and TP801 onto the drain track bring it to ≈ 53 mm); U107 95 mm from U402; 102 parts under the
display, the tallest 6.0 mm. The 3D images and the floor plan figure show v0.2.

Open:

1. **Spread spectrum while synchronized:** the LM63610-Q1 datasheet names a ±5 % spread spectrum option, but does not
   say whether the orderable LM63610DQPWPRQ1 has it, nor whether a sync clock turns it off. Expected off while
   synchronized; check it on the first board (hardware/README.md, Open points, On the board, item 4).
2. **The first display module:** measure it against the drawing (header, holes, the parts on its back) and check
   the height of socket and header against the 17 mm standoffs: its pins reach 5.84 mm below the plastic in the
   drawing, 4.9 mm into the socket, and Samtec wants at least 3.68 mm. Correct its 3D model with it (`LCM_*` in
   tools/schgen/parts3d.py).
3. **Firmware:** the audio through the DAC, the clock on GP4 before the loudspeaker or the display draw current, the
   touch through U1003, the display on GP2/GP3 and the Si5351 bus on GP18/GP19 (Next, item 8).
4. **Front panel:** the sound hole for MK1001 at x ≈ 28.5 mm, just above the board.

### The display in 3D (10 December 2026, night)

At the owner's request the 3D view shows the display and its standoffs. `tools/schgen/parts3d.py` draws the
MSP4021 after its drawing (board, LCD with touch and its active area, an M3 screw in each hole, the header down into
J1005, the SD card slot on the back) and an M3 hex standoff of 11 mm; `board.py` stands the module on J1005, 11 mm
up, and the standoffs on H3, H5, H7 and H8 (`MOUNTED3D`). `render3d.py` draws a third image, the board as fitted
with the display from the front left (hardware/images/osw-3d-display.png, now at the top of the README); the two
views from above leave the module out, so that the parts below it show, and keep the standoffs. DRC, parity and
layoutcheck.py as before.

## Dev board v0.1 (history up to 10 December)

- Dev board v0.1 is drafted for 80, 40, 20 and 10 m with an on-board relay bank: per band a class E network, a
  7th-order low-pass and a band-pass, each behind a G6K-2 (twelve relays plus K901), driven by a TBD62083A at the
  TCA9555 (since 7 December). 11 m is received through the 10 m filters; transmitting there is locked by JP203 and the firmware.
- v0.1 is fitted for 20 m and 10 m (`FITTED` in design.py); 80 m and 40 m are placed and marked DNP. Since
  8 December the first build also leaves out the hybrid, the display and the loudspeaker amplifier with the front
  supply, and the accessory port (`not_fitted()` and `dnp=True` in design.py): 248 of the 392 parts in the BOM.
- New on 8 December (Würth sent IQD's datasheets of its three 25 MHz TCXOs; all eight proposals approved and built
  in):
  1. **Datasheets** in [hardware/datasheets/](hardware/datasheets/), with a README; the makers had not published
     them yet. © IQD, so the README's licence section has a line that they are not covered by the repository's
     licences. 830410002401 (IQXT-601, 2.5 × 2.0 mm, from stock, not used: no footprint), 830410004801 (IQXT-602,
     X301) and 830410011101 (IQXT-604, X302). The same data in all three: 2 mA max. (not ≤ 2.5 mA), phase noise
     as maximum values (Next, item 4), MSL 3, 3 and 1.
  2. **X302 → Würth 830410011101** (IQD IQXT-604, LFTCXO100111), second source CTS 525L25010ITR (±1.0 ppm, pin 1
     may float). The TAITIEN VCTCXO stays a build option with R306/R309 (BUILD-OPTIONS.md). The footprint stays:
     the terminals of the 604 (0.60 × 0.80 mm at ±1.20/±0.75 mm) lie within its pads (1.3 × 1.1 mm at
     ±1.05/±0.825 mm). The X301 footprint was drawn from the same revision of the 602 datasheet (model revision 4).
  3. **C304 → 100 nF** (Würth 885012207098, in the 100n line of the BOM): Figure 14 of the Si5351 datasheet
     (rev. 1.3, p. 23) drives XA with 1 Vpp at 25/27 MHz through 0.1 µF, XB floating; Würth advised the same.
     The 0 Ω series resistor Würth suggested is R307.
  4. **Samples requested** by the owner (8 December): two each of 830410004801 and 830410011101. Both wait for
     stock; for now they come only through IQD, at Würth from 2027. Typical phase-noise values or a measured plot
     at 25 MHz and 3.3 V requested as well.
  - **Procurement list** [hardware/PROCUREMENT.md](hardware/osw-25w/PROCUREMENT.md) (the owner's wish, 8 December): the
    Würth samples of December with the need of the first build and of the full board (they cover both), the
    critical parts not bought yet, and the Würth parts not sampled yet (mostly resistors and capacitors). The owner
    orders everything for the full board at once, so the list counts both. New from the owner:
    the Epson TG2016SMN 25.0000M-MCGNNM0 is scarce too (Mouser expects 1000 at the end of December), so X302
    takes the CTS meanwhile; Reichelt lists the G6K relays. Aratas is Omron's component business since July
    2026 (the same G6K part numbers). The IQXT-601 (830410002401, in stock) would fit X302 in an emergency:
    its L-shaped corner terminals (about x 0.73–1.28, y 0.33–1.03 mm) lie within the pads.
  - **First build reduced** (the owner noticed the accessory port; all five proposals approved, 8 December): 78
    more parts DNP, the first tests do not need them. 1. Accessory port: J902, Q902, C911, D905, J903, U901,
    R912–R916, C912–C915, D904, F901 (the nets reach only the two jacks; ACC_READY only R912). 2. Loudspeaker
    amplifier U1002, R1018–R1021, C1017–C1020 (+5VF is off anyway). 3. Display parts J1005, Q1001, R1022–R1024,
    R1027, C1021–C1023 and R209–R211 (+3V3F is off; without R209–R211 the long display lines hang off the Pico).
    4. Front rail capacitors and test points C118–C123, TP106, TP107. 5. The hybrid sheet (U601–U605, R601–R611,
    C601–C612, TP601, TP602) and R302, TP302: the PA takes CLK2 (TX_SRC low, R206); R804 holds DRV_IN low, the
    open input of U801 is a switch terminal. Fit the hybrid if the Si5351 quick test or the first board shows that
    the Si5351 cannot carry the phase well enough (BUILD-OPTIONS.md, order item 6). Group titles say "(not fitted)",
    the notes say what comes with what. Regenerated with `--force` (the KiCad files were untouched): no footprint
    moved, 144 DNP in all, ERC clean, DRC without errors, parity clean, check.py 0 mismatches; 3D images and floor
    plan new. The README shows the fully fitted board at the top and the first build in "The PCB" (the owner's
    wish). Docs: BUILD-OPTIONS.md (first build, front supply, display, audio, RF options, order), PROCUREMENT.md
    (columns First build and Full board), README, hardware/README.md, LAYOUT.md, docs/01 and docs/de/01. The
    blog's "Update vom 08.12.2026" got a paragraph and the new image of the first build (blog commit 354505c).
  - **Antenna tuner, concept** (the owner asked whether a tuner like N7DDC's ATU-100 makes sense at 5 W and wanted a
    rough concept in the repo and the blog; the details are my proposals): yes, with this PA in particular, since
    the firmware gives full power only up to SWR 1.3–2.0 and ≈ 1 W above SWR 3; a tuner wins back up to 7 dB. A
    third module in the outline of the radio, at the bottom of the stack (radio, PA25, tuner; each module also alone
    under the radio). L network as in the ATU-100 (7 coils, 7 capacitors, a side relay), rated 25 W, bistable
    two-coil relays (2 × TCA9555, 4 × TBD62083A); tuned by the radio at ≈ 1 W with its own coupler, a PA25 in bypass
    meanwhile, the envelope at zero while the relays switch; no processor and no bridge in the tuner; I²C and +5 V
    from J903, passed on by the PA25. Jack rule for both modules: RF input under J901 (162.5 mm from the left edge),
    output ≈ 25 mm to its right, control under J903. docs/01 §5 is now 5.1 PA25, 5.2 tuner, 5.3 jacks (EN and DE;
    the references to the PA25 say §5.1); README (intro, accessory port, roadmap); blog: "Ein Tuner darunter" in the
    Update vom 08.12.2026, its jump line and a sentence in "Stand und nächste Schritte" (blog commit c33b649).
    Nothing changes on v0.1.
  - **Antenna tuner, computed** (the owner: does J903 suffice to power the tuner, the PA25 needs its own supply
    anyway; calculations for everything, with figures and tables, in the README and the blog). New
    [sim/tuner](sim/tuner/README.md), `tuner.py`, ≈ 3 min. Results: the ATU-100's values step by ≈ 2.2 instead of 2
    and leave holes; **binary steps** (9 coils 0.035–8.96 µH, 9 capacitors 5–1280 pF, 19 relays) cover 100/100/99.7/
    94.5 % of the SWR-10 disk (80/40/20/10 m) against 97/98/97/88 %, and end-fed wires of 2–4 kΩ on every band. At
    25 W: up to 2.4 A per relay (both contacts in parallel), 177 V peak inside SWR 10, 341 V at 2.5 kΩ, loss
    ≤ 0.8 dB. Benefit: +2–3 dB at SWR 2, +4–5 dB at SWR 3, > 6 dB above (from sim/pa/results/thermal_raw.json).
    **J903 suffices:** one coil at a time, 20–40 mA for 10 ms, ≤ 30 mA averaged over a ≈ 3 s tune, F901 holds
    70 mA at 50 °C; monostable relays would need 0.53 A. **Approved by the owner on 8 December:** binary steps;
    the TE IM42CGR (one coil, 4.5 V on 5 V, two push-pull outputs per relay, both contacts in parallel), the
    Panasonic TQ2-L2 on TBD62083A as the fallback; the PA25 feeds the tuner's 5 V; a CLAUDE.md line for sim/tuner.
    The earlier "two coils as in the ATU-10" was wrong, the IM has one coil. Docs: docs/01 §4.11, §5.1, §5.2,
    §5.3 (EN and DE), README (decision table, section "Antenna tuner (concept)", layout, run, roadmap); blog: section
    "Nachgerechnet" in the Update vom 08.12.2026 with three diagrams.
  - **Mounting holes H5 and H6** (the owner: a hole in the middle like the corner holes, at the same place on the
    radio and all modules, so the board does not bend when the encoder or a button is pressed and the stack stands
    on standoffs; then the sixth hole approved): H5 at x 112.5 mm, y 50 mm, in the free field between the
    synthesizer and the relay driver, 9 mm from every courtyard (the exact centre, 112.5/60, holds L702); H6 at
    x 135.5 mm, y 116 mm, in front of the encoder, 0.55 mm from the courtyard of SW1001. Both M3 on GND, no part
    moved. New [sim/mech/plate.py](sim/mech/README.md) (Kirchhoff plate, FR4 1.6 mm, ACM elements, banded Cholesky
    in numpy, about 20 s; checked against the Navier series within 0.1 %, mesh-independent within 1 %): 10 N on the
    encoder bend the board by 1.2–3.0 mm on the corner holes (clamped over the standoff face to pinned), 0.52–1.0 mm
    with H5, 0.007–0.04 mm with H5 and H6; 5 N on a button 0.4–1.3, 0.23–0.52 and 0.015–0.11 mm. The standoffs go
    down as columns to the floor of the case. Regenerated without `--force`: ERC clean, DRC without errors (350
    silkscreen warnings, two more: the labels of SW1001 and H6 on each other's pads; 499 unconnected items), parity
    clean, check.py 0 mismatches, 404 footprints; on the front sheet only the two holes, their GND symbols and wires
    are new, the other sheets renumber their #PWR symbols. PDF, floor plan and 3D images new, the BOM unchanged.
    Docs: docs/01 §4.8, §5.1, §5.3 (EN and DE), hardware/LAYOUT.md, README, CLAUDE.md; blog update.
  - **First edit in KiCad** (9 December): the owner placed the reference designators by hand and set them to
    0.8 mm high, 0.15 mm stroke (the board's minimum; JLCPCB recommends ≥ 1 mm and ≥ 0.153 mm, smaller prints but
    may get hard to read). No footprint moved, parity clean; silkscreen warnings from 350 to 43 (21 overlaps, 2 on
    copper, 20 at the edge), to be cleaned up during routing. CLAUDE.md: the KiCad files are the source, no
    `--force` (reversed on 10 December, next item). A short git guide for the owner lies on his desktop (commit,
    push, pull, working from another PC).
  - **The scripts are the source again** (10 December, the owner's decision; all four proposals approved):
    1. CLAUDE.md, hardware/README.md and LAYOUT.md: changes go into design.py, sheets.py and board.py and are
       regenerated; the KiCad files become the source once fine placement and routing begin.
    2. board.py keeps the designators placed in KiCad: `designators.json` holds each one that differs from the
       default, relative to its footprint (the 376 of 9 December; U201 and J903 also turned), and every footprint
       gets the owner's text sizes (designators 0.8 mm high, 0.5 mm wide, 0.15 mm stroke; values 0.5 mm, 0.1 mm;
       `${REFERENCE}` on F.Fab like the designators). Regenerated (once with `--force`, because generated.json had
       no layout stamp yet): the board equals the one of 9 December in every footprint, text, zone and drawing
       (compared item by item, 3434 texts), DRC as before (no errors, 43 silkscreen warnings, 499 unconnected
       items), parity clean, check.py 0 mismatches; the schematic came out unchanged.
    3. Before it rebuilds the board, board.py takes over designators moved in KiCad by itself. Any other edit (a
       footprint, track, via, zone, value, net class or rule) stops it, as before: generated.json keeps stamps of
       the layout without designators and of the rules, besides the file hashes. Tested with simulated KiCad edits.
    4. The scripts run on Windows with the Python of KiCad 10.0.8 (CLAUDE.md). Whether KiCad has the project open
       is told by KiCad's lock files (`~osw.kicad_pro.lck` and the like) instead of `pgrep`; that works in
       the container too, which could not see a KiCad running on the host. kisch.py finds kicad-cli and the KiCad
       libraries next to KiCad's Python, every script reads UTF-8 and writes LF, and the stamps ignore the CRLF of
       a Windows checkout: redraw.py and footprints.py write the same files as under Linux.
  - **Hackaday** (9 December): Jenny List wrote about the project on 8 December ("An SSB Transceiver Using Polar
    Modulation", "perhaps one to watch"); badge and quote at the top of the README. Readers pointed to further prior
    art; the README's Prior art now lists Kahn, Meinzer's HELAPS, Vasić et al., the Polar Explorer and G0UPL's paper,
    and recommends the QMX to anyone who wants a working polar rig today. Reply drafts for the comments were given to
    the owner (licence misunderstanding: hardware CERN-OHL-P, code MIT, documents CC BY).
  - **Blog:** "Stand und nächste Schritte" is the last section of the post since 8 December (the owner's wish, rule
    in the blog's CLAUDE.md; blog commits c9d5a08, f9966e0): new updates go above it, and it is brought up to date
    with each one. A repo link sits under the introduction.
  - The owner's KiCad session of 7 December was a trial and is discarded: the files are back at the GitHub state,
    KiCad's local history `.history/` is deleted and now in .gitignore.
  - Files regenerated without `--force` (redraw.py --lint, board.py): only the fields of C304 and X302 changed, no
    footprint moved. ERC clean, DRC without errors (348 silkscreen warnings, 499 unconnected items), parity clean,
    netlist equal to design.py (234 nets), 402 footprints. PDF and BOM new; the 3D images and the floor plan are
    unchanged.
  - Docs: README (TCXO sentence, licence line), hardware/README.md (BOM, ordering notes, Open point 4, Resolved:
    C304), BUILD-OPTIONS.md (Reference oscillator), docs/01 and docs/de/01 (header note, §1, item 11). The blog
    post got an "Update vom 08.12.2026" at the end and the update line under its introduction (blog commit
    e6b050e).
- New on 7 December (while the owner ordered the parts; all three proposals approved and built in):
  1. **U205 → TBD62083AFWG,EL** (Toshiba): TI discontinued the ULN2803ADWR (PDN 20220914000, no last-time buy);
     its successor ULN2803CDWR is SOIC-20 and keeps the Darlington drop. The TBD62083A has the pins and the
     SOIC-18W package of the ULN2803A; own symbol `TBD62083A` in osw.kicad_sym (a copy of the ULN2803A, made by
     symbols.py). It drops ≈ 0.2 V instead of 0.8–1 V: the G6K-2 coils get ≈ 4.6 V or more instead of ≈ 4.2 V
     (3.8 V at worst) against their 4.0 V must-operate voltage. **R212–R219** (10 kΩ, Würth 560112120004) from
     its inputs to GND: with only the 100 kΩ pull-ups of the TCA9555 the inputs would sit at ≥ 0.66 V at
     power-up, above the 0.6 V below which the TBD62083A is off; now 0.3 V. Measure the coil voltage on the first
     board (hardware/README.md, On the board, item 10).
  2. **U402, U604 → SN74CBT3253CDR** (value SN74CBT3253C; symbol and footprint unchanged): TI lists the
     SN74CBT3253DR as obsolete. 3 instead of 5 Ω, 14 instead of 10 pF at the A port. The owner asked whether the
     capacitance needs handling: in the sim/filters model with an extra shunt C at the detector (50 Ω) the 10 m
     band-pass loses 0.02 dB more at 29.7 MHz (0.08 dB even with the 22 pF of the switch on), nothing on 20 m and
     below; the QSE output (R606/C609) is uncritical. Nothing to compensate. Computed with a scratch script,
     filters.py unchanged.
  3. **Ordering notes** in hardware/README.md (Bill of materials): the Si5351A-B-GTR stays, exactly this part (two
     or three from LCSC, DigiKey or Mouser; the MS5351M only as an emergency fallback); X301 as Epson TG2016SMN
     until Würth sends samples; the relays first (up to 32 weeks); TC4428COA little stock; the plain onsemi
     BS170; the suffixes of 1N5711WS-7-F, LM4871 /NOPB and SJ1-3523N; the PCN of the RCJ-011 checked against the
     footprint. The other lines: upload the CSV to a distributor's BOM tool.
  - Files regenerated without `--force` (the KiCad files still matched generated.json): symbols.py, redraw.py
    --lint, board.py. U205 and R212–R219 are fixed in board.py (the resistors in two columns beside its inputs);
    C802 moved 1.5 mm into the room U205 left, nothing else moved. ERC clean, DRC without errors (348 silkscreen
    warnings, 499 unconnected items), parity clean, netlist equal to design.py (234 nets), 402 footprints. PDF,
    BOM, floor plan and both 3D images new.
  - Docs: README (paragraph of 7 December, 402 parts), hardware/README.md (sheets, switching and coil voltage,
    ordering notes, Open points, Resolved), LAYOUT.md, docs/01 and docs/de/01 (header note, §4.1, §4.2, §4.7).
    The blog post (repository TechnikWeber/TechnikWeber.github.io, not on this machine: clone it, read its
    CLAUDE.md first) got an "Update vom 07.12.2026" at the end and the update line under its introduction (blog
    commit 3f87c46). The owner: new content always as such an update; the post told by date was a one-off.
- New on 6 December:
  - **Critical review of the whole repository** (calculations, concept, gaps, blog): ten findings, all approved by
    the owner. Done:
    1. Calibration level: with R911 = 51 Ω the tap brought −29.7 dBm to the detector at 5 W, up to −24.3 dBm on
       10 m with the K901 leak; the codec's full scale is ≈ −37.6 dBm. R911 → **5.6 Ω**: the tap 79.3 dB below the
       antenna line, the leak 13.8 dB lower as well (R911 sets the impedance at RX_RF). `cal_level()` in
       sim/filters/filters.py, `calibration_level` in its results.json, a new section in sim/filters/README.md.
       Headroom 5.4 (80 m), 4.9 (40 m), 3.4 (20 m) and only 0.8 dB (10 m); the owner then chose 2.7 Ω (below).
    2. Receiver noise figure ≈ 18–20 dB (the 4.7 kΩ inputs of the difference amplifiers dominate): Next, item 7.
    3. U101 while transmitting ≈ 2.0 W (20 m) and ≈ 2.3 W (10 m), receiving ≈ 1.3 W: LAYOUT.md spot 8,
       hardware/README.md (front supply), BUILD-OPTIONS.md, README spot 8, docs/01 §4.10; copper: ≥ 6 cm² (below).
    4. Battery: receiving takes ≈ 0.2 A (≈ 2.4 W at 12 V), not 1–1.5 W. docs/01 §6 and docs/02 §4.9 (EN, DE)
       corrected: 50 Wh give ≈ 21 h receive, ≈ 19 h SSB, ≈ 8–9 h FT8; the docs/02 example linear ≈ 14 h, polar
       ≈ 19 h (was 19 and 29 h). A 3S pack at its nominal 10.8–11.1 V gives only ≈ 3.7–3.9 W at the weakest band
       edge; the full 5 W need ≈ 12.5 V at the input (4S LiFePO4 now recommended, below).
    5. GitHub description now names the four bands and the state.
    6. docs/01 and docs/de/01 refreshed: block diagram of the polar design, synthesizer with the CLK assignment of
       the board and the frequency plan, PCM3060 (TSSOP-28) and the codec clock, transmitter and PA as built,
       Bruene coupler, the 5 V linear regulator, battery numbers, self-test, 74LVC74A in the roadmap.
    7. Codec clock: options A/B/C in docs/01 §4.3; the owner chose B, then B′ (below). My first example in the review
       (147.456 MHz system clock) was wrong: the RP2350's PLL cannot make it from 12 MHz.
    8. R201/R202 → **+3.3VA** (with USB alone they fed the unpowered Si5351 through its input diodes). The I2C1
       pull-ups stay on +3V3: the PCM3060 takes that (below).
    9. Si5351 on 10 m: MultiSynth 6 (integer) for the receive LO above 112.5 MHz, tuning on the PLL; firmware only
       (docs/01 §4.1, Next item 8).
    10. Small things: the A_L comment in sim/bands.py, the parasitics behind the low-pass figures and the whole
        turns (sim/filters/README.md), the BS170 rating (sim/pa/README.md), C704 and the keying output
        (decided, below), D102 against the TC4428 (decided, below).
  - **Blog** rebuilt as one post of 6 December told by date, same title and link (45 figures), with the review as
    its own section.
  - **README** rebuilt in the style of the owner's other repos: link row with the schematic PDF, the BOM and the
    blog post; ordered by approach (why, design, research, quick test, dev board); every figure of the repo in it;
    the blog's diagrams in English in docs/figures/.
  - **Files regenerated** (footprints.py, redraw.py, board.py; without `--force`, the KiCad files still matched
    generated.json): only R201/R202 and R911 changed. ERC clean, DRC without errors (324 silkscreen warnings, 499
    unconnected items), parity clean, netlist equal to design.py (234 nets), PDF and BOM exported. The owner had
    opened the project in KiCad 10; KiCad's additions to osw.kicad_pro (defaults, version 3) are
    committed with it.
- New on 5 December (hardware/README.md, "Front and accessory port"):
  - display header J1005 (1 × 14, pin order of the red SPI TFT modules; SPI0 on GP18/GP19, D/C GP5, backlight
    GP1 through Q1001; R209–R211 33 Ω at the Pico). Pins 10–14 are prepared for the modules with capacitive touch
    (FT6336 on I²C at 0x38): CTP_SCL/CTP_SDA to I2C1 through R1025/R1026 (100 Ω, not fitted), CTP_RST on LCD_RST,
    CTP_INT open (polled), SD_CS held high by R1027. For resistive touch (XPT2046 on SPI): the I²C-SPI bridge
    U1003 (NXP SC18IS606PW, TSSOP-16, at 0x28 on I2C1, SPI at 455 kHz) with C1024, R1028/R1029 (100 Ω to pins 10
    and 12) and R1030 (INT pull-up), all not fitted, and the 3-pad solder jumper JP1001 (as delivered 1–2: pin 11
    on LCD_RST; 2–3: T_CS from CS0). MISO of U1003 on pin 13, T_IRQ (pin 14) unused, the touch is polled. No GPIO
    needed, no second port expander. Never R1025/R1026 together with R1028/R1029;
  - build options: [hardware/BUILD-OPTIONS.md](hardware/osw-25w/BUILD-OPTIONS.md) says per use case what to fit and which
    solder jumper to set (first build, supply, front supply, display and touch, reference, bands, audio, RF
    options, never together, a sensible order);
  - loudspeaker amplifier U1002 (LM4871, class AB, BTL, ≈ 0.6 W into 8 Ω), fed through the break contact of the
    headphone jack J1004; terminal J1006 DNP;
  - internal electret MK1001 on the break contact of the microphone jack J1002 (SJ1-3524N), DNP;
  - front rails +5VF and +3V3F: U105 (L78M05) and U106 (AP7361C) DNP, JP102 open. On the first board the display
    and the loudspeaker are therefore dead; for them fit U106 and close JP102 (or fit U105 instead of JP102);
  - accessory port at the rear edge: RCA jack J902 (keying, BSS138 open drain, TVS D905, ≤ 24 V / 0.2 A) and the 4-pin
    WR-TBL J903 (GND, SDA, SCL, +5 V) behind the TCA4307 U901, TVS D904, polyfuse F901 (≤ 50 mA);
  - TX_SRC, TR and ENC_SW moved to U203 P15–P17; R206/R207 10 kΩ against its 100 kΩ pull-ups. Every Pico GPIO
    is now in use;
  - part numbers: Würth first, the standard part as Manufacturer 2/MPN 2. Every other part names a standard part,
    except the generic resistors and capacitors without a Würth part (62 parts), which carry no MPN;
  - TCXO: X301 2.0 × 1.6 mm (Würth 830410004801 = IQD IQXT-602, second source Epson TG2016SMN 25.0000M-MCGNNM0),
    X302 3.2 × 2.5 mm DNP on the same nets (TAITIEN TXEAADSANF-25.000000, second CTS 525L25010ITR), R309 8.2 kΩ
    DNP from TCXO_P1 to GND (generic: no Würth 8.2 kΩ in 0805 found, only 0603 and 0402). X302 sits right below
    X301, C303 left between their VDD pads, R307 right between their outputs (fixed in board.py). The TCXO output
    is a passive pin (symbols.py), so the shared output is no ERC error.
- Review of everything critical for operation (5 December, evening; all three findings approved by the owner and
  built in, hardware/README.md "Resolved"):
  1. U701 TC4427 → **TC4428** (channel A inverts, same pins), R701/R702 → **4.7 kΩ to GND**, net ENV_PWM_HN →
     **ENV_PWM_H** (GP14 high = P-FET on). Before, R701 pulled the P-FET input up against the RP2350's reset
     pull-down (1.1–1.5 V, between the thresholds; +3V3 also comes after +VIN): the P-FET could switch on at
     power-up and in BOOTSEL, and V_ENV would ring up to ≈ 29 V unloaded (U702 INA180: 26 V max.). 4.7 kΩ also
     cover RP2350 erratum E9 (input leakage ≤ 120 µA, Raspberry Pi recommends ≤ 8.2 kΩ).
  2. **D701** (SS34, VENV_F → +VIN): clamps the filter when the load drops away while transmitting (reset,
     watchdog, flashing): ≈ 14 V instead of ≈ 29 V (own Euler model of the filter, winding resistances
     estimated). C704, C705, C804 now **50 V** in their values.
  3. **R804** 10 kΩ DRV_IN → GND: the 74ACT244 inputs never float while CLK2 is off.
  Checked and fine: every IC pin against its net (TLV3501, INA180 and TC4428 against their datasheets), the
  74ACT244 with two buffers per gate, the Johnson counters (0/90/180/270°), K901 in RX and TX, the band and PA
  network relays, the reset states (TR, TX_SRC low, relays off, QSE off, PA_EN_N ≈ 2.8 V = off), the I²C
  addresses, the diode orientations and the levels between the supply domains. Firmware rules from the review:
  Next, item 8.
- New generator pieces: `symbols.py` (LM4871, TCA4307, +5VF, +3V3F in osw.kicad_sym), footprints and simple 3D
  models of the RCA jack, the 4-pin terminal and the 2.0 × 1.6 mm TCXO (`footprints.py`, `parts3d.py`).
- PCB 225 × 120 mm, 394 footprints, placed, **not routed**. ERC clean, DRC without errors (329 silkscreen
  warnings, 499 unconnected items), parity clean, netlist equal to design.py (234 nets). Limiter 142 mm from the
  PA. The placer put D701 next to C705/R703 and R804 next to U801; fine placement is the owner's.
- README, hardware/README.md, BUILD-OPTIONS.md, LAYOUT.md, docs/01 and docs/de/01 and the blog post (6 December)
  describe this state.

## Decided by the owner on 6 December

From the review of 6 December; built in the same evening.

1. **R911 = 2.7 Ω** (instead of 5.6 Ω): the tap 85.2 dB below the antenna line, −49.0 to −44.3 dBm at the detector at
   5 W, 6.7 dB (10 m) to 11.4 dB (80 m) below the codec's full scale, still ≈ 70 dB above the noise in 2.4 kHz.
   Recorded in sim/filters/README.md (level plan), hardware/README.md (Resolved) and the note on the RF out sheet.
   The alternative from the review, less I/Q gain on 10 m while transmitting, would have needed a gain switch.
2. **Codec clock B:** SCKI 24 MHz, the PCM3060 at 256 fs = 93.75 kS/s (the ADC is specified to 96 kHz); where the
   24 MHz come from: item 8. A 150 MHz ÷ 7 (83.7 kS/s) and C 25 MHz (97.66 kS/s, out of specification) are off the
   table.
3. **U101 copper ≥ 6 cm²:** F.Cu leaves about 1–1.5 cm² around the tab with the present placement, the rest goes on
   B.Cu below U101 as an unbroken ground area joined by vias (LAYOUT.md spot 8, the note on the power sheet).
4. **Battery:** 4S LiFePO4 is the recommended pack (docs/01 §6, EN and DE): full 5 W over its ≈ 13 V plateau. Ideas
   for less receive current, for v0.2: latching relays, a switching pre-regulator ahead of the linear ones.
5. **D102 = SMBJ16A**, Würth 824520161 (second source Littelfuse SMBJ16A): conducts from 17.8–19.7 V instead of
   20.0–22.1 V, below the 22 V of U701 (TC4428) and the ±20 V gate limit of Q701. Unidirectional: D101 already blocks
   a reversed supply, and a bidirectional 16 V part from Würth in SMB was not found.
6. **C704 in 2220** (Capacitor_SMD:C_2220_5750Metric, "330n C0G 50V", generic): 330 nF C0G 50 V is not to be had
   in 1812; the owner found KEMET C2220C334J5GACTU at Mouser (no Würth C0G of this size found). Its 3D model is in
   kicad-3dmodels, the unused 1812 model is gone. The owner's note: a rather special part for a generic one, kept
   because the alternatives only have drawbacks (several C0G in parallel, a large film capacitor, X7R).
7. **D905 at J902:** SMAJ24A, Würth 824500241 (second source Littelfuse SMAJ24A), from TX_OUT to GND right under the
   RCA jack (fixed in board.py: cathode pad under the centre pin, anode towards the left ground pin). It conducts
   from 26.7–29.5 V and clamps at ≤ 38.9 V even at 10.3 A, below the 50 V of Q902. The keying output takes up to
   24 V and 0.2 A; the advice that the external PA's relay should have a flyback diode stays.
8. **Codec clock B′** (instead of the 144 MHz of B): SCKI 24 MHz from the USB PLL ÷ 2 on GPIO21 (GPOUT0). The system
   clock stays at 150 MHz and the envelope PWM at 195 steps; the ADC of the PCM3060 is the I²S master (256 fs), the
   DAC runs as slave on the same BCK and LRCK. The price: the codec's frames and the PWM are locked in frequency but
   in a phase that is new after every start, which the firmware measures for the hybrid (Next item 8). Checked
   with the simulation: at 93.75 kS/s the hybrid is practically as good as at 96 kS/s (S4 −51.0 instead of −51.4 dBc, S4b
   −43.7 instead of −43.9 dBc; docs/02 §4.7).
9. **PA25: 25 W, stacked under the radio** (decided in the evening, after the owner asked whether a PA could sit
   under the radio): the PA25 board gets the outline of the dev board (225 × 120 mm, mounting holes H1–H7) and sits
   under the radio on standoffs of ≈ 25–30 mm, or goes into its own case. RF over a short BNC cable from J901 to the
   PA's input jack below it; control over the accessory port (J902, J903); the PA board is the power entry and feeds
   the radio through J102 (F101 holds 1.5 A); the heat sink at the rear; the PA's output stage and low-pass under
   the right rear, ≈ 15 cm from the limiter SH601 (≈ 70 dB isolation at 25 W). Precedent: Elecraft's KPA100 for the
   K2. **100 W set aside** as too complex (15–20 A, ≈ 3 Ω load line, fan, ≈ 76 dB for the limiter, roughly
   100–150 € instead of 25–40 €). Nothing changes on v0.1. Recorded in docs/01 §5 (EN and DE), the README and the
   blog. Proposed the same evening and **still open**, for the PA25 design in phase 2b: drive it with the full 5 W
   through its input attenuator (the gate drive feedthrough of the class E stage is fixed, so 1–2 W from the radio
   would raise it by 4–7 dB relative to the signal); a sample output of its coupler, so the self-calibration can
   later include the PA; a stacking header (TR, I²C, 5 V, GND) next to J902/J903 on v0.2.

Settled without a change: the BS170 (Mouser 512-BS170 is onsemi's part, 830 mW); the I2C1 pull-ups with USB alone
(the control inputs of the PCM3060 are rated to 6.5 V whatever its supply; hardware/README.md, Resolved).
Regenerated twice without `--force` (first D102 and R911, then C704, D905 and the codec note): ERC clean, DRC
without errors (329 silkscreen warnings, 499 unconnected items), parity clean, netlist equal to design.py (234 nets),
PDF, BOM and both 3D images new. The larger C704 no longer fits its old place with the placer's 0.8 mm, so the
placer put it right of L701 (its ENV1 pad now closer to L701); with D905 under the jack, 29 small parts moved in
all (envelope stage, R916 next to F901, a few receiver parts near the jack). No fixed part moved; fine placement
is the owner's.

## Decided by the owner on 5 December

- Display header 1 × 14 in the pin order of the red lcdwiki modules.
- R206/R207 10 kΩ.
- Front supply: JP102 from +5V (or the buck); U105 and U106 DNP for the first test.
- Accessory port: RCA for keying, 4-pin WR-TBL with I²C behind a TCA4307, ESD protection and +5 V through a
  polyfuse, at the rear edge.
- Internal electret (DNP) on the switching contact of an SJ1-3524N.
- Part numbers: Würth = Manufacturer/MPN with the standard part as Manufacturer 2/MPN 2; other parts carry the
  standard part as Manufacturer/MPN. Generic resistors and capacitors without a Würth part carry no MPN (the parts
  rule in CLAUDE.md stays): they are chosen when ordering, from LCSC for an assembly at JLCPCB, or for the first
  board from the owner's stock.
- Touch: the display header is prepared for the modules with capacitive touch on I²C (the owner found a 2.8″ one).
  Then also for resistive touch: the capacitive modules are hard to get and some want 5 V, the resistive ones
  are generic. The owner chose the I²C-SPI bridge (not fitted) over a second port expander, and asked for a table
  of the build options in the repo, explained briefly in the blog.
- TCXO: X301 in 2.0 × 1.6 mm with Würth 830410004801 (IQD IQXT-602) first and the Epson TG2016SMN second; the
  3.2 × 2.5 mm footprint stays as X302 (not fitted) for TAITIEN, CTS or a later IQXT-604; R309 8.2 kΩ (not
  fitted) at pin 1. The IQXT-604 has no part number yet (8 December: it has, Würth 830410011101, now X302).
  Candidates and data: Next, item 4.
- C101 (220 µF 25 V at the input): Würth 865060453007 (WCAP-ASLL, the series of C1011, 8.0 × 10.5 mm, 550 mA
  ripple, 5000 h at 105 °C), second source Panasonic EEE-FK1E221P. Würth's land pattern lies within
  CP_Elec_8x10, so the footprint stays.
- Encoder: a shaft extension, or a printed case lowered at the encoder. Fine as it is. (11 December: a shaft
  extension with a knob under a flat front plate.)
- Schematic review by an expert: later, before or after the routing (the owner decides).
- Review findings 1–3 (envelope stage at power-up, clamp D701, R804): all approved and built in (evening).
- Pico 2 without W stays the standard. Remote operation goes over USB (audio + CAT) and a computer at the radio,
  e.g. a Raspberry Pi. A Pico 2 W stays an experiment: the rule area `PICO_W_ANTENNA` (board.py) keeps copper and
  parts out beyond its antenna end, the Pico footprint keeps copper out under the antenna. C204, U203 and R1012
  moved out of that area (evening).
- Order of work: first the Si5351 quick test on the breadboard (it needs no board), then fine placement and
  routing. The quick test may change R201/R202 or the weighting of polar against hybrid, hardly the layout.
  Since 8 December it also decides whether the first board gets the hybrid, which it leaves out for now.

## The list Next up to 27 December 2026

Its nine items, cited as "Next, item 8" and so on. What is still open of them is in [NEXT.md](NEXT.md).

1. **Done (6 December):** the owner decided C704, J902 and the source of the codec clock; all three are built in
   (above).
2. **Done (15 December):** the board is placed, routed and reviewed by hand (above); what follows is the plan as
   it stood. **The owner places and routes the board** in KiCad, in the floor plan of 10 December (OSW v0.2).
   LAYOUT.md has a quick guide track by track since 6 December, with the parts to move together first, then the
   order, the nine critical spots and the notes on the display lines, the loudspeaker and the accessory port;
   `tools/schgen/layoutcheck.py` checks the critical ways against their targets. The schematic changes of the
   review are in (R911, D102, C704, D905). Until then the scripts are the source (designators placed in KiCad
   stay); once the owner starts fine placement and routing, the KiCad files are, and gen.py, redraw.py or board.py
   never run with `--force` again (they refuse without it). Keep the tracks GP18/GP19 → Si5351 short. Then I
   review the routed board: DRC, parity, the critical spots, the drain copper (≤ 40 mm²), the coupling around the
   low-pass bank, the display lines, D701 (short way from C705 to C703).
3. **Schematic review** by an expert; still open (v0.3 is placed; my own review of 22 December 2026 is at the top).
4. **TCXO phase noise:** IQD gives maximum values only (−135 dBc/Hz at 1 kHz); typical values or a measured plot
   at 25 MHz and 3.3 V are requested from Würth (8 December). If the part is clearly worse, another 3.2 × 2.5 mm TCXO
   fits the same pads (since v0.2 X301 is 3.2 × 2.5 mm only; the 2.0 × 1.6 mm Epson TG2016SMN no longer fits). What
   too much noise would cost (the owner's question of 10 December): at the maximum of −135 dBc/Hz at 1 kHz the
   reciprocal mixing dynamic range is ≈ 101 dB in 2.4 kHz, so a signal of S9+40 dB 1 kHz away adds ≈ −134 dBm,
   below the band noise (≈ −97 dBm on 40 m, −118 to −120 dBm on a quiet 10 m band); the transmitter is not
   affected. No great consequences. **The candidates
   (5 December, for reference):** wanted 25 MHz, clipped sine, ±0.5 ppm, 3.3 V.
   - **Compared on 8 December** (the owner asked whether the IQD part loses against the others), from the
     datasheets. Stability over temperature ±0.5 ppm like the Epson and the TAITIEN, the CTS ±1.0 ppm. After
     reflow ±1.5 ppm like the Epson (TAITIEN, CTS ±2 ppm). Supply and load ±0.1 ppm like the Epson (TAITIEN, CTS
     ±0.2 ppm). Ageing ±1 ppm in the first year like TAITIEN and CTS, the Epson ±0.5 ppm (on 10 m 29 against
     14 Hz, taken out by the calibration). Pin 1 N/C, no extra parts (the TAITIEN needs R306/R309). Phase noise
     at 25 MHz (the others scaled by 20·log): IQD at most −111/−135/−145 dBc/Hz at 100 Hz/1 kHz/10 kHz; typical
     values CTS −114/−136/−151, TAITIEN −113/−133/−146, Epson −120/−142/−157. IQD's limit lies within 3 dB of the
     typical values of CTS and TAITIEN at 100 Hz and 1 kHz (at 10 kHz the CTS is typically 6 dB lower); only the
     Epson is clearly better, by 7 dB at 1 kHz and 12 dB at 10 kHz. IQD's typical values
     are not known, hence the request. The Si5351 datasheet gives no phase noise, only jitter: whether a few dB at
     the TCXO matter against the Si5351's own noise, only a measurement shows. The one clear drawback today: no
     stock yet.
   - **Decided by the owner (5 December):** X301 in 2.0 × 1.6 mm (own footprint after IQD's land pattern) with
     Würth 830410004801 (IQXT-602) first and the Epson TG2016SMN second. The present 3.2 × 2.5 mm footprint stays
     as X302, not fitted, on the same nets, for TAITIEN, CTS or a later IQXT-604; R309 (8.2 kΩ, not fitted) from
     TCXO_P1 to GND. Only one of X301 and X302 is fitted; C303 sits between them. Since 8 December X302 is Würth
     830410011101 (IQXT-604), second source CTS 525L25010ITR.
   - **IQD and Würth:** IQD Frequency Products (UK) is the oscillator maker of the Würth Elektronik eiSos group.
     The IQXT-601 (2.5 × 2.0 mm), -602 (2.0 × 1.6 mm) and -604 (3.2 × 2.5 mm) are IQD parts with IQD datasheets
     and the same electrical data; Würth sells the 601 and the 602 under its own order numbers (press release of
     9 November 2026). IQD orders by part numbers per variant, LFTCXO and six digits (the Würth numbers of the
     601, 830410002001/2401/2501, are LFTCXO100020/24/25). IQD announced the 604 on 25 September 2026; on
     8 December Würth sent its datasheet as 830410011101 (LFTCXO100111). The 602 and the 604 wait for stock, for
     now only through IQD, at Würth from 2027; the 601 (830410002401) is in stock.
   - **Data of the IQXT-60x** (datasheets): 10–55 MHz, ±1.5 ppm after two reflows, ±0.5 ppm over −40…+85 °C,
     ±0.1 ppm for ±5 % supply and for ±10 % load, ±1 ppm ageing in the first year, clipped sine 0.8–1.2 Vpp into
     10 kΩ // 10 pF, 1.71–3.63 V, 2 mA max., 2 ms start-up, pin 1 not connected. Phase noise as maximum values:
     −45, −80, −111, −135 and −145 dBc/Hz at 1 Hz, 10 Hz, 100 Hz, 1 kHz and 10 kHz, −152 and −154 dBc/Hz at
     100 kHz and 1 MHz (the 604: −153 and −153). MSL 3 (601, 602), MSL 1 (604). The datasheets are in
     hardware/datasheets/.
   - **Würth 830410004801**, the IQXT-602 at 25.0 MHz (LFTCXO100048). No distributor stock yet: samples
     requested (8 December). Land pattern: pads 0.63 × 0.83 mm,
     1.20 mm apart across and 0.40 mm apart along (centres ±0.915/±0.615 mm); package 2.05 × 1.65 mm.
   - **Epson TG2016SMN**, 2.0 × 1.6 mm, the same pins (1 N.C., keep open or on GND; 2 GND; 3 OUT; 4 VCC) and the
     same gaps between the terminals (1.2 and 0.4 mm): it fits IQD's land pattern, and the IQXT-602 fits
     Epson's (pads 0.60 × 0.75 mm at 1.65 × 1.13 mm pitch). 10–55 MHz, ±0.5 ppm over −40…+85 °C, ±1.5 ppm after
     reflow, ±0.1 ppm for supply and load, ±0.5 ppm ageing in the first year (24–40 MHz). Typical phase noise at
     26 MHz −120, −142, −157 and −161 dBc/Hz at 100 Hz, 1 kHz, 10 kHz and 100 kHz: the lowest of all
     candidates, about 7 dB below TAITIEN and CTS at 1 kHz. 25 MHz at 2.8–3.63 V (suffix MCGNNM): Epson
     X1G005441031325; LCSC C20340789 (TG2016SMN 25.0000M-MCGNNM0), Farnell X1G0054410313, DigiKey and Mouser
     (suffixes MCGNNM0, -3, -B). Stock not checked.
   - **IQXT-604** = Würth 830410011101, 3.2 × 2.5 × 0.9 mm, pins as the 602, on X302 since 8 December. Its
     terminals (0.60 × 0.80 mm at ±1.20/±0.75 mm) lie inside our pads (Abracon ASE, 1.3 × 1.1 mm at
     ±1.05/±0.825 mm; IQD recommends 0.95 × 1.15 mm at ±1.275/±0.825 mm). Samples requested (above).
   - **TAITIEN TXEAADSANF-25.000000** (LCSC C7371779, out of stock there on 5 December; DigiKey had stock):
     3.2 × 2.5 mm, clipped sine ≥ 0.8 Vpp, 2.8–3.3 V, ≤ 1.5 mA, ±0.5 ppm over −30…+85 °C, ±2 ppm one hour after
     reflow, ±0.2 ppm for supply and load, ±1 ppm ageing in the first year, phase noise at 19.2 MHz −115, −135
     and −148 dBc/Hz at 100 Hz, 1 kHz and 10 kHz; pins 1 Vcon, 2 GND, 3 out, 4 VDD (TAITIEN XO-0076). By
     TAITIEN's numbering guide (XO-0131) the fourth letter A means ±5 ppm pulling: it is a VCTCXO, and pin 1 must
     sit at ≈ 1.5 V (control range 0.5–2.5 V, input ≥ 500 kΩ), from R306 and R309. The TCXO version without
     Vcon (fourth letter T) was not found at ±0.5 ppm; TXETCLSANF-25.000000 is ±2 ppm.
   - **CTS model 525,** 3.2 × 2.5 mm, clipped sine, pins 1 GND (TCXO; may stay open) or VC, 2 GND, 3 output,
     4 VCC. 525L25010ITR = 3.3 V, 25 MHz, ±1.0 ppm over −40…+85 °C, TCXO: in stock at DigiKey (687 in the UK,
     5 December). The ±0.5 ppm code (525L25005ITR) is in the ordering scheme but was not found in stock; the
     25005 parts at LCSC are 1.8 V or 2.8 V types. Datasheet: ±2 ppm after two reflows, ±0.2 ppm for supply and
     load, ±1 ppm ageing; typical phase noise at 26 MHz −113.5, −135.5 and −151 dBc/Hz at 100 Hz, 1 kHz and
     10 kHz.
   - **Fox (Abracon) FT3MN:** 3.2 × 2.5 mm, clipped sine, ±0.5 ppm possible (FT3MNBUM25.0: 3.3 V, −40…+85 °C),
     pins 1 and 2 GND; phase noise at 10 MHz −121/−134/−146 dBc/Hz at 100 Hz/1 kHz/10 kHz. Not found in stock.
   - **IQD IQXT-220:** 3.2 × 2.5 mm, clipped sine, 10–40 MHz, 3.3 V, ±0.28–1 ppm. Fits the footprint, but the
     distributors only list 40 MHz (LFTCXO075801); a 25 MHz part number was not found.
   - **Pin 1 differs:** not connected (IQD, Epson), control voltage (TAITIEN VCTCXO, ≈ 1.5 V), GND or open (CTS,
     Fox), enable (CMOS types such as the ECS-TXO-3225). With R306 to TCXO_VDD and R309 to GND at TCXO_P1, both
     not fitted, the footprints take all of them: IQD, Epson, CTS and Fox neither; TAITIEN R306 = 10 kΩ and
     R309 = 8.2 kΩ (1.49 V); enable types R306 only.
   - Also seen, 3.2 × 2.5 mm: Jauch O 25,0-JT33-B-K-3,3-LF (clipped sine, ±2 ppm), ECS-TXO-3225 (CMOS,
     ±2.5 ppm: then R307 = 680 Ω, R308 = 330 Ω).
5. **Check before ordering:** the ordering notes of 7 December (hardware/README.md, Bill of materials); the second
   sources of Würth capacitors that were built from the makers' codes
   (CL21B334KBFNNNE, GRM3195C2A221JA01D, GRM3195C2A331JA01D); the footprints drawn from datasheets at 1:1,
   and the box header J903 on KiCad's footprint (the RCA jack is gone since 14 December). On v0.3 the EPC2052 and
   the LMG1020 come from one maker each and need reflow; the BS170 of v0.2, whose limits assumed onsemi's 830 mW,
   are gone.
6. **Winding guide** for all toroids (wire, turns, mounting with neutral-cure silicone), promised before the
   first build. On v0.2 whole turns with the nominal A_L landed between −4.5 % and +6.8 % of the design values;
   v0.3 winds the low-pass on T68 (on 10 m 9 turns for both 0.34 and 0.38 µH), the series inductors of the networks
   on T106 and the RF chokes on T68-2: give the turns per coil and how far spreading or compressing them trims the
   inductance.
7. **Receiver noise figure**, computed on 27 December 2026 ([sim/qsd](sim/qsd/README.md)): 23.6–27.1 dB at the antenna
   from 80 to 10 m with the 4.7 kΩ of the first design (the ≈ 20 dB written here before were too low), 13.7–16.9 dB
   with the 470 Ω on the board since that day (item 1, z20). On 10 m at a quiet rural site that costs 8.5 dB or 1.9 dB
   of sensitivity. Measure it on the first board; if 10 m needs more, an instrumentation-amplifier input as planned
   in docs/00 (9–12 dB) or a preamplifier for 10 m.
8. **Firmware** (requirements; compared with the code on 27 December 2026: implemented, except counting CLK_MON, muting
   the receiver at a band change (it only waits for the PLL's lock) and the accessory port's format. Two are done
   differently: the limits are those of sim/pa for each board instead of E3a and E3b, and the touch works while
   transmitting too, since the screens stop a transmission with it):
   - limits E3a and E3b (below) with the self-calibration;
   - Si5351 frequency plan (review of 6 December, docs/01 §4.1): CLK0 (receive LO, 4·f) with an even integer
     MultiSynth on every band, on 10 m MultiSynth 6 at a PLL of 672–712.8 MHz, tuned through PLL A; CLK2 (polar
     carrier) on PLL B (CLK1 is unused since v0.2). A band change sets the MultiSynth and resets the PLL: mute the
     receiver for that moment;
   - Si5351 status (20 December): at start-up give both PLLs a valid divider, also while only one is in use, then
     write 0 to register 1. From then on its latched bits (SYS_INIT, LOL_A, LOL_B) report real faults. An unlocked
     PLL B alone makes SYS_INIT pulse every ≈ 10 ms;
   - codec clock (B′, decided): GPOUT0 on GPIO21 from the USB PLL ÷ 2 = 24 MHz, started before the codec leaves
     reset; the system clock stays at 150 MHz. ADC as I²S master at 256 fs (register 72, M/S1 = 100), DAC as slave
     (register 67, default); the PIO reads BCK and LRCK, writes DIN and reads DOUT. USB audio at 48 kHz needs a
     fixed resampler 93.75 → 48 kHz (64/125);
   - self-calibration at 25 W (v0.3, R911 = 1.2 Ω): the ADC sees the tap 15 dB (10 m) to 18 dB (80 m) below full
     scale (sim/qsd), 7 dB lower at 5 W; still watch the level and lower the drive if it clips (v0.2 at 5 W with
     R911 = 2.7 Ω: the same within 0.6 dB);
   - transmit order (v0.3, design.py sheet PA): on: the relays (BANDxx, PANxx, TR), wait ≥ 5 ms, PA_EN_N low, V_ENV
     only 1.5 ms after it (U804 enables the drive after 0.4–0.8 ms); off: V_ENV to 0, PA_EN_N high only once V_ENV is
     below 0.5 V, the relays 2 ms after that. At a reset or while flashing, U804 keeps the drive running for at least
     0.38 ms while R701/R702 stop the converter and V_ENV falls (sim/pa, firmware limits at 25 W); still never flash
     while transmitting;
   - envelope PWM (v0.3): GP14 high = the high-side Q701 on (UCC27282 HI → HO), GP15 high = the low-side Q702 on
     (LI → LO), neither input inverts; center-aligned with dead time from the PWM, never both high (the UCC27282
     switches both off then). v0.2 had the TC4428, whose channel A inverted for its P-FET;
   - USB only (no 13.8 V): the Pico runs, but the Si5351, the codec, the relays, the PA, the front buck and the
     display have no supply. Read VIN_SENSE first and only then touch the Si5351 bus and I²S. With the ADC as master
     the Pico only reads BCK and LRCK; never make them outputs while the codec has no supply (limited to VDD + 0.3 V).
     I2C1 and SCKI are fine, the PCM3060's control and clock inputs take 6.5 V. Keep the clock of the front buck
     (GP4), the display SPI (GP2, GP3, GP5) and the backlight PWM (GP1) low until the supply is there: they would
     feed the unpowered U107 and display module through their input diodes. U1003 drives its chip select T_CS high
     from reset on, into the touch controller of the unpowered module (review of 22 December 2026, item 2 at the
     top); the firmware can make CS0 a GPIO and drive it low (functions F6h, F7h, F4h);
   - CLK_MON on GP20 is a PWM A pin, and the PWM counter needs a B pin: count it with the PIO (up to ≈ 50 MHz,
     enough for 10 m). It sits next to SI_SCL on GP19, so one PIO program can sample both, as the quick test does
     on GP3/GP4;
   - display over SPI0 on GP2 (SCK) and GP3 (MOSI) (ST7796S on the 4″ module, ILI9488 on the 3.5″; soft reset),
     backlight PWM on GP1 (low = on); the Si5351 bus on GP18/GP19 through the PIO (swapped on 10 December, the
     quick test keeps GP2/GP3);
   - audio: the codec DAC (left channel, VOUTL+) feeds the headphones and, through the break contact of the
     headphone jack, the loudspeaker; full scale gives ≈ 2 Vpp at the buffer and ≈ 0.56 W into 8 Ω;
   - front buck: start the clock on GP4 (PWM, 150 MHz ÷ 70 = 2.1429 MHz, 50 % duty) early after boot, as soon as
     VIN_SENSE shows the supply, and keep it running; without it U107 runs in auto mode at its own ≈ 2.1 MHz, and its
     harmonics wander;
   - PA keying: TR (U203 P16) first, drive only after the external PA has switched, key off after the drive;
   - accessory port: our own I²C format for band data and the tuner (the PA25 is gone since v0.3; the first build
     leaves the port out);
   - U203 has no interrupt line: poll the buttons and the encoder push;
   - resistive touch: XPT2046 behind U1003 at 0x28. Set its SPI to 455 kHz, mode 0, CS0; read X, Y and the
     pressure (Z1, Z2) in one transfer each and detect a press from the pressure, since T_IRQ is not connected.
     U1003 does not acknowledge its address while it is busy, so poll it by retrying (its INT is not connected
     either). Calibrate X/Y once and store it in flash. Poll about 30 times a second together with U203, and
     ignore touches while transmitting.
9. **Antenna tuner** (docs/01 §5.2 and §5.3, computed in sim/tuner on 8 December 2026), after the first board:
   binary steps and the IM42CGR are decided; open are the cores of the large coils for 25 W (up to 4 W of loss into
   SWR 10) and how to trim the small parts (±17 nH, ±2.5 pF); the I²C addresses on the accessory bus; the search in
   the firmware (the sketch in tuner.py misses 4–7 % of the loads; ≈ 1 W, the envelope at zero while the relays
   switch, settings per band and frequency range). Since v0.3 there is no PA25: the tuner takes its 5 V from J903
   (not fitted in the first build); the IM42CGR keeps its set voltage with only 0.03 V to spare in the worst case,
   so that supply must not sag.

## Firmware limits decided on 4 December

- **E3a, voltage:** drain peak ≤ 54 V. V_ENV,max = 11 V × 54 V / simulated drain peak at 11 V for the measured
  SWR (worst phase, table in sim/pa/README.md): full power up to SWR 2.0 (80 m), 1.82 (20 m), 1.39 (10 m),
  1.27 (40 m); above SWR 3 about 1 W and a warning.
- **E3b, heat:** stage loss P_dc − P_out ≤ 1.5 W on average (0.5 W per BS170); P_dc from U702 and VENV_SENSE,
  P_out from FWD − REF. U803 at the transistors is the backstop.

## Answered earlier

- **13.8 V supply:** the board takes 9–16 V, and 13.8 V is the best input. The envelope buck makes V_ENV from the
  input, so the full 11 V need about 12.5 V at the input. At 13.8 V the 5 V regulator dissipates ≈ 1.3 W
  receiving and up to ≈ 2.3 W transmitting (LAYOUT.md spot 8). More power: no; the firmware caps V_ENV at 11 V. More power is the job of the PA25.
- **U101 with JP102 closed (5 December):** U101 is linear; at 13.8 V every 0.1 A on +5V costs ≈ 0.9 W. With the
  front on JP102 it carries ≈ 2.0 W (display dimmed, room volume), ≈ 2.8 W (bright display, loud speech; the limit
  for 4 cm² of copper) or ≈ 4.6 W (steady tone or noise at full volume: thermal shutdown, the radio restarts).
  U105 makes the same heat in its own package, and an overheated U105 only darkens the front.
- **Where the 74AC74 came from (6 December):** from the research of 2 December. The classic Tayloe receivers
  (Softrock, QRP Labs) divide by four with a 74AC74 or 74ACT74 at 5 V, so docs/de/01 named "74AC74 or 74LVC74A".
  The schematic of 3 December took the 74LVC74A, which TI specifies up to 150 MHz at 3.3 V: enough for the
  118.8 MHz of 10 m. The README and the roadmap in docs/01 kept the old name until 6 December.
- **CLAUDE.md (5 December):** the parts rule stays, and the 3D model sentence says that the models come from the
  host's KiCad 10.0.8 installation (the container image has none).
- **Other PAs on the accessory port (5 December):** the keying (contact to ground on an RCA jack) suits most
  amplifiers; older tube amplifiers with a high or negative keying voltage or a large relay current need a relay
  in between. The band data on I²C is our own format: other amplifiers use RF sensing, a manual band switch, or
  need an adapter for Yaesu BCD, Icom band voltage or Elecraft serial data, which could sit on the I²C terminal.
