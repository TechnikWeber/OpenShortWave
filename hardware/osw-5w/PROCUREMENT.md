# Procurement of the first board

Which parts of the 5 W board, OSW v0.3 of 28 December 2026, are on hand or on their way. The first parts were ordered on
8 December 2026 for the whole development board v0.1, DNP lines included; since v0.2 (10 December 2026) every part is
fitted. The column "On v0.3" counts the fitted parts of the [BOM](osw-bom.csv); the five DNP parts come on top if their
options are wanted ([build options](BUILD-OPTIONS.md)), "–" marks a part the board no longer has. Update a line when
parts are ordered or arrive. Notes per part: [ordering notes](README.md#bill-of-materials).

## Samples from Würth Elektronik

Requested in December 2026, for the whole board v0.1, mostly two of each (one board and a spare, or two boards);
744762310A has no spare. Six of them are no longer on the board ("–"): the shield frame and cover, the 2.0 × 1.6 mm
TCXO, the SMA jack and the two 5.08 mm terminals. Checked against the BOM of v0.3 on 28 December 2026: every other line
and its count matches.

| Würth number | Part | On the board | On v0.3 | Samples | Status |
|---|---|---|---|---|---|
| 865060453007 | WCAP-ASLL 220 µF 25 V | C101 | 1 | 2 | requested |
| 865060343004 | WCAP-ASLL 47 µF 16 V | C1011 | 1 | 2 | requested |
| 82400102 | WE-TVS ESD array, SOT-23-6 | D904 (accessory port) | 1 | 2 | requested |
| 742792040 | WE-CBF ferrite bead 600 Ω at 100 MHz, 0805 | FB102, FB103 (front buck) | 2 | 4 | requested |
| 744771212 | WE-PD 120 µH 1 A, 12 × 12 mm | L701 | 1 | 2 | requested |
| 744771182 | WE-PD 82 µH 1 A, 12 × 12 mm | L702 | 1 | 2 | requested |
| 744762322A | WE-RFI 2.2 µH, 1008 | L1321 (20 m band-pass) | 1 | 2 | requested |
| 744762222A | WE-KI 220 nH, 1008 | L1322 (20 m band-pass) | 1 | 2 | requested |
| 744762310A | WE-RFI 1 µH, 1008 | L1331 (10 m band-pass) | 1 | 1 | requested |
| 744762210A | WE-KI 100 nH, 1008 | L1332 (10 m band-pass) | 1 | 2 | requested |
| 744762382A | WE-RFI 8.2 µH, 1008 | L1301 (80 m band-pass) | 1 | 2 | requested |
| 744762282A | WE-KI 820 nH, 1008 | L1302 (80 m band-pass) | 1 | 2 | requested |
| 744762347A | WE-RFI 4.7 µH, 1008 | L1311 (40 m band-pass) | 1 | 2 | requested |
| 744762247A | WE-KI 470 nH, 1008 | L1312 (40 m band-pass) | 1 | 2 | requested |
| 830410011101 | TCXO 25 MHz, 3.2 × 2.5 mm (IQD IQXT-604) | X301 | 1 | 2 | waits for stock |
| 830410004801 | TCXO 25 MHz, 2.0 × 1.6 mm (IQD IQXT-602) | X301 of v0.1 | – | 2 | waits for stock |
| 36103205 + 36003200 | WE-SHC shield frame and cover, 20 × 20 mm | SH601 of v0.1 | – | 2 + 2 | requested |
| 60711002241501 | WR-BNC jack | J901 | 1 | 2 | requested |
| 694106301002 | WR-DC jack 5.5/2.1 mm | J101 | 1 | 2 | requested |
| 691253510002 | WR-TBL terminal, 2 pins, 5.08 mm | J102, J1006 until 11 December 2026 | – | 2 | requested |
| 691253510004 | WR-TBL terminal, 4 pins, 5.08 mm | J903 until 11 December 2026 | – | 2 | requested |
| 60312002114503 | WR-SMA jack | J601 of v0.1 | – | 2 | requested |
| 430186043716 | WS-TATV tactile switch 6 × 6 mm | SW201, SW1002, SW1003 | 3 | 6 | requested |
| 482020514001 | WS-ENTV encoder with switch | SW1001 | 1 | 2 | requested |

## Not procured yet

### Check these first

| Part | On the board | On v0.3 | Why |
|---|---|---|---|
| G6K-2F-Y DC5 (Aratas, formerly Omron), surface mount | K1101–K1131, K1201–K1231, K1301–K1331 | 12 | factory lead times up to 32 weeks; Reichelt lists them (8 December 2026) |
| G6K-2P-Y DC5 (Aratas, formerly Omron), through-hole | K901 | 1 | the through-hole version fits only K901 |
| Skyworks Si5351A-B-GTR | U301 | 1 | scarce; exactly this part, two or three from an authorised distributor |
| TCXO | X301 | 1 | the IQD samples wait for stock; the CTS 525L25010ITR fits the same pads (±1 ppm) |
| TI UCC27282DR | U701 | 1 | new in v0.3, instead of the TC4428COA; the 25 W board has it too: buy two |
| TI LM63610DQPWPRQ1 | U107 | 1 | the front buck, automotive grade, HTSSOP-16 with exposed pad |
| Toroids: Micrometals T68-6, T37-6 and T50-2, Fair-Rite 5961000301 (FT50-61) and 5943000201 (FT37-43) | PA networks, low-passes, L801, T901 | 4, 9, 3, 1, 1 | from specialist dealers; Amidon sells the same cores |
| KEMET C2220C334J5GACTU | C704 | 1 | 330 nF C0G 50 V in 2220, a special part |
| C0G capacitors 100 V and 200 V, 1206, generic | C805, C905, and in the PA networks and low-passes | 27 | choose them by the voltage in the Value field |
| 4″ SPI TFT with resistive touch (ST7796S, 480 × 320, for example MSP4021) | J1005 | 1 | not in the BOM: it plugs into the socket. Check pins 10–14 and 3.3 V at pin 1 ([build options](BUILD-OPTIONS.md#display-modules)); measure the first one for the front plate |
| Samtec ESW-114-23-G-S, elevated socket 1 × 14, 13.59 mm | J1005 | 1 | no Würth socket is that high. Samtec had 38 ready to ship on 11 December 2026, DigiKey none; the -T (tin) and -L variants fit the same footprint |

Not in the BOM, for the toroids: enamelled copper wire of 0.3, 0.4, 0.5 and 0.7 mm, 5 cm of insulated hook-up wire and
neutral-cure silicone ([winding guide](../WINDING.md#what-you-need)).

For every other line: upload the BOM to the BOM tool of a distributor (Mouser, DigiKey), which shows the stock of
each line. Changed on 28 December 2026 with v0.3, so use a BOM of that date or later: U701 is a UCC27282DR, Q701 an
IRLML0030TRPBF like Q702, and U804 (SN74LVC1G17DBVR) and D702 (below) are new. Changed before, on 21 December 2026: D101,
D103 and D701 are SSA34-E3/61T (second source Diodes B340A-13-F, both SMA), U702 is an INA180A1IDBVR, and L901 (below) is
new.

### Würth parts still to order

Every Würth part of v0.3 that the samples do not cover, checked against the BOM on 28 December 2026. "On v0.3"
counts the fitted parts of one board, "Two boards" doubles it, as the samples did. For a second board add one
744762310A (the samples have no spare). The DNP fallbacks add one each of 885012207101 (C118), 885012207078
(C201) and 885012208069 (C202), if they are wanted.

| Würth number | Part | On v0.3 | Two boards |
|---|---|---|---|
| 885012207098 | 100 nF, 0805 | 37 | 74 |
| 885012208069 | 10 µF 25 V, 1206 | 21 | 42 |
| 885012207078 | 1 µF 25 V, 0805 | 9 | 18 |
| 885012207092 | 10 nF, 0805 | 7 | 14 |
| 885012207101 | 330 nF, 0805 | 2 | 4 |
| 885012108018 | 22 µF, 1206 (front buck) | 2 | 4 |
| 885012007063 | 1 nF C0G, 0805 | 8 | 16 |
| 885012007059 | 220 pF C0G, 0805 (80 m band-pass) | 1 | 2 |
| 885012007058 | 150 pF C0G, 0805 (C413, C414) | 2 | 4 |
| 885342008002 | 220 pF C0G 100 V, 1206 | 2 | 4 |
| 885012008070 | 330 pF C0G 100 V, 1206 | 1 | 2 |
| 824520161 | TVS SMBJ16A, SMB (D102) | 1 | 2 |
| 824500151 | TVS SMAJ15A, SMA (D702, supply of U701) | 1 | 2 |
| 74438357047 | WE-MAPI 4.7 µH, 4 × 4 mm (L102, front buck) | 1 | 2 |
| 74476420 | WE-GF 100 µH, 1210 (L901, coupler; new on 21 December 2026, second source Murata LQH32CN101K23L) | 1 | 2 |
| 691214110002 | WR-TBL terminal, 2 pins, 3.50 mm, 8.5 mm high (J102, J1006) | 2 | 4 |
| 61201021621 | WR-BHD box header, 2 × 5, 2.54 mm, straight (J903, accessory port) | 1 | 2 |
| 970170321 | WA-SSTII standoff M3 × 17 mm, hex 5.5 mm, female at both ends (the display, at H3, H5, H7 and H8; not in the BOM) | 4 | 8 |
| 560112120004 | 10 kΩ, 0805 | 40 | 80 |
| 560112120030 | 4.7 kΩ, 0805 | 9 | 18 |
| 560112120027 | 1 kΩ, 0805 | 9 | 18 |
| 560112120020 | 100 Ω, 0805 | 5 | 10 |
| 560112120013 | 100 kΩ, 0805 | 3 | 6 |
| 560112120032 | 22 kΩ, 0805 | 2 | 4 |
| 560112120034 | 47 kΩ, 0805 | 5 | 10 |
| 560112120008 | 10 Ω, 0805 | 2 | 4 |
| 560112120018 | 2.2 Ω, 0805 (R708) | 1 | 2 |
| 560112120002 | 0 Ω, 0805 | 1 | 2 |
| 560112132019 | 2.2 kΩ, 1206 | 1 | 2 |
