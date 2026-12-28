# Procurement of the first board

Which parts of OSW v0.3 (25 W) are on hand or on their way. The first parts were ordered on
8 December 2026 for the whole development board v0.1, DNP lines included; on 10 December 2026 it became OSW v0.2, and
on 21 December 2026 the owner decided to order the 25 W board first: parts that only the
[5 W board](../osw-5w/PROCUREMENT.md) needs are not ordered yet. "First build" counts the fitted parts of the
[BOM](osw-bom.csv) in the first build (the receiver on every band, the transmitter on 20 m and on 11+10 m), "Full build" adds the transmitter stages of 80 and 40 m
([build options](BUILD-OPTIONS.md)); the accessory port, the fallbacks and the snubber come on top if they are
wanted, and "–" marks a part v0.3 does not have. Update a line when parts are ordered or arrive. Notes per part:
[ordering notes](README.md#bill-of-materials).

## Samples from Würth Elektronik

Requested in December 2026, for the whole board v0.1, mostly two of each (one board and a spare, or two boards);
744762310A has no spare. Eight of them are not on v0.3 ("–"): the shield frame and cover, the 2.0 × 1.6 mm TCXO,
the SMA jack and the two 5.08 mm terminals, which went with v0.2, and the two WE-PD inductors of the envelope filter
of v0.1 and v0.2 (v0.3 has WE-HCI for 25 W). Checked against the BOM of v0.3 on 22 December 2026: every other line
and its count matches, the same in both builds; D904 is on the board but not fitted, as the accessory port is
optional (22 December 2026).

| Würth number | Part | On the board | On v0.3 | Samples | Status |
|---|---|---|---|---|---|
| 865060453007 | WCAP-ASLL 220 µF 25 V | C101 | 1 | 2 | requested |
| 865060343004 | WCAP-ASLL 47 µF 16 V | C1011 | 1 | 2 | requested |
| 82400102 | WE-TVS ESD array, SOT-23-6 | D904 (accessory port, not fitted) | 1 | 2 | requested |
| 742792040 | WE-CBF ferrite bead 600 Ω at 100 MHz, 0805 | FB102, FB103 (front buck) | 2 | 4 | requested |
| 744771212 | WE-PD 120 µH 1 A, 12 × 12 mm | L701 of v0.2 | – | 2 | requested |
| 744771182 | WE-PD 82 µH 1 A, 12 × 12 mm | L702 of v0.2 | – | 2 | requested |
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

| Part | On the board | First build | Full build | Why |
|---|---|---|---|---|
| G6K-2F-Y DC5 (Aratas, formerly Omron), surface mount | K1121, K1131, K1201–K1231, K1301–K1331; K1101 and K1111 in the full build | 10 | 12 | factory lead times up to 32 weeks; Reichelt lists them (8 December 2026) |
| G6K-2P-Y DC5 (Aratas, formerly Omron), through-hole | K901 | 1 | 1 | the through-hole version fits only K901 |
| Skyworks Si5351A-B-GTR | U301 | 1 | 1 | scarce; exactly this part, two or three from an authorised distributor |
| TCXO | X301 | 1 | 1 | the IQD samples wait for stock; the CTS 525L25010ITR fits the same pads (±1 ppm) |
| EPC EPC2052 | Q831, Q841; Q811 and Q821 in the full build | 2 | 4 | the GaN transistor of each stage, a chip-scale die with solder bars: reflow only (hot air or oven), no iron. Buy spares |
| TI LMG1020YFFR | U831, U841; U811 and U821 in the full build | 2 | 4 | the gate driver of each stage, DSBGA with six balls at 0.4 mm: reflow only. Buy spares |
| Fischer Elektronik SK 04 37,5 SA | HS801 | 1 | 1 | the heat sink, 37.5 mm long; cut M3 threads into its base at the five spacers ([heat path](../../sim/pa/README.md#heat-path-at-25-w)) |
| Nexperia PSMN7R5-30YLDX, Infineon IPD50P04P4L11ATMA1 | Q701, Q702; Q101 | 2, 1 | 2, 1 | the MOSFET values come from listings, check them in the data sheets before ordering |
| TI LM63610DQPWPRQ1 | U107 | 1 | 1 | the front buck, automotive grade, HTSSOP-16 with exposed pad |
| Toroids: Micrometals T106-2, T106-6, T106-17, T68-2 and T68-6, Fair-Rite 5943000201 (FT37-43) | series inductors, RF chokes, low-passes, T901 | 0, 1, 1, 5, 9, 1 | 1, 2, 1, 7, 9, 1 | from specialist dealers; Amidon sells the same cores |
| C0G capacitors 200 V, 1206, generic | C905, the PA networks and the low-passes | 25 | 40 | choose them by the voltage in the Value field; Würth makes 200 V C0G only in a few values (220 pF, below) |
| 4″ SPI TFT with resistive touch (ST7796S, 480 × 320, for example MSP4021) | J1005 | 1 | 1 | not in the BOM: it plugs into the socket. Check pins 10–14 and 3.3 V at pin 1 ([build options](BUILD-OPTIONS.md#display-modules)); measure the first one for the front plate |
| Samtec ESW-114-23-G-S, elevated socket 1 × 14, 13.59 mm | J1005 | 1 | 1 | no Würth socket is that high. Samtec had 38 ready to ship on 11 December 2026, DigiKey none; the -T (tin) and -L variants fit the same footprint |

Not in the BOM, for the heat sink: one Würth WE-TGF 40115005 gap pad (0.5 mm, 5 W/(m·K)), cut into four pieces of
4 × 4 mm for the dies; three M3 × 6 screws with washers for MP801–MP803, and for MP804 and MP805, which also hold
the board on the case, two male-female M3 hex spacers whose length the case sets (not chosen yet).

Not in the BOM either, for the toroids: enamelled copper wire of 0.3, 0.7, 0.8 and 1.0 mm, 5 cm of insulated hook-up wire
and neutral-cure silicone ([winding guide](../WINDING.md#what-you-need)).

Generic, without a Würth part: five resistors of 470 Ω, 1 %, 0805 (R304, and since 27 December 2026 R403, R404, R407
and R408 at the inputs of the I/Q amplifiers).

For every other line: upload the BOM to the BOM tool of a distributor (Mouser, DigiKey), which shows the stock of
each line. Use a BOM of v0.3: D101, U701 (TC4428), the BS170 and the FT50-61 of v0.2 are gone, and so is the KEMET
C2220 of v0.2's envelope filter (C704 is a film capacitor now).

### Würth parts still to order

Every Würth part of v0.3 that the samples do not cover, from the BOM of 27 December 2026. "Two first builds"
doubles the first build, as the samples did. For a second board add one 744762310A (the samples have no spare). The
DNP fallbacks add one each of 885012207101 (C118), 885012207078 (C201) and 885012208069 (C202), the snubber one
885012007063 (C712), if they are wanted. The accessory port, not fitted in either build, adds the box header
61201021621 (J903), two 885012207098 (C912, C915), one 885012007063 (C916), one 560112120004 (R912), two 560112120030
(R913, R914), one 560112120027 (R917) and two 560112120020 (R915, R916); D904 is among the samples.

| Würth number | Part | First build | Full build | Two first builds |
|---|---|---|---|---|
| 885012207098 | 100 nF, 0805 | 35 | 35 | 70 |
| 885012208069 | 10 µF 25 V, 1206 | 21 | 21 | 42 |
| 885012207078 | 1 µF 25 V, 0805 | 9 | 9 | 18 |
| 885012007063 | 1 nF C0G, 0805 | 7 | 7 | 14 |
| 885012207092 | 10 nF, 0805 | 7 | 7 | 14 |
| 885012209028 | 10 µF 25 V X7R, 1210 (C703, C708–C710 at the half bridge) | 4 | 4 | 8 |
| 885012207101 | 330 nF, 0805 | 3 | 3 | 6 |
| 885012108018 | 22 µF, 1206 (front buck) | 2 | 2 | 4 |
| 885012007058 | 150 pF C0G, 0805 (C413, C414 at the I/Q amplifiers, 15 pF until 27 December 2026) | 2 | 2 | 4 |
| 885012205037 | 100 nF 16 V, 0402 (at each LMG1020) | 2 | 4 | 4 |
| 885012105012 | 1 µF 10 V, 0402 (at each LMG1020) | 2 | 4 | 4 |
| 885342008002 | 220 pF C0G 200 V, 1206 (20 m low-pass) | 2 | 2 | 4 |
| 890273326007CS | film capacitor 1.5 µF 250 V, polypropylene, 26.5 × 7 mm (C704, envelope filter) | 1 | 1 | 2 |
| 890273425001CS | film capacitor 330 nF 250 V, polyester, 18 × 5 mm (C705, envelope filter) | 1 | 1 | 2 |
| 885012007059 | 220 pF C0G, 0805 (80 m band-pass) | 1 | 1 | 2 |
| 9774010960R | WA-SMST spacer, 1 mm, 3.3 mm hole, through-hole (MP801–MP805 under the heat sink) | 5 | 5 | 10 |
| 691214110002 | WR-TBL terminal, 2 pins, 3.50 mm, 8.5 mm high (J102, J1006) | 2 | 2 | 4 |
| 824520161 | TVS SMBJ16A, SMB (D102) | 1 | 1 | 2 |
| 824500151 | TVS SMAJ15A, SMA (D702, supply of U701) | 1 | 1 | 2 |
| 74438357047 | WE-MAPI 4.7 µH, 4 × 4 mm (L102, front buck) | 1 | 1 | 2 |
| 74435582200 | WE-HCI 22 µH, size 2212, about 12 mm high (L701, envelope filter) | 1 | 1 | 2 |
| 74435571500 | WE-HCI 15 µH, size 1890, about 9 mm high (L702, envelope filter) | 1 | 1 | 2 |
| 74476420 | WE-GF 100 µH, 1210 (L901, coupler; new on 21 December 2026, second source Murata LQH32CN101K23L) | 1 | 1 | 2 |
| 970170321 | WA-SSTII standoff M3 × 17 mm, hex 5.5 mm, female at both ends (the display, at H3, H5, H7 and H8; not in the BOM) | 4 | 4 | 8 |
| 560112120004 | 10 kΩ, 0805 | 41 | 41 | 82 |
| 560112120027 | 1 kΩ, 0805 (R806 and R1031 since 22 December 2026, R1032 since) | 8 | 8 | 16 |
| 560112120030 | 4.7 kΩ, 0805 | 5 | 5 | 10 |
| 560112120034 | 47 kΩ, 0805 (R704, and since 27 December 2026 R405, R406, R409, R410 at the I/Q amplifiers) | 5 | 5 | 10 |
| 560112120020 | 100 Ω, 0805 | 3 | 3 | 6 |
| 560112116051 | 5.6 Ω, 0603 (gate resistors of 11+10 m) | 4 | 4 | 8 |
| 560112120013 | 100 kΩ, 0805 | 3 | 3 | 6 |
| 560112120008 | 10 Ω, 0805 | 2 | 2 | 4 |
| 560112120032 | 22 kΩ, 0805 | 2 | 2 | 4 |
| 560112120002 | 0 Ω, 0805 | 1 | 1 | 2 |
| 560112120018 | 2.2 Ω, 0805 (R708) | 1 | 1 | 2 |
| 560112132010 | 1.2 Ω, 1206 (R911, measurement tap) | 1 | 1 | 2 |
