# ft8_lib 2.0 in OSW

The FT8 protocol of the radio's decoder (src/app/ft8rx.c) and of the simulator's FT8 stations, under the MIT licence
([LICENSE](LICENSE)). From https://github.com/kgoba/ft8_lib, tag 2.0 (commit
50ee0c06361388a992c80a1af9c1189652b72e51), copied on 24 December 2026, unchanged.

Only the folder `ft8/` (the constants, the CRC, the search for candidates and their decoding, the encoder, the packing
of messages and text). `CMakeLists.txt` builds all of it into `osw_ft8lib`, without warnings (third-party code),
except `ldpc.c`: its decoder `bp_decode` keeps 4.4 kB of messages on the stack, more than core 0 has, so ft8rx.c
has its own copy of it with that memory in the decoder's (and `ldpc_decode`, with 120 kB, is not used).

Left out: `common/` (the audio, WAV files and the monitor that turns audio into the waterfall: OSW makes the waterfall
itself, without `malloc` and with its memory given by the caller), `fft/` (KISS FFT: OSW uses the FFT of src/dsp at
6.4 kHz), `demo/`, `test/`, `utils/` and `ft4_ft8_public/` (the protocol's reference files of WSJT-X).

To update: copy `ft8/` of a newer release, check that `bp_decode` in ft8rx.c still matches its `ldpc.c`, and keep
this list current.
