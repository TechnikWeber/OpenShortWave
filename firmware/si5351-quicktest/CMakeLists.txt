# OpenShortWave Si5351 quick test firmware for the Raspberry Pi Pico 2.
#   cmake -B build -DPICO_SDK_PATH=/path/to/pico-sdk && cmake --build build
# The result is build/osw_si5351_quicktest.uf2 (see README.md).
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "Board type")
include(pico_sdk_import.cmake)

project(osw_si5351_quicktest C CXX ASM)
# The release workflow checks that a tag si5351-quicktest-vX.Y.Z matches this version.
set(OSW_FW_VERSION "0.1.0" CACHE STRING "Firmware version reported by the info command")
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_executable(osw_si5351_quicktest
    src/main.c
    src/hw.c
    src/si5351_regs.c
    src/i2c_wave.c
    src/sched.c
    src/cmdcfg.c
    src/util.c
)
target_include_directories(osw_si5351_quicktest PRIVATE src)
target_compile_options(osw_si5351_quicktest PRIVATE -Wall -Wextra)
target_compile_definitions(osw_si5351_quicktest PRIVATE
    PICO_STDIO_DEFAULT_CRLF=0
    PICO_STACK_SIZE=0x1000
    USBD_PRODUCT="OSW Si5351 quicktest"
    FW_VERSION="${OSW_FW_VERSION}"
    # the web flasher restarts the Pico into BOOTSEL by opening the port at 1200 baud (SDK default, made explicit)
    PICO_ENABLE_USB_RESET_VIA_BAUD_RATE=1
)
target_link_libraries(osw_si5351_quicktest
    pico_stdlib
    hardware_clocks
    hardware_dma
    hardware_i2c
    hardware_pio
)
pico_enable_stdio_usb(osw_si5351_quicktest 1)
pico_enable_stdio_uart(osw_si5351_quicktest 0)
pico_add_extra_outputs(osw_si5351_quicktest)
