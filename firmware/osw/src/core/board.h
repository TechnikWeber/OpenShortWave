// The pins and devices of OSW v0.3 as hardware/tools/schgen/design.py defines them, the same on the 5 W board; what
// differs between the two is in boards.h. Only constants, so the tests on the PC can use them as well.
// SPDX-License-Identifier: MIT
#pragma once

// ---------------------------------------------------------------- RP2350 GPIOs (U201, Pico 2)
#define GP_KEY2_N 0       // key jack ring (dah of a paddle), low = closed
#define GP_LCD_BL 1       // backlight PWM, low = on
#define GP_LCD_SCK 2      // SPI0 to the display (write only, CS tied low)
#define GP_LCD_MOSI 3
#define GP_CLK_5VF 4      // PWM2A: 150 MHz / 70 = 2.1429 MHz to SYNC of the front buck U1001
#define GP_LCD_DC 5
#define GP_I2C_SDA 6      // I2C1: U203, U204, U501, U1003 (and U901 when fitted)
#define GP_I2C_SCL 7
#define GP_PTT_N 8        // microphone jack ring, low = transmit
#define GP_KEY_N 9        // key jack tip (dit, or a straight key)
#define GP_I2S_BCK 10     // PCM3060: its ADC is the I2S master and drives BCK and LRCK
#define GP_I2S_LRCK 11
#define GP_I2S_DIN 12     // DIN of the PCM3060 (the nets have its pin names): DAC data (audio) from the Pico
#define GP_I2S_DOUT 13    // DOUT of the PCM3060, ADC data (I/Q) into the Pico
#define GP_ENV_PWM_H 14   // PWM7 A: high side of the envelope half bridge (UCC27282 HI)
#define GP_ENV_PWM_L 15   // PWM7 B: low side (LI); never both high
#define GP_ENC_A 16       // encoder SW1001, quadrature through a PIO
#define GP_ENC_B 17
#define GP_SI_SDA 18      // Si5351 bus through a PIO; R201/R202 pull up to +3.3VA
#define GP_SI_SCL 19
#define GP_CLK_MON 20     // CLK2 through 470 ohm, counted by a PIO (PWM2A belongs to GP4)
#define GP_CODEC_SCKI 21  // GPOUT0: USB PLL 48 MHz / 2 = 24 MHz
#define GP_PA_EN_N 22     // low = gate drivers on; R205 pulls it high from reset
#define GP_MIC_ADC 26     // ADC0
#define GP_FWD_ADC 27     // ADC1, forward detector
#define GP_REF_ADC 28     // ADC2, reflected detector

#define ADC_CH_MIC 0
#define ADC_CH_FWD 1
#define ADC_CH_REF 2
#define ADC_VREF 3.3f
#define ADC_CODES 4096

// ---------------------------------------------------------------- clocks
#define OSW_SYS_HZ 150000000u   // fixed: the envelope PWM and the front buck depend on it
#define ENV_PWM_TOP 194u        // phase-correct: 150 MHz / (2 x 195) = 384.6 kHz, 195 steps
#define CLK_5VF_TOP 69u         // 150 MHz / 70 = 2.1429 MHz
#define CODEC_FS_HZ 93750.0     // 24 MHz / 256
#define CODEC_BCK_HZ 6000000u   // 64 fs

// ---------------------------------------------------------------- I2C1 addresses
#define I2C_ADDR_TCA9555 0x20     // U203 port expander
#define I2C_ADDR_SC18IS606 0x28   // U1003 I2C-SPI bridge to the touch controller
#define I2C_ADDR_PCM3060 0x46     // U501 codec
#define I2C_ADDR_ADS1115 0x48     // U204 housekeeping ADC

// ---------------------------------------------------------------- TCA9555 U203 (port 0 = bits 0..7, port 1 = 8..15)
#define TCA_ID0 (1u << 0)             // P00, P01 and P15: the board ID (boards.h); P00 lies on GND on the 25 W board
#define TCA_ID1 (1u << 1)
#define TCA_ID2 (1u << 13)
#define TCA_ID (TCA_ID0 | TCA_ID1 | TCA_ID2)
#define TCA_BTN1_N (1u << 2)          // P02, low = pressed
#define TCA_BTN2_N (1u << 3)          // P03
#define TCA_BAND(bank) (1u << (4 + (bank)))   // P04..P07: low-pass and band-pass relays, also in receive
#define TCA_PAN(bank) (1u << (8 + (bank)))    // P10..P13: network relay and clock gate of the stage, transmit only
#define TCA_TX11_EN (1u << 12)        // P14, high once JP203 is cut
#define TCA_TR (1u << 14)             // P16: T/R relay K901 and TR of the accessory port; R207 holds it low
#define TCA_ENC_SW_N (1u << 15)       // P17, low = encoder pushed
#define TCA_INPUTS 0xB00Fu            // P00..P03, P14, P15 and P17 stay inputs
#define TCA_RELAYS 0x4FF0u            // BANDxx, PANxx and TR

// ---------------------------------------------------------------- ADS1115 U204
#define ADS_CH_IPA 0      // INA180A1 on R703: the scale is the board's (boards.h)
#define ADS_CH_VIN 1      // R101 100k / R102 10k
#define ADS_CH_TEMP 2     // MCP9700A U803: 0.5 V at 0 C, 10 mV/K
#define ADS_CH_VENV 3     // R704 47k / R705 10k
#define VIN_PER_V 11.0f
#define VENV_PER_V 5.7f
#define TEMP_V0 0.5f
#define TEMP_V_PER_K 0.01f
