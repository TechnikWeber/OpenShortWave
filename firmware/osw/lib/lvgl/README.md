# LVGL 9.6.1 in OSW

The graphics library of the OSW display, under the MIT licence ([LICENCE.txt](LICENCE.txt); the third-party parts
in [COPYRIGHTS.md](COPYRIGHTS.md)). From https://github.com/lvgl/lvgl, tag v9.6.1 (commit
a57f5f6880774798fed780267f0c7f7ed28e4973, 16 December 2026), copied on 23 December 2026, unchanged.

Only the parts OSW uses: `lvgl.h`, `lvgl_private.h`, `lv_version.h`, `include/` (the public headers) and `src/`
without

- the drawing backends of other chips (`src/draw`: dma2d, espressif, eve, nanovg, nema_gfx, nxp, opengles, renesas,
  sdl, sifli, vg_lite),
- the drivers for operating systems (`src/drivers`: draw, evdev, libinput, nuttx, opengles, qnx, sdl, uefi, wayland,
  windows, x11),
- the libraries for images, video, vector graphics and fonts (`src/libs`: FT800-FT813, barcode, ffmpeg, freetype,
  frogfs, gif, gltf, gstreamer, libjpeg_turbo, libpng, libwebp, lodepng, lz4, nanovg, qrcode, rlottie, thorvg,
  tiny_ttf, tjpgd, vg_lite_driver), some of them under other licences,
- `src/debugging/vg_lite_tvg`, and the fonts other than Montserrat 12, 14, 16, 20, 24, 28 and 40.

The headers that the kept code includes stay, also from those folders, but none of their code; frogfs (MPL-2.0) is
left out entirely, as LVGL includes it only when its file system is enabled. Third-party code that is compiled:
TLSF (BSD-3-Clause) and printf (MIT) in `src/stdlib/builtin`.

OSW's configuration is [src/gui/lv_conf.h](../../src/gui/lv_conf.h); `CMakeLists.txt` compiles every `.c` here into
`osw_lvgl`, for the RP2350 with a section for each function, so that the linker leaves out what nothing refers to. To
update: copy the same parts of a newer release and keep this list current.
