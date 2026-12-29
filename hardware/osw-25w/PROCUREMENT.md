# Procurement of the first board

Which parts of OSW v0.4 (25 W) are on hand or on their way. The first parts were ordered on 8 December 2026 for the
whole development board v0.1, DNP lines included; on 10 December 2026 it became OSW v0.2, and on 21 December 2026 the
owner decided to order the 25 W board first. **It is the board that gets built, and one of it** (28 December 2026): only
the samples from Würth Elektronik are meant for two, and parts that only the [5 W board](../osw-5w/PROCUREMENT.md) needs
are not ordered. "First build" counts the fitted parts of the [BOM](osw-bom.csv) in the first build (the receiver on
every band, the transmitter on 20 m and on 11+10 m), "Full build" adds the transmitter stages of 80 and 40 m ([build
options](BUILD-OPTIONS.md)); the accessory port, the loudspeaker amplifier, the internal microphone, the fallbacks and
the snubber come on top if they are wanted, and "–" marks a part the board does not have. Update a line when parts are
ordered or arrive. Notes per part: [ordering notes](README.md#bill-of-materials).

## Samples from Würth Elektronik

Requested in December 2026, for the whole board v0.1, mostly two of each (one board and a spare, or two boards);
744762310A has no spare. Eight of them are not on the board ("–"): the shield frame and cover, the 2.0 × 1.6 mm TCXO,
the SMA jack and the two 5.08 mm terminals, which went with v0.2, and the two WE-PD inductors of the envelope filter of
v0.1 and v0.2 (since v0.3 WE-HCI for 25 W). Checked against the BOM of v0.3 on 22 December 2026 (v0.4 has the same
parts): every other line and its count matches, the same in both builds; D904 is on the board but not fitted, as the accessory port is optional (22 December
2026). Since 28 December 2026 Würth is the second source of some of these lines (C101, C1011, D904, the ferrite beads,
X301, the buttons): when the samples come, nothing has to be bought for them.

| Würth number | Part | On the board | On v0.4 | Samples | Status |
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

## The order list

What to buy for the first build, in two parts: what to order now, and what with the board. Worked out on 28 December
2026 with the stock and the prices of that day, read on the product pages of DigiKey.de and Reichelt.de. "≈" marks an
undated search result or an estimate. Prices are in euros without VAT. Mouser does not answer scripts, so its stock is
not here: upload the BOM to its BOM tool. "Order" is for one board, with a spare of what is small, scarce or cheap.

**The shipping decides how one board is ordered.** Mouser ships free from 75 € (since April 2026; below it 25 €),
DigiKey from 50 € (below it 18 €). So whatever comes from Mouser goes into one order now, together with six common ICs
that take it over the limit, and everything from DigiKey into one order with the board.

### Order now

A part stands here for one of three reasons; only the six ICs that end the Mouser order are there for its shipping.
**Print:** it has to lie on the [print at 1:1](osw-print-1to1.pdf) before the board is ordered ([what to
check](LAYOUT.md#check-before-ordering)). **Coil:** the [first coil](../WINDING.md#try-the-numbers-on-one-coil-first)
has to be measured before the others are wound. **Scarce:** DigiKey had none that day, or the maker quotes half a year
and more.

| Part | On the board | First build | Full build | Order | Each | Stock | Why now |
|---|---|---|---|---|---|---|---|
| **Mouser** | | | | | | | |
| TI LMG1020YFFR | U831, U841; U811 and U821 in the full build | 2 | 4 | 3 | 5.22 | DigiKey 0, TI 0 | Scarce. The gate driver of each stage, DSBGA with six balls at 0.4 mm: reflow only (hot air or oven), no iron |
| Skyworks Si5351A-B-GTR | U301 | 1 | 1 | 2 | 2.26 | DigiKey 0, 2,500 due on 4 January | Scarce. Exactly this part |
| TI UCC27282DR | U701 | 1 | 1 | 2 | 2.60 | DigiKey 0 until 16 March | Scarce |
| NXP SC18IS606PWJ | U1003 | 1 | 1 | 1 | 4.89 | DigiKey 0 until 11 February | Scarce. Farnell has it as 3941722 |
| TI INA180A1IDBVR | U702 | 1 | 1 | 2 | 0.53 | DigiKey 0 until 8 February | Scarce |
| TI TLV9062IDR | U1001 | 1 | 1 | 2 | 1.29 | DigiKey 0 until 15 February | Scarce |
| Diodes 1N5711WS-7-F | D902, D903 | 2 | 2 | 5 | 0.25 | DigiKey 0, lead time 52 weeks | Scarce |
| Analog Devices LT6231CS8#PBF | U403 | 1 | 1 | 1 | 7.26 | DigiKey 1,019 | Lead time 52 weeks |
| Nexperia PSMN7R5-30YLDX | Q701, Q702 | 2 | 2 | 4 | 1.15 | DigiKey 12,013 | Lead time 99 weeks. Its values in the simulation come from listings: look into the data sheet once |
| G6K-2P-Y DC5 (Aratas, formerly Omron), through-hole | K901 | 1 | 1 | 1 | ≈ 4 | | Print. The through-hole version fits only K901; soldered by hand |
| Same Sky SJ1-3524N and SJ1-3523N | J1002, J1004; J1003 | 2, 1 | 2, 1 | 2, 1 | 1.06, 1.10 | DigiKey 7,565 and 229,688 | Print |
| TE Connectivity 5103308-1 | J903, not fitted | 0 | 0 | 1 | ≈ 1.30 | | Print only; it goes in once an accessory comes |
| Fair-Rite 5943000201 (FT37-43) | T901 | 1 | 1 | 2 | ≈ 0.25 | Mouser ≈ 100,000 | The core of the coupler, also at box73.de for 1 € |
| TI PCM3060PWR, LM63610DQPWPRQ1, ADS1115IDGSR | U501; U107; U204 | 1, 1, 1 | 1, 1, 1 | 1, 1, 1 | 6.29, 4.25, 6.51 | DigiKey 8,947; 1,499; 21,854 | Not scarce: with the next row they take the order over 75 € |
| Raspberry Pi SC1631 (Pico 2), TI TCA9555PWR, Toshiba TBD62083AFWG,EL | U201; U203; U205 | 1, 1, 1 | 1, 1, 1 | 1, 1, 1 | 5.62, 2.25, 1.75 | DigiKey 17,793 (Pico 2), 1,725 (TBD62083) | The same |
| **Reichelt** | | | | | | | |
| Micrometals T68-2, T68-6, T106-6 (Amidon sells the same cores) | the RF chokes, the low-passes, L1121 | 5, 9, 1 | 7, 9, 2 | 6, 10, 1 | 0.83, 1.18, 3.78 | all in stock | Coil; the first one to be wound is the T106-6 |
| Block CUL 100/1,00 and CUL 100/0,75: enamelled copper wire, solderable, reels of 11 and 20 m | L1121 and L1131; the low-passes and the RF chokes | | | 1 each | 7.39, 7.44 | both in stock | Coil. Not in the BOM. The 0.75 mm wire takes the place of the 0.7 and the 0.8 mm of the [winding guide](../WINDING.md#what-you-need), which also names the 16 cm of thin wire, the hook-up wire and the silicone |
| MPE 087-1-020, pin header 1 × 20, 2.54 mm | U201 | 2 | 2 | 2 | 0.28 | in stock | Print. Not in the BOM: the Pico 2 comes without pins ([how it is fitted](../README.md#the-parts-soldered-by-hand)) |
| Cimco 192600, M3 washers, a pack of 100 | the heat sink | 5 | 5 | 1 pack | 1.84 | in stock | Not in the BOM |
| **Others** | | | | | | | |
| M3 × 6 screws of steel, a pack of 25 | the heat sink, the display's standoffs, the case | 19 | 19 | 1 pack | ≈ 3 | a hardware shop | Not in the BOM: five for the heat sink, four for the standoffs of the display, ten for the board in its [printed case](../CASE.md#what-else-it-needs), whose loudspeaker takes four more. Würth's M3 screws are nylon |
| Micrometals T106-17 | L1131 | 1 | 1 | 0 | ≈ 5 | [below](#the-core-t106-17) | Not needed: an [air coil](../WINDING.md#l1131-without-the-t106-17) of the 1.0 mm wire takes its place |
| Fischer Elektronik SK 04 37,5 SA | HS801 | 1 | 1 | 1 | ≈ 6.75 | RS (189-8842) ≈ 60 | Print. The heat sink, 37.5 mm long; cut M3 threads into its base at the five spacers ([heat path](../../sim/pa/README.md#heat-path-at-25-w)) |
| Samtec ESW-114-23-G-S, elevated socket 1 × 14, 13.59 mm | J1005 | 1 | 1 | 1 | 3.98 $ | Samtec 38 | Print. No Würth socket is that high. Samtec sells single ones and gives samples, DigiKey sells 15 at least; the -T (tin) and -L variants fit the same footprint |
| 4″ SPI TFT with resistive touch (ST7796S, 480 × 320, for example MSP4021) | J1005 | 1 | 1 | 1 | ≈ 15 | eBay, AliExpress | Print. Not in the BOM: it plugs into the socket. Check pins 10–14 and 3.3 V at pin 1 ([build options](BUILD-OPTIONS.md#display-modules)); measure the first one for the front plate |

Together about 150 €, of which Mouser 83 € and Reichelt 38 €; the parts from Würth Elektronik
[below](#würth-parts-still-to-order) are free samples.

### The core T106-17

The one core that is hard to find, so it is not on the list, and the board does not need it: **three turns of the 1.0 mm
wire, wound on an 11 mm drill, stand in the same two holes** and lose as little (0.66 against 0.63 W at 25 W,
[sim/pa](../../sim/pa/README.md#air-core-series-inductors-at-25-w)). How to wind the coil: [winding
guide](../WINDING.md#l1131-without-the-t106-17).

If you want the core: on 28 December 2026 Reichelt, box73.de and Kits and Parts did not list it, and RF-Microwave
(Italy) was sold out until 21 May 2027 (4.10 €, minimum order 30 €). Profi-Electronic (amidon.de, Germany, no minimum
order) lists it, a German dealer had it on eBay for 6 €, and Amidon in the USA sells it for 4.20 $.

### Order with the board

Everything else that the BOM marks "by hand": 43 lines, about 80 €, all from DigiKey, once the reviews are through.
Upload the BOM to its BOM tool, which shows the stock of each line. Use a BOM of 28 December 2026 or later: D101, U701
(TC4428), the BS170 and the FT50-61 of v0.2 are gone, and so is the KEMET C2220 of v0.2's envelope filter (C704 is a
film capacitor now).

- **EPC2052** (Q831, Q841; Q811 and Q821 in the full build): only DigiKey sells it, 45,025 that day. A bare die with
  nine solder bumps (BGA, 1.5 × 1.5 mm): reflow only (hot air or oven), no iron. Ten cost 15.39 €, five 12.00 €: enough
  to practise.
- **X301, the CTS 525L25010ITR** (TCXO, ±1 ppm): 687 that day, with a lead time of 21 weeks. The two Würth samples, for
  the same pads, wait for stock.
- **820 pF, Yageo CC1206JKNPOCBN821** (C1201, C1204, C1212, C1213): 201 that day, with a lead time of 20 weeks. If they
  are gone, the KEMET C1206C821JDGACTU is the same: C0G, 1 kV, 1206.
- **The plug of the supply cable,** not in the BOM: Same Sky PP3-002A, 5.5/2.1 mm, 6 A, 20 V. A common plug, the Lumberg
  1633 02, is rated 3 A, and a 25 W carrier draws 2.7 A from 13.8 V, 3.0 A from 12 V.
- **Q101** is IPD50P04P4L11ATMA2 (7,864 at DigiKey) in the BOM since 28 December 2026. Infineon has discontinued …ATMA1
  (PD_219_24, last order 31 December 2024), the same IPD50P04P4L-11 under its old number.
- **C0G capacitors in 1206** for 200 V and more (C905, the PA networks and the low-passes; 27 in the first build, 42 in
  the full build): the BOM names a part for each, most of them of Yageo's 1 kV series. Those of the first build were all
  in stock at DigiKey that day, the 820 pF with 201 pieces (above), the others with 854 (10 pF) to 69,599 (330 pF). Ten
  of a value cost little more than five, 1.40 to 5.50 €.
- **R901 and R902 as Bourns CRM2512-FX-24R0ELF** (24 Ω, thick film, 2 W, 6,989 at DigiKey), the second source of the
  BOM: of the first, Yageo's RC2512FK-0724RL, DigiKey had none, 4,000 were overdue since 21 December.
- Not short: PA2512FKE7W0R02E 680, C3216C0G2J472J085AA 1,285, LQH32CN101K23L 5,337, SN74CBT3253CDR 4,050,
  C1206C479C2GACTU 9,770, the regulators between 4,806 and 164,660.

Not in the BOM, for the heat sink: one Würth WE-TGF 40115005 gap pad (0.5 mm, 5 W/(m·K)), cut into four pieces of
4 × 4 mm for the dies, and five M3 × 6 screws with washers for MP801–MP805. For the case: ten M3 screws from above and
four M3 × 6 from below for the standoffs of the display ([figure](README.md#fastening-in-the-case)). The
[printed case](../CASE.md#what-else-it-needs) takes M3 × 6 for the ten, and needs heat-set inserts, seven countersunk
screws, four feet and later a loudspeaker besides.

The 201 parts whose "Assembly" in the BOM says JLCPCB come with the board ([ordering with
assembly](../README.md#ordering-with-assembly-at-jlcpcb)): the resistors in 0805, the X7R and X5R capacitors, five
values of C0G, the small diodes and transistors, and the ten band relays G6K-2F-Y DC5 (Aratas, formerly Omron; K1121,
K1131, K1201–K1231, K1301–K1331; K1101 and K1111 come in the full build). Check the stock of the relay (LCSC C47190)
before the order: elsewhere it had factory lead times of up to 32 weeks.

### Würth parts still to order

Order these now as well: the terminals, the spacers and the standoffs lie on the print. They are every part whose first
source is Würth and that the samples do not cover, from the BOM of 28 December 2026. "Two first builds" doubles the
first build, as the samples did; one is enough for the board. For a second board add one 744762310A (the samples have no
spare). Until that day the list was much longer: the resistors, the ceramic capacitors and the TVS diodes come from
other makers now, most of them with the board from JLCPCB.

| Würth number | Part | First build | Full build | Two first builds |
|---|---|---|---|---|
| 890273326007CS | film capacitor 1.5 µF 250 V, polypropylene, 26.5 × 7 mm (C704, envelope filter) | 1 | 1 | 2 |
| 890273425001CS | film capacitor 330 nF 250 V, polyester, 18 × 5 mm (C705, envelope filter) | 1 | 1 | 2 |
| 9774010960R | WA-SMST spacer, 1 mm, 3.3 mm hole, through-hole (MP801–MP805 under the heat sink) | 5 | 5 | 10 |
| 691214110002 | WR-TBL terminal, 2 pins, 3.50 mm, 8.5 mm high (J102; one more for J1006, once a loudspeaker is fitted) | 1 | 1 | 2 |
| 74438357047 | WE-MAPI 4.7 µH, 4 × 4 mm (L102, front buck) | 1 | 1 | 2 |
| 74435582200 | WE-HCI 22 µH, size 2212, about 12 mm high (L701, envelope filter) | 1 | 1 | 2 |
| 74435571500 | WE-HCI 15 µH, size 1890, about 9 mm high (L702, envelope filter) | 1 | 1 | 2 |
| 970170321 | WA-SSTII standoff M3 × 17 mm, hex 5.5 mm, female at both ends (the display, at H3, H5, H7 and H8; not in the BOM) | 4 | 4 | 8 |
| 40115005 | WE-TGF gap pad, 0.5 mm (under the heat sink; not in the BOM) | 1 | 1 | 1 |
