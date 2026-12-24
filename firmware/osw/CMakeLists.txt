# OpenShortWave transceiver firmware (OSW v0.3).
#
# Firmware for the Pico 2 (RP2350):
#   cmake -S firmware/osw -B build/osw -G Ninja -DPICO_SDK_PATH=/path/to/pico-sdk
#   cmake --build build/osw                  -> build/osw/osw.uf2
#   add -DOSW_BENCH=ON for the bench: the Si5351 module of the quick test on GP2/GP3
#
# Tests on the PC (no SDK needed):
#   cmake -S firmware/osw -B build/osw-host -G Ninja -DOSW_HOST=ON
#   cmake --build build/osw-host && ctest --test-dir build/osw-host --output-on-failure
#
# The simulator in the browser (Emscripten): the radio with its display, as on web/sim/:
#   emcmake cmake -S firmware/osw -B build/osw-web -DOSW_HOST=ON -DOSW_WEB=ON -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/osw-web        -> osw_web.js and osw_web.wasm
cmake_minimum_required(VERSION 3.13)

option(OSW_HOST "Build the tests for the PC instead of the firmware" OFF)
option(OSW_BENCH "Bench build: the Si5351 module of the quick test on GP2 (SDA) and GP3 (SCL)" OFF)
option(OSW_SANITIZE "PC build with the address and undefined-behaviour sanitizers (Linux)" OFF)
option(OSW_WEB "With OSW_HOST and Emscripten: the simulator for the browser instead of the tests" OFF)

if(NOT OSW_HOST)
    set(PICO_BOARD pico2 CACHE STRING "Board type")
    include(pico_sdk_import.cmake)
endif()

project(osw C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(OSW_FW_VERSION "0.1.0")

# the commit, for the reports of the test tool
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} describe --always --dirty --abbrev=8
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE OSW_GIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
set(OSW_DEFS OSW_FW_VERSION="${OSW_FW_VERSION}")
if(OSW_GIT)
    list(APPEND OSW_DEFS OSW_GIT="${OSW_GIT}")
endif()

set(OSW_CORE_SRC
    src/core/util.c
    src/core/si5351.c
    src/core/bands.c
    src/core/coupler.c
    src/core/paheat.c
    src/core/limits25_tab.c
    src/core/txguard.c
    src/core/txfast.c
    src/core/keys.c
    src/core/out.c
    src/core/console.c
    src/core/settings.c
    src/core/evlog.c
    src/core/morse.c
    src/core/radio.c
    src/core/cat.c
    src/core/touchcal.c
)

# signal processing without hardware: the same code on core 1 and on the PC
set(OSW_DSP_SRC
    src/dsp/adpcm.c
    src/dsp/anr.c
    src/dsp/cwdec.c
    src/dsp/fft.c
    src/dsp/interp.c
    src/dsp/iqcal.c
    src/dsp/meter.c
    src/dsp/resamp.c
    src/dsp/rxdsp.c
    src/dsp/spectrum.c
    src/dsp/speech.c
    src/dsp/tapm.c
    src/dsp/txdsp.c
)

set(OSW_APP_SRC
    src/app/app.c
    src/app/cmds.c
    src/app/hk.c
    src/app/rx.c
    src/app/store.c
    src/app/synth.c
    src/app/tx.c
    src/app/txcal.c
    src/app/mem.c
    src/app/uac.c
    src/app/vmem.c
)

# the display: the screens (LVGL) and the spectrum and waterfall OSW draws itself; fonts.c from tools/gen_fonts.py
set(OSW_GUI_SRC
    src/gui/gui.c
    src/gui/scr_rx.c
    src/gui/scr_tx.c
    src/gui/scr_ft8.c
    src/gui/scr_cw.c
    src/gui/scr_test.c
    src/gui/scr_cal.c
    src/gui/scr_set.c
    src/gui/wfall.c
    src/gui/fonts.c
)

