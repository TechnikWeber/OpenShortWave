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

## Not procured yet

### Check these first

| Part | On the board | On v0.3 | Why |
|---|---|---|---|
| G6K-2F-Y DC5 (Aratas, formerly Omron), surface mount | K1101–K1131, K1201–K1231, K1301–K1331 | 12 | JLCPCB places them (LCSC C47190); check its stock before the order. Elsewhere factory lead times up to 32 weeks; Reichelt lists them (8 December 2026) |
| G6K-2P-Y DC5 (Aratas, formerly Omron), through-hole | K901 | 1 | the through-hole version fits only K901; soldered by hand |
| Skyworks Si5351A-B-GTR | U301 | 1 | scarce; exactly this part, two or three from an authorised distributor |
| CTS 525L25010ITR | X301 | 1 | the TCXO, ±1 ppm; the Würth samples, for the same pads, wait for stock |
| TI UCC27282DR | U701 | 1 | new in v0.3, instead of the TC4428COA; the 25 W board has it too: buy two |
| TI LM63610DQPWPRQ1 | U107 | 1 | the front buck, automotive grade, HTSSOP-16 with exposed pad |
| Toroids: Micrometals T68-6, T37-6 and T50-2, Fair-Rite 5961000301 (FT50-61) and 5943000201 (FT37-43) | PA networks, low-passes, L801, T901 | 4, 9, 3, 1, 1 | from specialist dealers; Amidon sells the same cores |
| KEMET C2220C334J5GACTU | C704 | 1 | 330 nF C0G 50 V in 2220, a special part |
| C0G capacitors in 1206 for 100 V and more | C805, C905, and in the PA networks and low-passes | 30 | soldered by hand; the BOM names a part for each, most of them of Yageo's 1 kV series. |
| 4″ SPI TFT with resistive touch (ST7796S, 480 × 320, for example MSP4021) | J1005 | 1 | not in the BOM: it plugs into the socket. Check pins 10–14 and 3.3 V at pin 1 ([build options](BUILD-OPTIONS.md#display-modules)); measure the first one for the front plate |
| Samtec ESW-114-23-G-S, elevated socket 1 × 14, 13.59 mm | J1005 | 1 | no Würth socket is that high. Samtec had 38 ready to ship on 11 December 2026, DigiKey none; the -T (tin) and -L variants fit the same footprint |

**Order the shared ICs with those of the 25 W board.** On 28 December 2026 DigiKey had none of the Si5351A-B-GTR, the
UCC27282DR, the SC18IS606PWJ, the INA180A1IDBVR, the TLV9062IDR and the 1N5711WS-7-F, some of them until March 2027, and
the LT6231CS8#PBF has a lead time of a year. The [list of the 25 W board](../osw-25w/PROCUREMENT.md#order-now) has them
with their stock, the TCXO, the jacks, the display and its socket too.

Not in the BOM, for the toroids: enamelled copper wire of 0.3, 0.4, 0.5 and 0.7 mm, 5 cm of insulated hook-up wire and
neutral-cure silicone ([winding guide](../WINDING.md#what-you-need)).

The 210 parts whose "Assembly" in the BOM says JLCPCB come with the board
([ordering with assembly](../README.md#ordering-with-assembly-at-jlcpcb)): the resistors in 0805, the X7R and X5R
capacitors, five values of C0G, the small diodes and transistors and the relays above. For every other line: upload the
BOM to the BOM tool of a distributor (Mouser, DigiKey), which shows the stock of each line. Changed on 28 December 2026,
so use a BOM of that date or later: U701 is a UCC27282DR, Q701 an IRLML0030TRPBF like Q702, U804 (SN74LVC1G17DBVR) and
D702 (SMAJ15A) are new, standard parts come before Würth's, and L701 is a Bourns SRR1260-121K (the SRR1260-121M named
before does not exist). Changed before, on 21 December 2026: D101, D103 and D701 are SSA34-E3/61T (second source Diodes
B340A-13-F, both SMA), U702 is an INA180A1IDBVR, and L901 (Murata LQH32CN101K23L) is new.

### Würth parts still to order

Every part whose first source is Würth and that the samples do not cover, from the BOM of 28 December 2026. "On v0.3"
counts the fitted parts of one board, "Two boards" doubles it, as the samples did. For a second board add one 744762310A
(the samples have no spare). Until that day the list was much longer: the resistors, the ceramic capacitors and the TVS
diodes come from other makers now, most of them with the board from JLCPCB, and the box header J903 from TE Connectivity.

| Würth number | Part | On v0.3 | Two boards |
|---|---|---|---|
| 74438357047 | WE-MAPI 4.7 µH, 4 × 4 mm (L102, front buck) | 1 | 2 |
| 691214110002 | WR-TBL terminal, 2 pins, 3.50 mm, 8.5 mm high (J102, J1006) | 2 | 4 |
| 970170321 | WA-SSTII standoff M3 × 17 mm, hex 5.5 mm, female at both ends (the display, at H3, H5, H7 and H8; not in the BOM) | 4 | 8 |
