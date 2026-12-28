# Procurement of the first board

Which parts of the 5 W board, OSW v0.3 of 28 December 2026, are on hand or on their way. The first parts were ordered on
8 December 2026 for the whole development board v0.1, DNP lines included; since v0.2 (10 December 2026) nearly every
part is fitted. The column "On v0.3" counts the fitted parts of the [BOM](osw-bom.csv); the 17 DNP parts come on top
if their options are wanted ([build options](BUILD-OPTIONS.md)), "–" marks a part the board no longer has. Update a line
when parts are ordered or arrive. Notes per part: [ordering notes](README.md#bill-of-materials).

## Samples from Würth Elektronik

Requested in December 2026, for the whole board v0.1, mostly two of each (one board and a spare, or two boards);
744762310A has no spare. Six of them are no longer on the board ("–"): the shield frame and cover, the 2.0 × 1.6 mm
TCXO, the SMA jack and the two 5.08 mm terminals. Checked against the BOM of v0.3 on 28 December 2026: every other line
and its count matches.
Since 28 December 2026 Würth is the second source of some of these lines (C101, C1011, D904, the ferrite beads, X301, the
buttons, L701 and L702): when the samples come, nothing has to be bought for them.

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

## The order list

What to buy for one board, in two parts: what to order now, and what with the board. Worked out on 28 December 2026 with
the stock and the prices of that day, as the [list of the 25 W board](../osw-25w/PROCUREMENT.md#the-order-list): read on
the product pages of DigiKey.de and Reichelt.de, "≈" for an undated search result or an estimate, euros without VAT.

**Most of it is on the list of the 25 W board already.** That list orders two sets: when one of them is on a 25 W board,
the other covers every part both boards have. "On top" says what this board needs beyond that: 29 lines, about 95 €.
"Alone" is the order for this board by itself: 80 lines, about 195 €. Both have a few spares of the small and the scarce
parts.

### Order now

**Print:** it has to lie on the [print at 1:1](osw-print-1to1.pdf) before the board is ordered ([what to
check](LAYOUT.md#check-before-ordering)). **Coil:** the [first coil](../WINDING.md#try-the-numbers-on-one-coil-first)
has to be measured before the others are wound. **Scarce:** DigiKey had none or few that day, and the maker quotes
months.

| Part | On the board | On v0.3 | Alone | On top | Each | Stock | Why now |
|---|---|---|---|---|---|---|---|
| **Mouser** | | | | | | | |
| Si5351A-B-GTR, UCC27282DR, SC18IS606PWJ, INA180A1IDBVR, TLV9062IDR | U301, U701, U1003, U702, U1001 | 1 each | 1 each | 0 | 0.53 to 4.89 | DigiKey 0 | Scarce ([25 W list](../osw-25w/PROCUREMENT.md#order-now)) |
| Diodes 1N5711WS-7-F | D902, D903 | 2 | 5 | 0 | 0.25 | DigiKey 0, lead time 52 weeks | Scarce |
| Analog Devices LT6231CS8#PBF | U403 | 1 | 1 | 0 | 7.26 | DigiKey 1,019 | Lead time 52 weeks |
| G6K-2P-Y DC5 (Aratas, formerly Omron), through-hole | K901 | 1 | 1 | 0 | ≈ 4 | | Print. The through-hole version fits only K901; soldered by hand |
| Same Sky SJ1-3524N and SJ1-3523N | J1002, J1004; J1003 | 2, 1 | 2, 1 | 0 | 1.06, 1.10 | DigiKey 7,565 and 229,688 | Print |
| Fair-Rite 5943000201 (FT37-43) | T901 | 1 | 2 | 0 | ≈ 0.25 | Mouser ≈ 100,000 | Coil. The core of the coupler |
| **DigiKey** | | | | | | | |
| CTS 525L25010ITR | X301 | 1 | 1 | 0 | 2.96 | 687 | Scarce. The TCXO, ±1 ppm; the Würth samples, for the same pads, wait for stock |
| TI PCM3060PWR, TI LM63610DQPWPRQ1 | U501, U107 | 1 each | 1 each | 0 | 6.29, 4.25 | 8,947, 1,499 | go along |
| KEMET C2220C334J5GACTU | C704 | 1 | 2 | 2 | 6.20 | 4,728 | A special part: 330 nF C0G 50 V in 2220. Never X7R |
| KEMET C1206C689C2GACTU | C805 | 1 | 2 | 2 | 1.05 | 241 | Scarce. The second source of the BOM: DigiKey does not stock the first, Yageo's CC1206DRNPOBBN6R8 |
| Yageo CC1206CRNPOBBN3R3 | C1131 | 1 | 5 | 5 | 0.33 | 49 | Scarce, lead time 20 weeks |
| Yageo CC1206JKNPOCBN821 | C1201, C1204, C1212, C1213 | 4 | 10 | 0 | 0.15 | 201 | Scarce, the series has a lead time of 20 weeks |
| Fair-Rite 5961000301 (FT50-61) | L801 | 1 | 2 | 2 | 0.55 | 155,437 | Coil. The RF choke |
| TE Connectivity 5103308-1 | J903 | 1 | 1 | 0 | 1.42 | 14,136 | Print. It goes on the bottom. The 25 W list has one for its print, where it is not fitted |
| Same Sky PP3-002A | the plug of the supply cable, not in the BOM | 1 | 1 | 0 | ≈ 1.40 | ≈ 12,000 | Any plug of 5.5/2.1 mm does for this board, a 3 A one too |
| **Reichelt** | | | | | | | |
| Micrometals T68-6 (Amidon sells the same cores) | L1101, L1111, L1121, L1131 | 4 | 6 | 4 | 1.18 | in stock | Coil |
| Micrometals T50-2 | L1201–L1203 | 3 | 5 | 5 | 0.75 | expected on 8 January | Coil |
| Micrometals T37-6 | L1211–L1213, L1221–L1223, L1231–L1233 | 9 | 12 | 12 | 0.71 | in stock | Coil |
| **Others** | | | | | | | |
| Samtec ESW-114-23-G-S, elevated socket 1 × 14, 13.59 mm | J1005 | 1 | 1 | 0 | 3.98 $ | Samtec 38 | Print. No Würth socket is that high; the -T (tin) and -L variants fit the same footprint |
| 4″ SPI TFT with resistive touch (ST7796S, 480 × 320, for example MSP4021) | J1005 | 1 | 1 | 1 | ≈ 15 | eBay, AliExpress | Print. Not in the BOM: it plugs into the socket. Check pins 10–14 and 3.3 V at pin 1 ([build options](BUILD-OPTIONS.md#display-modules)); measure the first one for the front plate |
| Pin header 1 × 20, 2.54 mm | U201 | 2 | 2 | 0 | ≈ 0.30 | | Print. Not in the BOM: the Pico 2 comes without pins ([how it is fitted](../README.md#the-parts-soldered-by-hand)) |
| Enamelled copper wire of 0.4 and 0.5 mm, solderable | the toroids | | 5–10 m each | the same | ≈ 5 | | Coil. Not in the BOM; 0.3 and 0.7 mm are on the 25 W list, as are the hook-up wire and the silicone ([winding guide](../WINDING.md#what-you-need)) |

On top of the 25 W list these are 10 lines, about 60 €; alone 32 lines, about 110 €. The Würth parts
[below](#würth-parts-still-to-order) are among them.

### Order with the board

Everything else that the BOM marks "by hand", from one distributor: on top of the 25 W list 19 lines, about 35 €, alone
48 lines, about 85 €. Upload the BOM to its BOM tool (Mouser, DigiKey), which shows the stock of each line.

- **On top, only on this board:** SN74ACT244DWR (U802), TCA4307DGKR (U901, 14,547 at DigiKey), IRLML0030TRPBF (Q701,
  Q702; 4,033), BS170 (Q801–Q803, all three from one lot), MF-NSMF010/30X-2 (F901, 4,062), the resistors R901, R902,
  R908 and R911, and the capacitors C705, C804, C1102, C1103, C1111–C1113, C1121, C1132 and C1133.
- **F101 as Littelfuse 1812L150/24MR** (8,437; 1.5 A at up to 24 V in the same package) and **R703 as Yageo
  RL1206FR-7W0R1L** (4,459; 0.1 Ω, 1 %, 0.5 W), the second sources of the BOM since 28 December 2026: of the first, Bourns
  MF-MSMF150/24X-2 and Yageo PT1206FR-7W0R1L, DigiKey has none until March.
- **C705 as TDK C3216C0G1H683J160AA** (8,646) and **C1102 as KEMET C1206C272JBGACTU** (1,437), the second sources of the
  BOM: DigiKey has none of Murata's GRM31C5C1H683JA01L until 16 February and none of TDK's C3216C0G2J272J160AA until
  15 April.
- **C0G capacitors in 1206** for 100 V and more (C805, C905, the PA networks and the low-passes; 30 parts), most of them
  of Yageo's 1 kV series: DigiKey had the others that day, between 854 (10 pF) and 69,599 (330 pF).

Not in the BOM: four M3 × 6 screws from below for the standoffs of the display, and six M3 screws from above for the
board in its case, as long as its bosses want them ([in the case](../osw-25w/README.md#fastening-in-the-case)).

The 201 parts whose "Assembly" in the BOM says JLCPCB come with the board
([ordering with assembly](../README.md#ordering-with-assembly-at-jlcpcb)): the resistors in 0805, the X7R and X5R
capacitors, five values of C0G, the small diodes and transistors, and the twelve band relays G6K-2F-Y DC5 (Aratas,
formerly Omron; K1101–K1131, K1201–K1231, K1301–K1331). Check the stock of the relay (LCSC C47190) before the order:
elsewhere it had factory lead times of up to 32 weeks.

Use a BOM of 28 December 2026 or later: U701 is a UCC27282DR, Q701 an IRLML0030TRPBF like Q702, U804 (SN74LVC1G17DBVR)
and D702 (SMAJ15A) are new, standard parts come before Würth's, and L701 is a Bourns SRR1260-121K (the SRR1260-121M
named before does not exist). Changed before, on 21 December 2026: D101, D103 and D701 are SSA34-E3/61T (second source
Diodes B340A-13-F, both SMA), U702 is an INA180A1IDBVR, and L901 (Murata LQH32CN101K23L) is new.

### Würth parts still to order

Order these now as well: the terminals and the standoffs lie on the print. They are every part whose first source is
Würth and that the samples do not cover, from the BOM of 28 December 2026. "On v0.3" counts the fitted parts of one
board, "Two boards" doubles it, as the samples did. The [list of the 25 W
board](../osw-25w/PROCUREMENT.md#würth-parts-still-to-order) has all three with a second set, so what comes on top is
one 744762310A (L1331): the samples have only one of it. Until that day the list was much longer: the resistors, the
ceramic capacitors and the TVS diodes come from other makers now, most of them with the board from JLCPCB, and the box
header J903 from TE Connectivity.

| Würth number | Part | On v0.3 | Two boards |
|---|---|---|---|
| 74438357047 | WE-MAPI 4.7 µH, 4 × 4 mm (L102, front buck) | 1 | 2 |
| 691214110002 | WR-TBL terminal, 2 pins, 3.50 mm, 8.5 mm high (J102; one more for J1006, once a loudspeaker is fitted) | 1 | 2 |
| 970170321 | WA-SSTII standoff M3 × 17 mm, hex 5.5 mm, female at both ends (the display, at H3, H5, H7 and H8; not in the BOM) | 4 | 8 |