# LVGL 9.6.1 (MIT), the parts OSW uses (lib/lvgl/README.md), configured by src/gui/lv_conf.h. Third-party code:
# compiled without our warnings.
file(GLOB_RECURSE OSW_LVGL_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/lvgl/src/*.c)
function(osw_add_lvgl)
    add_library(osw_lvgl STATIC ${OSW_LVGL_SRC})
    target_include_directories(osw_lvgl PUBLIC lib/lvgl src/gui)
    target_compile_definitions(osw_lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
    target_compile_options(osw_lvgl PRIVATE -w)
    if(OSW_SANITIZE)   # the address sanitizer watches LVGL as well; its undefined behaviour is not ours to fix
        target_compile_options(osw_lvgl PRIVATE -fno-sanitize=undefined)
    endif()
endfunction()

if(OSW_HOST)
    if(OSW_SANITIZE)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -g)
        add_link_options(-fsanitize=address,undefined)
    endif()
    osw_add_lvgl()
    add_library(osw_core STATIC ${OSW_CORE_SRC} ${OSW_DSP_SRC})
    target_include_directories(osw_core PUBLIC src/core src/dsp)
    target_compile_options(osw_core PRIVATE -Wall -Wextra -Werror -Wshadow)
    target_compile_definitions(osw_core PUBLIC ${OSW_DEFS})
    if(NOT MSVC)
        target_link_libraries(osw_core PUBLIC m)
    endif()

    # the application on simulated devices, with the invented band of the receiver
    add_library(osw_app STATIC ${OSW_APP_SRC} platform/host/hal_host.c platform/host/simband.c)
    target_include_directories(osw_app PUBLIC src/app platform/host)
    target_compile_options(osw_app PRIVATE -Wall -Wextra -Werror -Wshadow)
    target_link_libraries(osw_app PUBLIC osw_core)

    # the display in a frame buffer, and the simulated codec that feeds the receiver
    add_library(osw_gui STATIC ${OSW_GUI_SRC} platform/host/gui_host.c platform/host/simrx.c)
    target_include_directories(osw_gui PUBLIC src/gui)
    target_compile_options(osw_gui PRIVATE -Wall -Wextra -Werror -Wshadow)
    target_link_libraries(osw_gui PUBLIC osw_app osw_lvgl)

    if(OSW_WEB)   # the browser: platform/web, the page is web/sim
        add_executable(osw_web platform/web/web_main.c)
        target_compile_options(osw_web PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(osw_web osw_gui)
        target_link_options(osw_web PRIVATE -sMODULARIZE=1 -sEXPORT_NAME=createOSW -sENVIRONMENT=web
                            -sALLOW_MEMORY_GROWTH=1 -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPF32 -sSTACK_SIZE=262144)
        return()
    endif()

    add_executable(osw_tests
        test/test_main.c
        test/test_si5351.c
        test/test_bands.c
        test/test_coupler.c
        test/test_paheat.c
        test/test_txguard.c
        test/test_keys.c
        test/test_console.c
        test/test_settings.c
        test/test_evlog.c
        test/test_radio.c
        test/test_app.c
        test/test_dsp.c
        test/test_rxdsp.c
        test/test_gui.c
        test/test_touchcal.c
        test/test_uac.c
        test/test_txdsp.c
        test/test_tx.c
        test/test_txcal.c
        test/test_speech.c
        test/test_mem.c
        test/test_cwdec.c
    )
    target_compile_options(osw_tests PRIVATE -Wall -Wextra -Werror -Wno-missing-field-initializers)
    target_link_libraries(osw_tests osw_gui)

    # the console on the PC: osw_sim [--bench] [--quiet] [--gui]
    add_executable(osw_sim platform/host/sim_main.c)
    target_compile_options(osw_sim PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(osw_sim osw_gui)

    enable_testing()
    add_test(NAME core COMMAND osw_tests)
    return()
endif()

pico_sdk_init()
osw_add_lvgl()

add_executable(osw
    ${OSW_CORE_SRC}
    ${OSW_DSP_SRC}
    ${OSW_APP_SRC}
    platform/rp2350/main.c
    platform/rp2350/hal_rp2350.c
    platform/rp2350/usb_descriptors.c
    platform/rp2350/usb_audio.c
    platform/rp2350/codec.c
    platform/rp2350/lcd.c
    platform/rp2350/touch.c
    platform/rp2350/gui_rp2350.c
    platform/rp2350/txhw.c
)
pico_generate_pio_header(osw ${CMAKE_CURRENT_LIST_DIR}/platform/rp2350/i2s.pio)
target_include_directories(osw PRIVATE src/core src/dsp src/app src/gui platform/rp2350)
target_compile_options(osw PRIVATE -Wall -Wextra)
target_compile_definitions(osw PRIVATE
    ${OSW_DEFS}
    PICO_STACK_SIZE=0x1000          # the whole of SCRATCH_Y; large buffers are static
    PICO_CORE1_STACK_SIZE=0x1000    # the whole of SCRATCH_X
)
if(OSW_BENCH)
    target_compile_definitions(osw PRIVATE OSW_BENCH=1)
    set_target_properties(osw PROPERTIES OUTPUT_NAME osw-bench)
endif()
target_link_libraries(osw
    pico_stdlib
    pico_multicore
    pico_unique_id
    pico_bootrom
    pico_flash
    hardware_i2c
    hardware_pwm
    hardware_adc
    hardware_clocks
    hardware_watchdog
    hardware_flash
    hardware_pio
    hardware_dma
    hardware_spi
    tinyusb_device
    osw_gui
    osw_lvgl
)
target_link_options(osw PRIVATE -Wl,--print-memory-usage)   # RAM and flash in the build log
# the firmware owns TinyUSB (two serial ports, later USB audio); no stdio on UART0, whose pins are GP0/GP1
pico_enable_stdio_usb(osw 0)
pico_enable_stdio_uart(osw 0)
pico_add_extra_outputs(osw)

# The screens (src/gui), linked into the firmware with the display driver of platform/rp2350.
add_library(osw_gui STATIC ${OSW_GUI_SRC})
target_include_directories(osw_gui PRIVATE src/gui src/core src/dsp src/app)
target_compile_options(osw_gui PRIVATE -Wall -Wextra)
target_compile_definitions(osw_gui PRIVATE ${OSW_DEFS})
target_link_libraries(osw_gui osw_lvgl)
