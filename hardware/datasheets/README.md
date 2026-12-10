# Datasheets

Datasheets that their makers had not published yet when they were added here (8 December 2026). They are
© their makers, included for reference and not covered by the licences of this repository. Once a maker publishes
a datasheet, the published version applies.

## Würth TCXOs (IQD)

IQD Frequency Products makes the oscillators of the Würth Elektronik eiSos group, and Würth sells them under its own
order numbers. These are IQD's datasheets of the three 25 MHz parts, received from Würth Elektronik in December
2026.

| File | Würth order number | IQD type (part number) | Package | Datasheet | On the board |
|---|---|---|---|---|---|
| [830410004801_IQXT-602.pdf](830410004801_IQXT-602.pdf) | 830410004801 | IQXT-602 (LFTCXO100048) | 2.0 × 1.6 mm, MSL 3 | model revision 4, valid 14 Sep 2026 | X301 of v0.1; not used on v0.2 |
| [830410011101_IQXT-604.pdf](830410011101_IQXT-604.pdf) | 830410011101 | IQXT-604 (LFTCXO100111) | 3.2 × 2.5 mm, MSL 1 | model revision 2, valid 24 Sep 2026 | X301 (since v0.2) |
| [830410002401_IQXT-601.pdf](830410002401_IQXT-601.pdf) | 830410002401 | IQXT-601 (LFTCXO100024) | 2.5 × 2.0 mm, MSL 3 | model revision 4, valid 10 Sep 2026 | not used, no footprint |

The three have the same data: 25.0 MHz, ±1.5 ppm after two reflows, ±0.5 ppm over −40…+85 °C, ±1 ppm ageing in
the first year, clipped sine 0.8–1.2 Vpp into 10 kΩ ∥ 10 pF, 1.71–3.63 V, 2 mA max., pin 1 not connected. Phase
noise is given as maximum values: −111, −135 and −145 dBc/Hz at 100 Hz, 1 kHz and 10 kHz.

The terminals of the IQXT-604 lie within the pads of X301 (KiCad's `Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm`):
0.60 × 0.80 mm at ±1.20/±0.75 mm against pads of 1.3 × 1.1 mm at ±1.05/±0.825 mm. The 2.0 × 1.6 mm footprint of
v0.1, drawn from the land pattern of the IQXT-602 datasheet, stays in the project library
(`osw:Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm`).
