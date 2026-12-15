# OpenShortWave – Architektur v1 (Arbeitsstand)

> Stand: 15. Dezember 2026 · baut auf [00-recherche-und-konzept.md](00-recherche-und-konzept.md) auf.
> **Ändert die dortige Empfehlung:** Die Lizenzen werden **freizügig**.
> **Sendeprinzip entschieden (2. 12. 2026): Polar**, Grundlage [02-polar-simulation.md](02-polar-simulation.md).
> **Bänder (4. 12. 2026): 80, 40, 20 und 10 m auf der Platine**, als Bandbank mit Relais statt steckbarer
> Bandmodule (Kap. 4.7).
> **Bedienung und Zubehörbuchse (5. 12. 2026):** keine Bedienteil-Platine; Display-Anschluss, Lautsprecherverstärker
> und eine Zubehörbuchse für eine externe Endstufe auf der Hauptplatine (Kap. 4.8, 4.11).
> **Review (6. 12. 2026):** Messabgriff 14 dB tiefer (Kap. 4.6), Frequenzplan des Si5351 für 10 m (Kap. 4.1),
> Codec-Takt (Kap. 4.3, offen), 5-V-Regler beim Senden (Kap. 4.10), Akkuzahlen (Kap. 6). Kap. 2 und 4 beschreiben
> die Baugruppen wie auf OSW v0.2 ([hardware/](../../hardware/)); Kap. 3 ist der Vergleich von vor der Simulation.
> **Bauteilprüfung (7. 12. 2026):** Relaistreiber TBD62083A statt des abgekündigten ULN2803A (Kap. 4.7), QSD und
> QSE mit dem SN74CBT3253C (Kap. 4.2), der Si5351A-B-GTR bleibt (Kap. 4.1); Bestellhinweise in
> [hardware/README.md](../../hardware/README.md#bill-of-materials).
> **TCXO und erster Aufbau (8. 12. 2026):** X302 bekommt Würths IQXT-604, C304 hat 100 nF (Kap. 1); die erste
> Platine lässt den Hybrid, die Display- und Lautsprecherbeschaltung und die Zubehörbuchse weg (Kap. 4.4, 4.8, 4.11).
> **Zubehörbuchse (14. 12. 2026):** ein 2 × 5-Wannenstecker vorne rechts für ein Flachbandkabel zu einer externen
> Endstufe (+5 V, I²C, TR); Cinch-Buchse und Klemme an der Rückkante fallen weg (Kap. 4.11, 5.1, 5.3).
> **Antennentuner (8. 12. 2026):** ein automatischer Tuner als drittes Modul des Stapels, Konzept in Kap. 5.2 und
> 5.3, durchgerechnet in [sim/tuner](../../sim/tuner/README.md): binäre Stufen, bistabile Relais, Versorgung aus der
> Zubehörbuchse.
> **OSW v0.2 (10. 12. 2026):** Die Produktplatine bestückt alles. Der Hybrid-Pfad fällt weg (der Tag
> `devboard-v0.1` behält ihn), der Codec-DAC treibt das Audio, ein vom Pico zwischen die Bänder getakteter
> Schaltregler versorgt die Front-Schienen, das Display ist ein 4″-Modul mit resistivem Touch in einer Buchsenleiste,
> und X301 ist der TCXO in 3,2 × 2,5 mm (Kap. 1, 4.4, 4.8, 4.10).
> **Geroutet (15. 12. 2026):** OSW v0.2 ist geroutet und geprüft, die Gerber-Dateien liegen zum Bestellen bereit;
> gebaut ist noch nichts (Kap. 12).
> **Arbeitsfassung (Deutsch).** Öffentliche Fassung auf Englisch: [../01-architecture.md](../01-architecture.md);
> Ergebnisse: [README](../../README.md) und [../02-polar-simulation.md](../02-polar-simulation.md).

---

## 1. Entscheidungen

| Thema | Entscheidung | Begründung / Bemerkung |
|---|---|---|
| Bänder | **80, 40, 20 und 10 m** auf einer Platine (4. 12. 2026), seit OSW v0.2 alle vier bestückt (10. 12. 2026) | feste Bandbank mit Klasse-E-Netzwerk, Tiefpass und Bandpass je Band, mit Relais umgeschaltet: keine Steckverbinder im HF-Weg und weniger Fehlerquellen als steckbare Bandmodule. 11 m nur Empfang, Senden gesperrt (Kap. 4.7) |
| Betriebsarten v1 | **SSB** Pflicht; **CW** und **FT8/Digimodes über USB**, wenn ohne Mehraufwand | alles reine Firmware |
| AM / FM | kommen später (Roadmap); die Hardware wird von Anfang an dafür ausgelegt | Kap. 7 |
| Sendeprinzip | **Polar** (2. 12. 2026): Schalt-Endstufe mit Hüllkurvenwandler. Den Takt liefert der Si5351. Die Hybrid-Teile (QSE, Begrenzer, Umschalter) waren auf v0.1 eine Bestückungsoption; OSW v0.2 lässt sie weg (10. 12. 2026) | weniger Hardware, kein Kühlkörper, weniger Wickeln, Qualität aus der Software ([02](02-polar-simulation.md) §5). Trägt der Si5351 die Phase am Messplatz doch nicht, hat der Tag `devboard-v0.1` den Hybrid |
| Bedienung | **eigenständig** (Display, Drehgeber, Lautsprecher, Mikrofon) **und über USB** (Audio + CAT) | |
| Aufbau | SMD bestücken lassen (JLCPCB), bedrahtete Teile und Spulen selbst | Spulen wickeln ist ok |
| Leistung | **5 W** im Gerät; **25-W-Endstufe** als eigenes Modul, die von Anfang an mitentwickelt wird: im Format des Geräts, unter das Gerät gestapelt oder im eigenen Gehäuse (6. 12. 2026); 100 W verworfen | Kap. 5.1 |
| Antennentuner | ein **automatischer Tuner** als Modul unter dem Gerät oder unter der PA25 (Konzept, 8. 12. 2026): L-Glied in binären Stufen mit bistabilen Relais für 25 W, abgestimmt vom Gerät, versorgt aus der Zubehörbuchse | Kap. 5.2 |
| Versorgung | 9–16 V; Ziel ist Akkubetrieb, empfohlen 4S LiFePO4 (6. 12. 2026); die vollen 5 W brauchen ≈ 12,5 V am Eingang | Kap. 6 |
| Lizenzen | freizügig: **CERN-OHL-P-2.0** (Hardware), **MIT** (Firmware), **CC BY 4.0** (Doku) | MIT-Code aus uSDX und Pi Pico Rx bleibt nutzbar; **keinen GPL-Code** übernehmen |
| Zielgruppe | Funkamateure weltweit | |
| Doku-Sprache | öffentlich **Englisch** (README, Forschungsbericht, Diagramme), Arbeitsdokumente **Deutsch** (`docs/de/`) | 2. 12. 2026 |
| Repo | **OpenShortWave**, [github.com/TechnikWeber/OpenShortWave](https://github.com/TechnikWeber/OpenShortWave) | 2. 12. 2026 |
| Folgebänder, Display, Akku, Bauform | Vorschläge aus §13 angenommen: 40 m und 10 m als nächste Bänder (seit 4. 12. 2026: 80, 40, 20 und 10 m auf der Platine), TFT, Akku als späteres Modul (Hauptplatine akkutauglich), Bauform nach Kap. 8 | pauschale Zustimmung am 2. 12. 2026 |
| Bandumschaltung | **Relais** (G6K-2), je eines für Klasse-E-Netzwerk, Tiefpass und Bandpass eines Bandes; keine Lötbrücken für Ein-Band-Aufbauten (4. 12. 2026) | ein Relais je Tiefpass reicht: ≈ 0,09 pF von Kontakt zu Kontakt, die vier Tiefpass-Relais zusammen ≈ 0,35 pF von den ≈ 1 pF, die die Filter vertragen (Kap. 4.7) |
| Kühlung und Schutz der Endstufe | **kein Kühlkörper**; die Firmware hält die Drain-Spitze mit einer V_ENV-Grenze je Band aus dem gemessenen SWR bei höchstens 54 V und die mittlere Verlustleistung der Stufe bei höchstens 1,5 W; U803 an den Transistoren als Rückfallebene (4. 12. 2026) | an einer angepassten Antenne verliert jeder BS170 höchstens 0,4 W (≈ 100 °C Sperrschicht bei 40 °C Umgebung). Ein langer Träger in eine Fehlanpassung würde sie überhitzen; SSB erreicht die Grenze nie (Kap. 4.6) |
| Ringkerne und Layout | **stehende Ringkerne**, beide Wicklungsenden auf Pads unter dem Kern; Platine 225 × 120 mm; Drain-Leiterbahnen 0,6 mm (4. 12. 2026) | die Bank passt in 120 mm Tiefe über die Endstufen-Netzwerke; wenig Drain-Kupfer hält die Drain-Kapazität im Budget von 10 m |
| Bedienteil | **keine Bedienteil-Platine** (5. 12. 2026): eine Platte über der Hauptplatine, der Gehäusedeckel, hat das Fenster für das Display; Drehgeber und Taster ragen hindurch. Auf der Hauptplatine: eine 14-polige Buchsenleiste für SPI-TFTs, ein Klasse-AB-Lautsprecherverstärker, ein internes Elektret. Seit v0.2 (10. 12. 2026) ein 4″-Modul (ST7796S, 480 × 320) mit resistivem Touch über eine I²C-SPI-Brücke, seit 11. 12. 2026 auf 17-mm-Abstandsbolzen und einer erhöhten Buchsenleiste: sein Glas liegt über den Ringkernen, die Platte ist eben | eine Platine und ein Flachbandkabel weniger; ein Klasse-D-Verstärker würde neben dem Empfänger schalten (Kap. 4.8) |
| Zubehörbuchse | **2 × 5-Wannenstecker für ein Flachbandkabel: I²C hinter einem TCA4307, +5 V und TR, jedes Signal zwischen zwei Masseadern**, vorne rechts (14. 12. 2026; bis dahin Cinch-Buchse zum Tasten und 4-polige Klemme an der Rückkante) | ein Kabel zur PA25 oder zum Antennentuner, die HF über ihr eigenes BNC-Kabel; die Banddaten über I²C sind unser eigenes Format (Kap. 4.11, 5) |
| Teilenummern | **Würth zuerst** (5. 12. 2026): Würth Elektronik, wo Würth das Teil herstellt, das Standardteil daneben. Widerstände und Kondensatoren ohne Würth-Teil bleiben generisch (Wert, Bauform, Spannung); alle anderen Teile nennen ein Standardteil | die generischen Passiven werden beim Bestellen gewählt, von LCSC für eine Bestückung bei JLCPCB oder aus dem Sortiment |
| TCXO | **X301, 3,2 × 2,5 mm: Würth 830410011101 (IQD IQXT-604)**, zweite Quelle CTS 525L25010ITR (10. 12. 2026); v0.1 hatte den IQXT-602 in 2,0 × 1,6 mm und den Footprint in 3,2 × 2,5 mm als Option | Würths TCXOs kommen von IQD und haben in 2,0 × 1,6, 2,5 × 2,0 und 3,2 × 2,5 mm dieselben Daten ([Datenblätter](../../hardware/datasheets/)); IQD nennt nur Maximalwerte. 3,2 × 2,5 mm ist die verbreitetere Größe, mit mehr zweiten Quellen |
| Prototyp | **Entwicklungsplatine v0.1** statt Steckbrett-Prototyp und Sender-Testplatine: Empfänger, Polar-Sender und Hybrid-Option auf einer testbaren Platine mit Trennstellen und Messpunkten; vorher ein Abend **Si5351-Schnelltest**. Seit 10. 12. 2026 ist die Platine **OSW v0.2**, die Produktplatine: alles bestückt, kein Hybrid-Pfad | 3. und 10. 12. 2026; Schnelltest: [firmware/si5351-quicktest](../../firmware/si5351-quicktest/) |
| Audio | **der Codec-DAC** treibt Kopfhörer und Lautsprecher (10. 12. 2026), statt PWM aus GP20 | der DAC ist frei, seit der Hybrid weg ist; GP4 taktet den Front-Schaltregler (Kap. 4.8) |
| Front-Versorgung | **Synchron-Schaltregler LM63610-Q1** für +5VF, vom Pico mit 150 MHz ÷ 70 = 2,1429 MHz getaktet (10. 12. 2026); der Linearregler L78M05 bleibt als unbestückter Ersatz | seine Oberwellen fallen zwischen die Bänder; Lautsprecher und Hintergrundbeleuchtung belasten die 5 V des Geräts nicht und heizen sie nicht auf (Kap. 4.10) |

---

## 2. Gesamtarchitektur

```
EMPFANGEN
  Antenne → Koppler → Tiefpass ──→ T/R-Relais → Bandpass ──→ QSD ─────────→ 2 × OPV ──→ Codec-ADC ──→ RP2350
                      (Bandbank)   (K901)       (Bandbank)   (74CBT3253C)   (I und Q)    (PCM3060)     (Pico 2)
                                                                ↑ Si5351 CLK0 (4·f) → 74LVC74A ÷4 (0/90/180/270°)

SENDEN, POLAR
  RP2350 ── Phase per I²C (PIO, ≈ 1 MHz, 16 kS/s) ──→ Si5351 CLK2 (f) → 74ACT244 → Klasse-E-Endstufe, 3 × BS170
         ── PWM 384 kHz → TC4428 → Halbbrücke → LC-Filter ──→ V_ENV, die Versorgung der Endstufe
  Endstufe → Klasse-E-Netzwerk des Bandes → T/R-Relais → Tiefpass → Koppler → Antenne

SENDEN, HYBRID (nur v0.1, als Bestückungsoption)
  Codec-DAC (I, Q) → QSE (74CBT3253C, Si5351 CLK1 = 4·f) → Begrenzer TLV3501 → Umschalter U801 → dieselbe Endstufe

DRUMHERUM
  Abgriff R908–R911  beim Senden misst der Empfänger den eigenen Sender: die Selbstkalibrierung (Kap. 9)
  RP2350             USB (Audio, CAT, Firmware-Update) · Display-Buchse, Drehgeber, Tasten, Lautsprecher, Mikrofon
                     Zubehörbuchse für eine externe Endstufe · PA-Strom, Eingangsspannung, Temperatur, V_ENV (ADS1115)
  Front-Versorgung   LM63610-Schaltregler, vom Pico zwischen die Bänder getaktet → +5VF, +3V3F (Lautsprecher, Display)
  Versorgung         9–16 V: Netzteil, Akku oder USB-C-PD-Powerbank
```

So ist OSW v0.2 aufgebaut. Vor der Simulation war der Sender linear: Codec-DAC, QSE, Vorstufe,
Treiber und eine Klasse-AB-Endstufe mit 2 × IRF510. Kap. 3 vergleicht beide, und
[02-polar-simulation.md](02-polar-simulation.md) erklärt, warum Polar gewonnen hat.

---

## 3. Polar und linear im Vergleich (Stand vor der Simulation)

> Die Simulation in [02-polar-simulation.md](02-polar-simulation.md) hat einige Punkte dieser Tabelle präzisiert:
> Die Fehlerquellen von Polar sind dort einzeln beziffert, und mit Selbstkalibrierung erreicht Polar rechnerisch
> −43 bis −51 dBc IMD3. Beim Senden von Sprache braucht Polar nach grober Abschätzung nur etwa ein Fünftel des Stroms.

| | Polar | Linear |
|---|---|---|
| Zusätzliche Hardware | Amplitudenmodulator | QSE (zweiter 74CBT3253), I/Q-DAC, Vorstufe, Treiber, lineare Endstufe (≈ 20 Teile mehr, 2–3 Übertrager) |
| Wirkungsgrad der Endstufe | ≈ 85 % | ≈ 50 % → kleiner Kühlkörper |
| Abgleich | schnelle Phasenupdates des Si5351, Laufzeitabgleich, Vorverzerrung | Ruhestrom (automatisch geregelt, kein Trimmer), I/Q-Balance (automatisch) |
| Fehlerbilder | schwer zu durchschauen (Timing, AM/PM) | klassisch messbar, von vielen OMs verstanden |
| Betriebsarten | jede braucht eigene Kniffe | SSB, CW, AM, FM und Digital laufen alle über denselben I/Q-Pfad |
| 25 W | eigene, aufwendige Hüllkurvenstufe | einfach eine weitere lineare Stufe |
| Bänder | Endstufe bandabhängig abgestimmt | Endstufe breitbandig, nur die Filter hängen vom Band ab |

Mehrkosten gegenüber Polar mit Si5351: etwa 4–6 € und ein kleiner Kühlkörper (Aufschlüsselung je Variante in
[02-polar-simulation.md](02-polar-simulation.md) §5).

---

## 4. Baugruppen

### 4.1 Synthesizer
- **Si5351A-B-GTR** (MSOP-10, 3 Ausgänge), **25-MHz-TCXO** (X301). Genau diesen Typ bestellen, bei einem
  autorisierten Händler: Der Si5351A-B-GT in Stangen ist abgekündigt, andere Endungen sind QFN oder kommen
  vorprogrammiert. Der Nachbau MS5351M hat dieselben Pins und springt nur ein, wenn kein Si5351 zu bekommen ist
  (7. 12. 2026).
- **CLK0 = 4·f_RX** → 74LVC74A (Johnson-Zähler, ÷4) → Steuerleitungen des QSD. Die Phasen 0/90/180/270° stimmen
  durch die Logik exakt.
- **CLK1** ist seit v0.2 frei; auf v0.1 taktete er den QSE der Hybrid-Option (4·f_TX über einen zweiten
  74LVC74A).
- **CLK2 = f_TX:** der Träger des Polar-Senders. Der RP2350 schreibt seine Phase 16 000-mal pro Sekunde per I²C
  ([02-polar-simulation.md](02-polar-simulation.md) Kap. 4); ein Abzweig über 470 Ω (CLK_MON) lässt den Pico ihn zählen.
- Vorteile:
  - Empfangs- und Sende-LO sind **getrennt**. Das ermöglicht Split-Betrieb, CW-Ablage und Kalibrieren mit Frequenzversatz.
  - Es funktioniert auf allen Bändern von 160 bis 10 m (4·1,8 = 7,2 MHz bis 4·29,7 = 118,8 MHz) ohne VCO-Tricks.
- Der Teiler ist ein 74LVC74A, laut TI-Datenblatt bis 150 MHz bei 3,3 V und −40 bis 85 °C spezifiziert: Die
  118,8 MHz für 10 m liegen darin.
- **Frequenzplan** (Review vom 6. 12. 2026): Die MultiSynth-Teiler des Si5351 teilen nur bis 112,5 MHz gebrochen
  (Teiler ≥ 8 bei höchstens 900 MHz PLL); darüber sind nur die geraden ganzzahligen Teiler 4 und 6 erlaubt. Der
  Empfangs-LO für 10 m (4 × 28,125–29,7 MHz = 112,5–118,8 MHz) läuft deshalb mit MultiSynth 6 bei 675–712,8 MHz
  PLL, und abgestimmt wird über die PLL, mit ihrem gebrochenen Rückkopplungsteiler (Schritte von ≈ 1 Hz auf 10 m).
  Die Firmware macht das auf allen Bändern so: ein gerader ganzzahliger MultiSynth für CLK0, der zugleich den
  geringsten Jitter hat, und die Abstimmung über PLL A. CLK2 läuft an PLL B. Dann verstellt
  das Abstimmen des Empfängers nie den Sender, und die Phasenupdates des Senders verstellen nie den Empfänger; das
  braucht auch die Selbstkalibrierung. Beim Bandwechsel bekommt der MultiSynth einen neuen Teiler und die PLL einen
  Reset; der Empfänger ist in dem Moment stumm. An der Platine ändert sich nichts.

### 4.2 Empfänger
- Bandpass des Bandes (Bandbank, Kap. 4.7) → einseitiger Tayloe-QSD (74CBT3253C) → zwei rauscharme OPV als Differenzverstärker
  für I und Q → Codec-ADC.
- Kein Übertrager am QSD-Eingang, also nichts zu wickeln.
- Der Schalter ist der SN74CBT3253C (7. 12. 2026), TIs pingleicher Ersatz für den abgekündigten SN74CBT3253. Sein
  gemeinsamer Anschluss hat 14 statt 10 pF: Mit dem Bandpass für 10 m kostet das 0,02 dB bei 29,7 MHz, auf den
  tieferen Bändern nichts (Modell aus sim/filters, Detektor als 50 Ω).
- Basisbandbreite mindestens ±20 kHz, damit FM und die Spektrumanzeige später Platz haben.

### 4.3 Codec, und was mit „reicht der ADC des Pico?“ gemeint war
Der Empfänger setzt die HF ins NF-Band um. Danach müssen die beiden NF-Signale I und Q digitalisiert werden.
Der RP2350 hat dafür einen **eingebauten ADC** (12 bit, 500 000 Messungen/s), den z. B. Pi Pico Rx nutzt. Er
kostet nichts, schafft effektiv aber nur ≈ 9 bit, im SSB-Kanal grob 75 dB Dynamik. Steht ein starker Sender
neben einem schwachen, übersteuert der ADC entweder, oder das schwache Signal geht im Rauschen unter. Ein externer
**24-bit-Audio-Wandler** schafft ≈ 95–100 dB und kostet 2–4 €.

**Mit dem linearen Sender ist die Frage erledigt:** Wir brauchen ohnehin einen **DAC**, der beim Senden I und Q
für den QSE erzeugt. Also nehmen wir einen **Codec mit ADC und DAC**. Der eingebaute ADC des Pico misst dann
Mikrofon, Spannung, Strom, SWR und Temperatur.

Achtung: Der Pico 2 führt nur **drei** ADC-Eingänge heraus. Vorschlag: Mikrofon, SWR-Vorlauf und SWR-Rücklauf
direkt; die langsamen Messwerte (Spannung, Strom, Temperatur) über einen Analog-Multiplexer. Alternativ das
Mikrofon über einen Codec mit Mikrofoneingang.

| Codec-Kandidat | Was | Bauform | Bemerkung |
|---|---|---|---|
| PCM1808 + PCM5102A (TI) | ADC 24 bit (≈ 99 dB) + DAC 32 bit (≈ 112 dB) | 2 × TSSOP-20 | zwei Chips, sehr verbreitet, billig |
| PCM3060 (TI) | ADC und DAC, 24 bit | TSSOP-28 | ein Chip, einfach, ohne Mikrofonverstärker |
| TLV320AIC3204 (TI) | ADC und DAC, flexible Signalwege, Mikrofonverstärker | QFN-32 | sparsam (gut für den Akku), viele Funktionen |
| WM8731 (Cirrus) | ADC und DAC, Mikrofon- und Line-Eingang | SSOP-28 | sehr lange am Markt, einfach anzusteuern |

Kriterien: Dynamik, 96 kS/s (für einen Hybrid-Sender DAC mit 192 kS/s, siehe 02 §4.6), Verfügbarkeit,
Stromverbrauch, Preis. **Auf der Platine: der PCM3060**, ADC und DAC in einem Chip am I²C; Mikrofon,
Vor- und Rücklauf gehen an die drei ADC-Eingänge des Pico, die langsamen Messwerte an einen ADS1115.

**Codec-Takt** (Review vom 6. 12. 2026): Den Systemtakt SCKI des PCM3060 liefert GPIO21, ein Taktausgang des
RP2350. Bei 150 MHz kann er 256 × 96 kHz = 24,576 MHz nur mit einem gebrochenen Teiler machen (150/24,576 = 6,10),
dessen Periode zwischen zwei Werten springt: Jitter im ADC. Eine Frequenz der 48-kHz-Familie wie 147,456 MHz kann
die PLL des RP2350 aus ihrem 12-MHz-Quarz nicht erzeugen. Die Möglichkeiten:

| | Systemtakt | SCKI | Abtastrate | Folge |
|---|---|---|---|---|
| A | 150 MHz | ÷ 7 = 21,43 MHz | 83,7 kS/s | sonst ändert sich nichts |
| B | 144 MHz (12 MHz × 120 / 10) | ÷ 6 = 24,0 MHz | 93,75 kS/s | Hüllkurven-PWM ≈ 188 Stufen bei ≈ 383 kHz statt 195 bei 384 kHz; ihre 37. Oberwelle wandert von 14,208 auf ≈ 14,17 MHz; Simulation der Hüllkurve neu prüfen |
| C | 150 MHz | ÷ 6 = 25,0 MHz | 97,66 kS/s | 1,7 % über den 96 kHz, für die der ADC spezifiziert ist |
| B′ | 150 MHz | USB-PLL 48 MHz ÷ 2 = 24,0 MHz | 93,75 kS/s | sonst ändert sich nichts; der PCM3060 als I²S-Master, oder die PIO macht BCK als 150 MHz ÷ 25 |

Am 6. 12. 2026 entschieden: **B′** (zuerst B, am selben Abend B′). Ganzzahlige 24 MHz innerhalb des Datenblatts,
93,75 kS/s bei 256 fs, aus der USB-PLL, die ohnehin mit 48 MHz läuft. Der PCM3060 braucht SCKI, BCK und LRCK aus einer
Frequenzquelle, aber keinen Phasenbezug zwischen ihnen (Datenblatt, „Synchronization with digital audio system“), und
beide PLLs des RP2350 laufen aus seinem 12-MHz-Quarz. Der Systemtakt bleibt bei 150 MHz und die Hüllkurven-PWM bei
195 Stufen. Der ADC des PCM3060 ist I²S-Master und treibt BCK (64 fs = 6 MHz) und LRCK, der DAC läuft als Slave an
denselben Leitungen, wie im Hardware-Modus des Codecs; der Pico liest sie nur. Der Preis: Die Rahmen des Codecs und
die Hüllkurven-PWM kommen aus zwei PLLs, gleich in der Frequenz, aber mit einer Phase, die nach jedem Start neu ist.
Der Hybrid brauchte diese Phase (10 µs Versatz zwischen Hüllkurve und Phase ergeben schon IMD bei −60 dBc, 02 Kap.
4.2); im Polar-Sender von v0.2 kommen Hüllkurve und Phase beide aus dem Systemtakt, und der DAC trägt nur das Audio.
Die USB-PLL muss laufen, solange der Codec läuft.

### 4.4 Sender (Exciter)
- **Polar** ([02-polar-simulation.md](02-polar-simulation.md) Kap. 5): Si5351 CLK2 erzeugt den
  Träger und trägt die Phase; der RP2350 schreibt sie 16 000-mal pro Sekunde per I²C, getaktet von der PIO, mit
  Updates mittig auf den Nullstellen der Hüllkurve und einer Projektion (02 Kap. 4). Die Hüllkurve kommt aus einer
  mittig ausgerichteten PWM mit 384 kHz (≈ 195 Stufen bei 150 MHz) → TC4428 → Halbbrücke → LC-Filter 4. Ordnung →
  V_ENV, die Versorgung der Endstufe ([sim/pa](../../sim/pa/README.md)).
- **Hybrid, nur auf v0.1:** Codec-DAC (I, Q) → OPV-Puffer → QSE (eigener 74CBT3253C an CLK1) → Begrenzer
  TLV3501 → Umschalter U801 → dieselbe Endstufe, mit V_ENV wie bei Polar. Der Begrenzereingang braucht bei 5 W
  ≥ 63 dB Entkopplung von der Endstufe (02 Kap. 4.9). OSW v0.2 lässt ihn weg (10. 12. 2026); der Tag
  `devboard-v0.1` behält ihn, falls der Si5351 die Phase nicht gut genug trägt.
- Die Selbstkalibrierung misst AM-AM, AM-PM, Durchgriff und den Zeitversatz zwischen Hüllkurve und Phase über den
  Empfänger (Kap. 9), und die Firmware verzerrt vor.

### 4.5 Endstufe 5 W
- **Klasse E mit 3 × BS170** (TO-92) parallel, angesteuert von einem 74ACT244 mit zwei Puffern pro Gate. Jedes Band
  hat sein eigenes Klasse-E-Netzwerk hinter einem Relais (Kap. 4.7): ≥ 5 W von Bandrand zu Bandrand bei
  V_ENV = 11 V.
- **Kein Kühlkörper:** An einer angepassten Antenne verliert jeder BS170 höchstens ≈ 0,4 W. Die Firmware hält die
  Drain-Spitze bei ≤ 54 V (60 V Nennwert) und den Verlust der Stufe im Mittel bei ≤ 1,5 W (Kap. 4.6).
- Vor der Simulation stand hier eine lineare Kette: Vorstufe, Treiber mit 2 × BD139 und 2 × IRF510 im Gegentakt,
  Klasse AB, mit Kühlkörper und Auto-Bias (Kap. 3). Die PA25 (Kap. 5.1) bleibt linear.

### 4.6 T/R-Umschaltung, SWR, Schutz, Messpfad
- **Relais** für die Antennenumschaltung: robust und Standard. Halbduplex reicht für SSB, CW mit Semi-BK.
- **SWR-Messung:** ein Bruene-Koppler (T901 auf FT37-43, kapazitiver Teiler, zwei Dioden) → Vor- und Rücklauf an
  den Pico-ADC → Leistungsanzeige und Schutz (Leistungsrücknahme bei hohem SWR).
- Strom- und Temperaturüberwachung der Endstufe.
- **Definierter Messpfad**: eine stark gedämpfte, resistive Auskopplung vom Antennenausgang zum Empfänger
  (R908–R911). Darüber laufen Selbsttest und Sendekalibrierung. Seit dem Review vom 6. 12. 2026 liegt er ≈ 85 dB
  unter der Antennenleitung (R911 = 2,7 Ω statt 51 Ω): Bei 5 W sieht der Detektor −49 bis −44 dBm, 6,7 dB (10 m) bis
  11,4 dB (80 m) unter der Vollaussteuerung des Codecs, wo 51 Ω 9–13 dB darüber lagen
  ([sim/filters](../../sim/filters/README.md#level-during-the-self-calibration)).
- Empfängerschutz während des Sendens (Relais und Begrenzerdioden).
- **Grenzen in der Polar-Fassung** (4. 12. 2026, [sim/pa](../../sim/pa/README.md#heat-and-the-firmware-limits)):
  - *Spannung:* Die Drain-Spitze bleibt bei höchstens 54 V, 90 % der 60 V des BS170. Aus dem gemessenen SWR setzt
    die Firmware V_ENV,max = 11 V × 54 V / (simulierte Drain-Spitze bei 11 V, ungünstigste Phase): volle Leistung
    bis SWR 2,0 auf 80 m, 1,8 auf 20 m, 1,4 auf 10 m und 1,3 auf 40 m, über SWR 3 etwa 1 W und eine Warnung.
  - *Wärme:* Die Firmware hält die Verlustleistung der Stufe P_dc − P_out im Mittel bei höchstens 1,5 W, 0,5 W je
    BS170. P_dc kommt aus der Strommessung U702 und VENV_SENSE, P_out aus Vor- minus Rücklauf. Sie greift bei
    langen Trägern (CW, FT8, AM, FM) in eine Fehlanpassung, nie bei SSB.
  - *Rückfallebene:* der Temperatursensor U803 an den Transistoren. Kein Kühlkörper: An einer angepassten Antenne
    verliert jeder BS170 höchstens 0,4 W.
  - *Einschalten und Fehler* (Review vom 5. 12. 2026): Ohne Strom, im Reset und während der Pico bootet, sind beide
    FETs der Hüllkurven-Halbbrücke aus (invertierender Treiber TC4428, an beiden Eingängen 4,7 kΩ nach Masse).
    Fällt beim Senden die Last weg (Reset, Watchdog, Flashen), würde das Hüllkurvenfilter bis ≈ 29 V
    überschwingen; eine Schottky-Diode begrenzt V_ENV auf die Eingangsspannung, auf ≈ 14 V. Senden ein: Relais,
    5 ms, PA_EN_N low, dann die Hüllkurve; aus in umgekehrter Reihenfolge.

### 4.7 Bandbank (auf der Platine)

Am 4. 12. 2026 entschieden, statt steckbarer Bandmodule: 80, 40, 20 und 10 m sitzen auf der Platine und werden mit
Relais umgeschaltet. Es gibt keine Steckverbinder im HF-Weg und kein Modul, das schlecht sitzen kann, und jedes Band
lässt sich auf derselben Platine testen. OSW v0.2 bestückt alle vier Bänder. Alle Ringkerne stehen auf der
Platine, beide Wicklungsenden auf Pads unter dem Kern.

- **Je Band:** ein Klasse-E-Netzwerk (Parallel-C, Serien-C, Serien-L auf einem T68-6, Ausgangs-C), ein
  Tschebyscheff-Tiefpass 7. Ordnung (Ringkerne T37-6, auf 80 m T50-2) und ein Empfangs-Bandpass (zwei SMD-Spulen von
  Würth). Jedes sitzt hinter einem eigenen Relais G6K-2: zwölf Relais plus das Sende-Empfangs-Relais K901. Ein
  Relais je Filter reicht: Seine Kontakte koppeln ≈ 0,09 pF vom Eingang des Filters zu seinem Ausgang, und die vier
  Tiefpass-Relais belegen zusammen ≈ 0,35 pF der ≈ 1 pF, die die Filter vertragen
  ([sim/filters](../../sim/filters/README.md#coupling-around-the-low-pass)).
- **Ansteuerung:** TCA9555 → TBD62083A → Relais. Die Relais sind monostabil: Ohne Strom ist jedes Band aus. Das
  Relais des Klasse-E-Netzwerks zieht nur beim Senden an. Tiefpass und Bandpass des Bandes bleiben auch beim
  Empfang an, weil der Empfangsweg durch beide läuft.
- **Relaistreiber (7. 12. 2026):** TI hat den ULN2803A im SOIC-18 abgekündigt; der TBD62083A von Toshiba hat
  dieselben Pins und dasselbe Gehäuse. Als DMOS-Treiber verliert er ≈ 0,2 V statt 0,8–1 V, die 5-V-Spulen bekommen
  also ≈ 4,6 V oder mehr. Das G6K-2 braucht 4,0 V zum Anziehen, mit warmer Spule etwas mehr, und der Darlington
  ließ ≈ 4,2 V übrig, im ungünstigsten Fall 3,8 V. Seine Eingänge brauchen Pull-downs: R212–R219 (10 kΩ) halten
  sie beim Einschalten gegen die 100-kΩ-Pull-ups des TCA9555 auf 0,3 V.
- **Kein heißes Schalten:** Die Relais schalten nur, solange die Endstufe aus ist (PA_EN_N high; R205 hält sie ab
  dem Reset aus).
- **11 m** wird über die Filter von 10 m empfangen (0,84 dB Verlust). Senden ist dort gesperrt: JP203 legt TX11_EN
  auf Masse, und die Firmware verweigert. Wo 27 MHz erlaubt ist, oder für Versuche an einer Dummy-Load, wird JP203
  aufgetrennt (lässt sich wieder zulöten) und 11 m in den Einstellungen freigegeben. Das 10-m-Netzwerk liefert dort
  5,8 W.
- **Oberwellen:** Das Klasse-E-Netzwerk liefert die 2. Oberwelle schon 25–30 dB unter dem Träger, der Tiefpass
  dämpft sie um weitere 40–53 dB. In der Simulation liegt sie auf jedem Band 67 dB oder mehr unter dem Träger
  (Grenzwert 50 dB, Ziel 60 dB).
- **Selbsttest:** Die Sollkurve jedes Filters steht in der Firmware (Kap. 9), nicht mehr in einem EEPROM auf dem
  Bandmodul.

| Band | Klasse-E-Netzwerk: f0, L11x1 | Leistung bei V_ENV = 11 V | Tiefpass: Grenzfrequenz, 2. / 3. Oberwelle | Bandpass: Verlust, Empfang bei 3f |
|---|---|---|---|---|
| 80 m | 3,80 MHz, 22 Wdg. | 5,0–5,6 W | 4,45 MHz, ≥ 40 / ≥ 70 dB | 1,4 dB, ≥ 105 dB |
| 40 m | 7,15 MHz, 17 Wdg. | 5,0–6,0 W | 8,1 MHz, ≥ 48 / ≥ 77 dB | 1,4 dB, ≥ 115 dB |
| 20 m | 14,26 MHz, 14 Wdg. | 5,2–5,6 W | 17 MHz, ≥ 45 / ≥ 76 dB | 1,3 dB, ≥ 112 dB |
| 10 m | 29,7 MHz, 9 Wdg. | 5,4–6,2 W | 33 MHz, ≥ 48 / ≥ 81 dB | 1,0 dB, ≥ 119 dB |

![Ausgangsleistung und Drain-Wirkungsgrad über jedes Band](../../sim/pa/results/fig5_bands_power.png)

Jedes Band hat sein eigenes Netzwerk. Die Transistoren sehen auf jedem Band dieselben 16,6 Ω, und jedes Netzwerk
wurde so gewählt, dass die Stufe bei V_ENV = 11 V von einer Bandkante zur anderen mindestens 5 W liefert. Auf 80 m
reichte dafür der rechnerische Parallel-C nicht: Mit 390 pF kamen bei 3,5 MHz nur 4,9 W heraus, mit 470 pF sind es
5,0 W, und die Drain-Spitze sinkt um 4 V.

Zweiton-IMD3 (ideale Phase, bezogen auf einen Ton), unkorrigiert / vorverzerrt: 80 m −44,4 / −62,9 dBc, 40 m
−42,2 / −61,0 dBc, 20 m −32,3 / −52,1 dBc, 10 m −27,6 / −47,2 dBc. Je höher das Band, desto größer ist der Anteil
der spannungsabhängigen Ausgangskapazität des BS170 am Netzwerk und damit die AM-PM. 10 m ist das schwächste Band:
nach der Vorverzerrung 5 dB schlechter als die Annahme in [02-polar-simulation.md](02-polar-simulation.md), aber
immer noch 53 dB unter PEP. Am Hüllkurvenfilter liegt das nicht (−47,7 dBc mit 20 Ω Last, −47,6 dBc mit idealem
Butterworth); ohne die AM-PM wären es −61 dBc.

![Durchlass der vier Tiefpässe mit den Oberwellen jedes Bandes](../../sim/filters/results/fig1_tx_lowpass.png)

Oberwellen, die in andere Bänder fallen: die von 80 m in 40, 20 und 17 m, die von 40 m in 20, 15 und 10 m, die 2.
von 20 m in 10 m und die von 10 m in UKW-Rundfunk, Flugfunk und 2 m. Auf der Empfangsseite fallen die Oberwellen des
Hüllkurven-Abwärtswandlers (384 kHz) in 20, 10 und 11 m, nicht in 80 oder 40 m.

![Drain-Spitze, Verlust je BS170 und erlaubte V_ENV über dem SWR](../../sim/pa/results/fig8_thermal.png)

**Fehlanpassung und Wärme:** Bei SWR 2 hängt die Drain-Spitze von der Phase der Reflexion ab, also von der
Kabellänge. Bei 11 V liegt der schlimmste Fall bei 59,2 V (10 m) und 59,0 V (40 m), 1 V unter dem Grenzwert des
BS170. Die Firmware begrenzt V_ENV deshalb je Band aus dem gemessenen SWR, dazu die mittlere Verlustleistung der
Stufe (Kap. 4.6).

Einzelheiten: [sim/filters](../../sim/filters/README.md) und [sim/pa](../../sim/pa/README.md).

### 4.8 Bedienteil
- **Keine Bedienteil-Platine** (5. 12. 2026). Das Display steht auf Abstandsbolzen auf der Hauptplatine; eine Platte
  darüber, der Gehäusedeckel, hat sein Fenster. Seit 11. 12. 2026 ist die Platte eben: Das Display steht so hoch,
  dass sein Glas über den höchsten Ringkernen liegt (unten). Drehgeber und die beiden Taster sitzen tiefer und ragen
  durch die Platte, der Drehgeber mit einer Achsverlängerung und einem Knopf, jeder Taster mit einem Stößel und
  einer Kappe. Die Buchsen bleiben an der Vorderkante der Hauptplatine. Abstandsbolzen an H5 und H7 unter den
  hinteren Ecken des Displays und an H6 vor dem Drehgeber (Kap. 5.3) stützen die Platine, damit sie sich nicht
  durchbiegt, wenn man auf die Bedienelemente oder den Touch drückt.
- Display: SPI-TFT mit Spektrum und Wasserfall, seit v0.2 ein 4″-Modul (ST7796S, 480 × 320, MSP4021), das in einer
  14-poligen Buchsenleiste in der Pinfolge der verbreiteten roten Module steckt und auf Abstandsbolzen an H3, H5,
  H7 und H8 steht, über dem vorderen linken Teil der Platine; die Bauteile darunter sind höchstens 7 mm hoch
  ([Layout-Leitfaden](../../hardware/LAYOUT.md#display-loudspeaker-and-accessory-port), englisch). Die
  Buchsenleiste ist eine erhöhte (Samtec ESW-114-23, 13,59 mm), die Abstandsbolzen sind 17 mm lang (Würth
  970170321): Das Glas liegt 22,65 mm über der Platine, 3,9 mm über den T68-Ringkernen des Tiefpassblocks
  (≈ 18,8 mm mit ihrer Wicklung), und eine 2 mm starke Platte, in der das Display bündig sitzt, hält noch 1,9 mm
  Abstand zu ihnen. Die Klemmen J102 und J1006 sind 8,5 mm hoch (WR-TBL Serie 2141).
  Sein resistiver Touch (XPT2046 am SPI) bekommt von einer I²C-SPI-Brücke (NXP SC18IS606, an I2C1 unter 0x28) einen
  eigenen SPI; der Display-SPI und die Pins des Pico bleiben, wie sie sind, und die Firmware fragt den Touch ab.
  Kapazitiver Touch am I²C und der OLED-Anschluss von v0.1 sind weggefallen. Welche Module passen:
  [Bestückungsoptionen](../../hardware/BUILD-OPTIONS.md#display-modules) (englisch).
- Drehgeber mit Taster und zwei Taster; die Taster und der Drehgeber-Taster hängen am I²C-Portexpander.
- Audio aus dem Codec-DAC (seit v0.2; vorher PWM aus GP20) an den Kopfhörerpuffer und den Lautsprecherverstärker
  LM4871, Klasse AB mit Brückenausgang, ≈ 0,56 W an 8 Ω bei Verstärkung 3: Ein Klasse-D-Verstärker würde seine
  Schaltflanken direkt neben den Empfänger setzen. Ein eingesteckter Kopfhörer schaltet ihn über den Schaltkontakt
  der Buchse ab.
- Buchsen für Mikrofon (Elektret, mit PTT), Kopfhörer und Morsetaste/Paddle. Ein internes Elektret am Schaltkontakt
  der Mikrofonbuchse: Es ist aktiv, solange kein Mikrofon steckt. Es sitzt an der Vorderkante unter dem Display,
  hinter einem Schallloch in der Front des Gehäuses.
- OSW v0.2 bestückt das alles, seit dem 10. 12. 2026 auch das interne Elektret
  ([Bestückungsoptionen](../../hardware/BUILD-OPTIONS.md#options), englisch).

### 4.9 USB
- USB-Audio (UAC2, 48 kHz) und eine virtuelle serielle Schnittstelle (CAT, z. B. Kenwood-TS-480-kompatibel):
  FT8 mit WSJT-X über ein einziges Kabel.
- Auch der Fernbetrieb läuft über USB: Ein kleiner Rechner am Gerät, etwa ein Raspberry Pi, bringt Audio und CAT
  ins Netz. Ein Pico 2 W brächte WLAN ins Gerät, aber sein 2,4-GHz-Sender säße neben dem Empfänger. Er bleibt ein
  Experiment: Die Platine hält Kupfer von seiner Antenne fern
  ([Layout-Regeln](../../hardware/LAYOUT.md#general-rules), englisch).
- Firmware-Update per Drag & Drop (UF2-Bootloader des RP2350), auslösbar über einen Menüpunkt.
- Der Pico 2 hat Micro-USB. Für eine USB-C-Buchse am Gehäuse gibt es zwei Wege: USB über die Testpunkte des
  aufgelöteten Pico nach außen führen, oder ein Pico-2-kompatibles Board mit USB-C nehmen. Noch zu entscheiden.

### 4.10 Stromversorgung
- Eingang 9–16 V: 3S Li-Ion, 4S LiFePO4, 12-V-Akku, 13,8-V-Netzteil oder USB-C-PD-Powerbank mit 12/15 V.
- Verpol- und Überstromschutz.
- 5 V aus einem Linearregler (U101, L78M05): Die Oberwellen eines frei laufenden Schaltreglers lägen in den
  Bändern. Empfänger, Codec und Synthesizer haben eigene
  Regler (+5VA, +3.3VA), der Pico macht +3V3 für die Logik. Der Hüllkurvenwandler macht die Versorgung der Endstufe
  aus der Eingangsspannung.
- U101 setzt an 13,8 V beim Empfang ≈ 1,3 W um und beim Senden auf 10 m bis ≈ 2,3 W: zwei Relais mehr und der
  Treiber der Endstufe (Review vom 6. 12. 2026). An seiner Kühlfahne verbinden 23 thermische Vias die Lagen.
  Auf den Außenlagen sind 6,59 cm² lokales Massekupfer angebunden, davon 5,33 cm² auf der Unterseite
  ([hardware/LAYOUT.md](../../hardware/LAYOUT.md), Stelle 8).
- Optional ein **USB-C-PD-Trigger-IC**: Dann läuft das Gerät an jeder handelsüblichen Powerbank mit 15 V.
- GPIO-Bedarf (Codec, Synthesizer, TFT, Drehgeber, PTT, Taste, Relais, Bias, Bandbank, Zubehörbuchse) ist für
  den Pico 2 knapp. Relais, Tasten und Bandsteuerung laufen deshalb über einen I²C-Portexpander. Jeder GPIO des
  Pico ist belegt; die T/R-Leitung und der Drehgeber-Taster sitzen am Portexpander, und GP4 taktet den
  Front-Schaltregler.
- Front-Schienen (5. 12. 2026): +5VF für den Lautsprecherverstärker und +3V3F für das Display, damit Lautsprecher
  und Hintergrundbeleuchtung nicht den 5-V-Regler des Geräts aufheizen. Seit v0.2 (10. 12. 2026) kommt +5VF aus
  einem Synchron-Schaltregler, dem LM63610-Q1, den der Pico an seinem SYNC-Eingang mit 150 MHz ÷ 70 = 2,1429 MHz
  taktet: Im erzwungenen PWM-Betrieb fallen seine Oberwellen zwischen die Bänder (auf 10 m 143 kHz unter dem Band,
  300 kHz darüber). Ein LDO macht daraus +3V3F. Ein Linearregler L78M05 an derselben Schiene bleibt als
  unbestückter Ersatz ([hardware](../../hardware/README.md#front-and-accessory-port), englisch).

### 4.11 Zubehörbuchse
Vorne rechts, in der früheren Reserve (14. 12. 2026; ab 5. 12. an der Rückkante, seit v0.2 bestückt): ein
2 × 5-Wannenstecker für ein Flachbandkabel zu einer externen Endstufe. Die HF geht über ihr eigenes BNC-Kabel.
- **Belegung:** 1 +5 V, 3 SDA, 5 SCL, 7 TR, 9 frei, die geraden Pins Masse: Jede Signalader liegt zwischen zwei
  Masseadern. Die Codierung der Wanne lässt den Stecker nur in einer Richtung hinein.
- **Banddaten, I²C:** Ein TCA4307 trennt das Kabel vom I²C-Bus des Geräts: Ein Kurzschluss oder ein hängender
  Baustein am Kabel kann das Gerät nicht blockieren, und der Puffer befreit einen hängenden Bus. TVS-Dioden und
  Serienwiderstände schützen die Leitungen.
- **+5 V** über eine Polyfuse: dauerhaft höchstens 50 mA, weil U101 schon warm wird; F901 hält bei 50 °C 70 mA,
  genug für die Relaispulse des Tuners (Kap. 5.2).
- **TR:** die Sendeleitung als 3,3-V-Logikpegel, beim Senden high, über 1 kΩ mit 1 nF nach Masse gegen HF. Die
  Endstufe tastet sich daran selbst: Die Firmware setzt TR zuerst, steuert die Endstufe erst an, wenn ihr Relais
  umgeschaltet hat, und nimmt TR erst nach der Ansteuerung zurück.
- **Andere Endstufen:** Die meisten Endstufen erwarten zum Tasten einen Kontakt nach Masse; ein Transistor oder ein
  Relais an TR macht ihn (ältere Röhrenendstufen können auf dieser Leitung eine hohe oder negative Spannung oder
  einen großen Strom führen: ein Relais). Die Banddaten sind unser eigenes Format: Endstufen anderer Hersteller
  schalten ihre Filter per HF-Erkennung oder von Hand, oder sie erwarten die BCD-Leitungen von Yaesu, die
  Bandspannung von Icom oder die seriellen Daten von Elecraft. Ein Adapter am Flachbandkabel kann sie erzeugen.
- **Antennentuner:** Der Tuner aus Kap. 5.2 nimmt I²C und +5 V vom selben Stecker: 20–40 mA in Relaispulsen,
  solange er abstimmt, dazwischen nichts. Hinter einer PA25 reicht die PA25 I²C und TR durch und versorgt die 5 V
  des Tuners selbst (Kap. 5.3).
- **Bis zum 14. 12. 2026** saß die Buchse an der Rückkante: Tastung über eine Cinch-Buchse (ein MOSFET nach Masse,
  Open Drain, bis 24 V, mit TVS-Diode) und I²C und +5 V an einer 4-poligen Klemme. Der Eigentümer hat den
  minimalistischen Weg gewählt: ein Flachbandkabel.

---

## 5. Unter dem Gerät: PA25 und Antennentuner

Das Gerät ist mit 5 W komplett. Zwei Module im selben Format erweitern es: die 25-W-Endstufe „PA25“ (Kap. 5.1) und
ein automatischer Antennentuner (Kap. 5.2, Konzept vom 8. 12. 2026). Beide kommen gestapelt unter das Gerät, die PA25
über den Tuner, oder in eigene Gehäuse; Kap. 5.3 legt ihre Buchsen fest.

### 5.1 25-W-Endstufe „PA25“

**Grundidee:** Das Hauptgerät ist mit 5 W komplett. Die 25-W-Endstufe ist ein eigenständiger Verstärker mit
eigenem Tiefpass, eigenem Relais und eigenem Schutz. Dieselbe Platine sitzt **unter dem Gerät** (gestapelt, siehe
unten) oder kommt in ein **eigenes Gehäuse**.

**Warum nicht gleich 25 W im Hauptgerät?** Kühlkörper, ≈ 4 A Strom, Gehäusegröße und Preis stünden dem kleinen
Portabelgerät im Weg. Die 5-W-Stufe ist zugleich der ideale Treiber für die große Endstufe.

**Unter das Gerät gestapelt (entschieden am 6. 12. 2026).** Die Platine der PA25 bekommt das Format der
Geräteplatine, 225 × 120 mm, mit den sieben Befestigungslöchern an denselben Stellen (Kap. 5.3). Sie sitzt auf
≈ 25–30 mm hohen Abstandsbolzen unter dem Gerät, das Gehäuse wird dadurch ≈ 30–35 mm höher; oder sie kommt in ein
eigenes Gehäuse. Elecraft hat den K2/100 so gebaut: Sein 100-W-Modul KPA100 ersetzte den Deckel des QRP-K2.

- **Buchsen** an der Rückkante, unter denen des Geräts. Der HF-Eingang sitzt unter der BNC-Buchse J901, ein
  BNC-Kabel von 10–15 cm verbindet beide; die Antennenbuchse sitzt ≈ 25 mm rechts daneben, wie beim Tuner
  (Kap. 5.3). Beim Empfang schaltet das Relais der Endstufe die Antenne zum Gerät durch. Ohne Endstufe kommt die
  Antenne wie bisher an J901.
- **Steuerung** über die Zubehörbuchse (Kap. 4.11): ein Flachbandkabel von J903 (I²C, 5 V, TR); ein zweiter
  Wannenstecker auf der PA25 reicht I²C und TR an den Tuner weiter und versorgt seine 5 V aus der eigenen Versorgung
  der PA25 (Kap. 5.3). An der Geräteplatine ändert sich nichts.
- **Versorgung:** Die Platine der Endstufe ist der Stromeingang, mit eigener Buchse und Sicherung, und versorgt das
  Gerät über J102. F101 im Gerät hält 1,5 A, die Endstufe braucht ≈ 4 A.
- **Wärme:** Der Kühlkörper sitzt an der Rückwand oder am Gehäuseboden, damit die Wärme nicht in die Geräteplatine
  steigt.
- **Kopplung:** Endstufe, Tiefpass und Antennenbuchse kommen unter die rechte hintere Ecke des Geräts, unter J901
  und seine Tiefpassbank, ≈ 15 cm von dort, wo der Begrenzer von v0.1 saß. Bei 25 W hätte dieser Begrenzer ≈ 70 dB
  Entkopplung vom Ausgang gebraucht ([02-polar-simulation.md](02-polar-simulation.md) Kap. 4.9); der Si5351-Pfad
  von v0.2 ist ≈ 35 dB unempfindlicher. Dazwischen liegt die durchgehende
  Massefläche In1 des Geräts, und die Platine der Endstufe bekommt oben geschlossenes Massekupfer oder ein Blech.
  Für das KPA100 brachte Elecraft später ein Abschirm-Kit gegen die Einkopplung in die HF-Platine des K2 bei hohem
  SWR heraus.

**100 W wurden erwogen und verworfen** (6. 12. 2026), weil zu aufwendig: 15–20 A bei 13,8 V; ein Lastwiderstand von
≈ 3 Ω Drain zu Drain statt 12,5 Ω, der einen Ausgangsübertrager mit sehr kleiner Streuinduktivität braucht und auf
10 m schwierig ist; wenige passende Transistoren; ein Kühlkörper mit Lüfter für bis zu ≈ 100 W Verlust; ≈ 76 dB
Entkopplung für den Begrenzer; grob 100–150 € statt 25–40 €.

| Stufe | Vorschlag (wird in Phase 2b entwickelt) |
|---|---|
| Eingang | 50 Ω, Ansteuerung mit 1–2 W. Das Hauptgerät erkennt die Endstufe und regelt seine Leistung passend. Für Fremdgeräte mit 5 W ein schaltbares Dämpfungsglied |
| Endstufe | Gegentakt Klasse AB, **2 × IRF530N oder 4 × IRF510** (2 je Seite); Entscheidung nach Simulation und Messung. Gegenkopplung für flachen Frequenzgang und Stabilität |
| Ausgangsübertrager | Impedanz 1:4 (12,5 Ω ↔ 50 Ω), Doppellochkern BN-43-3312 o. ä. oder Leitungsübertrager |
| Ruhestrom | automatisch geregelt wie im Hauptgerät, temperaturkompensiert |
| Tiefpass | 7. Ordnung für 25 W (Ringkerne T68-6/T80-6, Kondensatoren ≥ 500 V); später eine Relais-Filterbank für mehrere Bänder |
| T/R | Leistungsrelais mit Ablaufsteuerung: erst umschalten, dann HF |
| Schutz | SWR (Tandem-Match), Temperatur, Strom. **Lokal in Hardware**, damit die Endstufe auch ohne Steuerkabel sicher ist |
| Kühlung | SSB mit 25 W PEP: ≈ 8–12 W Verlust. FT8/FM-Dauerstrich: ≈ 25 W Verlust → großer Kühlkörper oder Lüfter. Digimodes besser mit reduzierter Leistung |
| Versorgung | 13,8 V, bis ≈ 4 A |
| Steuerung | die Zubehörbuchse des Geräts (Kap. 4.11): ein Flachbandkabel mit TR zum Tasten; die Bandinformation, und von der Endstufe zurück Vor- und Rücklauf und Temperatur, über I²C. Eine analoge ALC-Leitung gibt es nicht: Die Endstufe meldet über I²C, und das Gerät stellt seine Ansteuerung ein |

**Leistung nach Faustformel (Gegentakt):** P ≈ (2·(U_B − U_sat))² / (2·R_DD). Mit R_DD = 12,5 Ω und U_sat ≈ 1,5–2 V ergibt das:

| Versorgung | Leistung |
|---|---|
| 13,8 V | ≈ 22–24 W |
| 12,6 V (voller 3S-Akku) | ≈ 18 W |
| 11 V (3S-Akku nominal) | ≈ 13 W |

**25 W brauchen also 13,8 V** (Netzteil oder 4S LiFePO4).

**Unter dem Gerät oder extern?** Beides geht mit derselben Platine:
- **unter dem Gerät**, gestapelt wie oben, als Basisstation;
- **extern** als eigenes Kästchen, dann auch an anderen QRP-Geräten nutzbar. Dafür braucht es das Dämpfungsglied
  und eine manuelle Bandwahl, später eventuell einen eigenen kleinen Controller mit Frequenzzähler.

### 5.2 Antennentuner

**Konzept vom 8. 12. 2026,** nach der Frage, ob ein Tuner wie der ATU-100 von N7DDC bei 5 W Sinn ergibt; am selben
Tag in [sim/tuner](../../sim/tuner/README.md) durchgerechnet.

**Lohnt er bei 5 W?** Ja, gerade bei dieser Endstufe. Die Firmware nimmt die Leistung zurück, sobald das SWR steigt,
damit die Drainspitze ≤ 54 V bleibt (Kap. 4.6): volle Leistung nur bis SWR 2,0 auf 80 m, 1,8 auf 20 m, 1,4 auf 10 m
und 1,3 auf 40 m, über SWR 3 etwa 1 W, und lange Träger in eine Fehlanpassung stoßen zudem an die Wärmegrenze. Ein
Tuner gibt der Stufe auf jedem Band 50 Ω: Bei SWR 2 kommen 2–3 dB mehr Leistung an der Antenne an, bei SWR 3 4–5 dB,
darüber mehr als 6 dB, und an einer angepassten Antenne kostet er 0,1 dB. Portable Antennen (endgespeiste Drähte und
Langdrähte, Vertikale mit kurzen Radials, ein Dipol an Hühnerleiter) haben selten auf allen vier Bändern 50 Ω, und
Tuner für QRP sind verbreitet, etwa der ATU-10 von N7DDC und der Elecraft T1. Was ein Tuner am Gerät nicht kann: Er
passt die Leitung an, nicht die Antenne; die Verluste eines Koax bei hohem SWR bleiben (10 m RG-58 bei SWR 10: 1–2 dB
mehr). Ein Draht, der direkt am Tuner hängt, hat diese Verluste nicht.

**Vorbild:** Der ATU-100 (Open Source, 100 W) ist ein L-Glied aus sieben Spulen und sieben Kondensatoren, zusammen
≈ 8,5 µH und ≈ 1,87 nF, jede über ein Relais geschaltet, und einem weiteren Relais, das die Kondensatoren an den Ein-
oder den Ausgang legt. Seine Werte steigen etwa um den Faktor 2,2 statt 2, das lässt Lücken: Lasten, die einen Wert in
einer Lücke brauchen, bleiben über SWR 1,3. Seine QRP-Version ATU-10 hat bistabile Relais, die nur beim Umschalten
Strom ziehen.

| Teil | Konzept (durchgerechnet in [sim/tuner](../../sim/tuner/README.md); Netzwerk, Relais und Versorgung entschieden am 8. 12. 2026) |
|---|---|
| Netzwerk | L-Glied in **binären Stufen**: neun Spulen von 0,035–8,96 µH (zusammen 17,9 µH, Ringkerne) und neun Kondensatoren von 5–1280 pF (2,56 nF), ein Relais für die Seite der Kondensatoren, 19 Relais; stehen alle Relais in Ruhestellung, geht der Tuner auf Durchgang. Innerhalb von SWR 10 bringt er auf 80 und 40 m alle Lasten auf SWR ≤ 1,3, auf 20 m 99,7 % und auf 10 m 94,5 % (die Werte des ATU-100: 97, 98, 97 und 88 %), dazu endgespeiste Drähte von 2–4 kΩ auf jedem Band; die 8,5 µH des ATU-100 enden auf 80 m bei ≈ 930 Ω |
| Leistung | **25 W**, damit derselbe Tuner unter der PA25 arbeitet. Innerhalb von SWR 10 bei 25 W: bis 2,4 A durch ein Relais und 177 V Spitze über einem offenen Kontakt; ein endgespeister Draht mit 2,5 kΩ legt 341 V Spitze an die Kondensatoren und die offenen Kontakte, 4 kΩ 428 V. Verlust höchstens 0,8 dB, 4 W bei 25 W. Kondensatoren C0G 1 kV. Bei 5 W ist alles 0,45-mal so groß |
| Relais | **bistabil** wie im ATU-10: Sie halten ihre Stellung ohne Strom, machen im Stapel keine Wärme, und am Akku zieht der Tuner fast nichts. Gewählt: TE Axicom IM42CGR, 4,5-V-Spule an der 5-V-Schiene, Version mit hoher Spannungsfestigkeit (1500 V eff. über offene Kontakte, ≤ 1 pF, 2 A je Kontakt), beide Kontakte parallel. Es hat eine Spule, also bekommt jedes Relais zwei Gegentaktausgänge (74LVC244A an 5 V) hinter TCA9555-Porterweiterungen. Ausweichlösung mit zwei Spulen ist das Panasonic TQ2-L2 an TBD62083A-Treibern wie im Gerät: doppelter Spulenstrom, 1 A Schaltstrom, 750 V eff. |
| Abstimmen | **durch das Gerät**; der Tuner hat keinen eigenen Prozessor und keine eigene Brücke. Das Gerät misst mit seinem eigenen Koppler (Kap. 4.6), der dann den Eingang des Tuners sieht; eine PA25 im Stapel bleibt auf Durchgang, ihr Relais in Empfangsstellung. Das Gerät stimmt mit ≈ 1 W ab, fährt die Hüllkurve auf null, solange Relais schalten, damit sie nie unter HF schalten, und merkt sich die Einstellung je Band und Frequenzbereich. Es kennt seine Frequenz, der Tuner braucht keinen Zähler. Ein grobes Raster und eine Suche in der Umgebung brauchen ≈ 90 Schritte und ≈ 190 Relaispulse zu 10 ms, ≈ 3 s; eine gespeicherte Einstellung steht in 0,19 s |
| Steuerung und Versorgung | I²C und +5 V von der Zubehörbuchse (Kap. 4.11). **J903 reicht:** Eine Spule nach der anderen zieht 20–40 mA für 10 ms, über ein Abstimmen gemittelt höchstens 30 mA, gegen die 70 mA, die F901 bei 50 °C hält; U101 setzt für diese Sekunden 0,2–0,35 W mehr um, dazwischen nichts. Monostabile Relais bräuchten bis 0,53 A, solange eine Einstellung steht. Die Porterweiterungen laufen an 3,3 V aus einem kleinen LDO, wie der Zubehörbus. Unter einer PA25 versorgt die PA25 die 5 V des Tuners aus ihrer eigenen Versorgung (Kap. 5.3) |
| Kopplung | wie bei der PA25 (Kap. 5.1): Netzwerk und Antennenbuchse unter der rechten hinteren Ecke, oben geschlossenes Massekupfer. An einer hochohmigen Last führt der Ausgang mehr Spannung als die 50-Ω-Leitung: 5 W an 2,5 kΩ sind ≈ 110 V eff., 17 dB über den 15,8 V an 50 Ω |

**Offen:** die Kerne der großen Spulen für 25 W; der Abgleich der kleinen Spulen und Kondensatoren, die die Stufen nur
innerhalb von ≈ ±17 nH und ±2,5 pF lückenlos halten; die I²C-Adressen am Zubehörbus, zusammen mit der PA25; die Suche in
der Firmware (bei 4–7 % der Lasten bleibt die einfache Suche über SWR 1,3 stehen); der Betrieb an anderen Geräten, der
eine eigene Brücke und einen kleinen Controller bräuchte, wie bei der PA25 im eigenen Gehäuse.

### 5.3 Buchsen an der Rückseite des Stapels

**Vorschlag vom 8. 12. 2026.** Von oben: Gerät, PA25, Tuner, in der Reihenfolge des HF-Wegs; jedes Modul geht auch
allein unter das Gerät. Beide Module setzen ihre Buchsen nach derselben Regel, damit ein kurzes BNC-Kabel für jede
Verbindung passt:

| x vom linken Platinenrand, von oben gesehen | Gerät | PA25 | Tuner |
|---|---|---|---|
| HF-Eingang | – | 162,5 mm, unter J901 | 162,5 mm, unter J901 |
| HF-Ausgang, Antenne | J901, 162,5 mm | ≈ 187,5 mm | ≈ 187,5 mm |
| Steuerung | nicht hinten: ein Flachbandkabel vom Wannenstecker J903 vorne rechts (I²C, +5 V, TR), im Gehäuse | ein Wannenstecker für das Flachbandkabel, dazu ein zweiter, der I²C und TR weiterreicht und +5 V liefert | ein Wannenstecker für das Flachbandkabel |
| Versorgung | J101 15 mm, J102 26 mm | Stromeingang mit eigener Buchse und Sicherung, versorgt das Gerät über J102 | keine: +5 V vom Flachbandkabel, unter einer PA25 von der PA25 |

- **Gerät + PA25 oder Gerät + Tuner:** ein BNC-Kabel von J901 senkrecht nach unten zum Eingang des Moduls. **Gerät +
  PA25 + Tuner:** ein zweites vom Ausgang der PA25 eine Etage tiefer und 25 mm nach links zum Eingang des Tuners.
  Ein Kabel von ≈ 15 cm reicht für beides.
- Die Antenne kommt an den Ausgang des untersten Moduls (ohne Module an J901).
- **Steuerung, eine Kette von Flachbandkabeln (entschieden am 15. 12. 2026):** Jedes Kabel verbindet zwei
  Nachbarn, von J903 zur PA25 und von ihrem zweiten Wannenstecker zum Tuner; ohne PA25 von J903 direkt zum Tuner.
  Die zuvor vorgeschlagene Stapel-Steckleiste ist nicht nötig.
  - **Überall dieselbe Belegung:** Jeder Wannenstecker der Module hat die Belegung von J903 (1 +5 V, 3 SDA, 5 SCL,
    7 TR, 9 frei, gerade Pins Masse), damit eine Kabelsorte für jede Verbindung passt.
  - **TR auch zum Tuner:** Die PA25 reicht auch TR weiter, und der Tuner hält seine Relais fest, solange TR high
    ist. So schaltet er nie unter HF, auch wenn die Firmware irrt.
  - **Eigene 5 V für den Tuner:** Hinter einer PA25 kommen die +5 V des Tuners aus dem Regler der PA25, nicht von
    J903. Ein Kabel mit drei Pfostenbuchsen als Bus wurde verworfen: Alle Module hingen an den +5 V von J903 (F901,
    dauerhaft 50 mA), wo der IM42 des Tuners seine Setzspannung nur mit 0,03 V Reserve hält
    ([sim/tuner](../../sim/tuner/README.md#supply-from-the-accessory-port)), und die PA25 könnte Pin 1 nicht
    speisen, den das Gerät treibt.
  - **Geschützte Eingänge:** Jedes Modul schützt sein Kabelende wie das Gerät: Serienwiderstände und TVS-Dioden an
    SDA und SCL, 1 nF an TR.
  - **Das Kabel:** Würth-WR-BHD-Pfostenbuchsen 61201023021 (2 × 5, mit Zugentlastung) auf dem WR-CAB-Flachkabel
    63911015521CAB (10 Adern, 1,27 mm), im Schraubstock verpresst, oder ein fertiges Kabel derselben Art.
- **Befestigungslöcher:** Jede Platine des Stapels hat dieselben sieben M3-Löcher auf GND (8. 12. 2026, H7 seit dem
  10. 12.): H1–H4 in den Ecken, 4 mm von beiden Kanten, H5 bei x = 106 mm, 61,1 mm von der hinteren Kante, unter der
  hinteren rechten Ecke des Displays (bis zum 10. 12. 2026 bei x = 112,5 mm, 50 mm von der hinteren Kante), H6 bei
  x = 135,5 mm, 4 mm von der vorderen Kante, vor dem Drehgeber, und H7 bei x = 4 mm, 61,1 mm von der hinteren Kante,
  unter der hinteren linken Ecke des Displays. Die Abstandsbolzen an allen sieben gehen als Säulen bis zum
  Gehäuseboden. H5 und H6 tragen die Geräteplatine, wenn man auf den Drehgeber oder einen Taster drückt: 10 N auf den
  Drehgeber biegen sie auf den Ecklöchern allein um 1,2–3,0 mm durch (Schrauben fest bis lose), mit H5 um
  0,42–0,81 mm, mit H5 und H6 um 0,007–0,04 mm ([sim/mech](../../sim/mech/README.md)). H7 trägt einen Druck auf den
  Touch über der hinteren linken Ecke des Displays, der die Platine ohne H7 um 0,17–0,37 mm durchbiegt. Die
  Geräteplatine hat ein Loch mehr, H8, das nur das Display hält; unter ihm steht nichts, und 5 N auf den Touch über
  H8 biegen sie um 0,08–0,18 mm durch. Die Module halten die Stelle jedes Lochs für den Bolzen frei.

---

## 6. Akku und Stromversorgung

| Option | Spannung | Energie (Beispiel) | Eignung |
|---|---|---|---|
| 3S Li-Ion 18650 | 9–12,6 V (nominal 10,8 V) | 1P ≈ 35 Wh, 2P ≈ 70 Wh | ≈ 3,7–3,9 W bei den nominalen 10,8–11,1 V, 5 W nur fast voll; 25 W nur ≈ 13–18 W |
| 3S Li-Ion 21700 | 9–12,6 V | 1P ≈ 50–54 Wh | wie 18650: ≈ 3,7–3,9 W bei Nennspannung; kompakt, die meiste Energie pro Gewicht |
| **4S LiFePO4** (18650-, 26650- oder 32700-LFP) | 10–14,6 V (nominal 12,8 V) | ≈ 20 Wh (18650) bis ≈ 75 Wh (32700) | **empfohlen:** volle 5 W auf dem Plateau von ≈ 13 V, für 13,8-V-Technik gemacht, sicherere Chemie; schwerer bei gleicher Energie |
| USB-C-PD-Powerbank (15 V) | 15 V | je nach Bank 40–100 Wh | keine eigene Akkuelektronik nötig |

Die vollen 5 W gibt die Endstufe ab ≈ 12,5 V Eingangsspannung: Der Hüllkurvenwandler braucht etwas Abstand über den
11 V von V_ENV. Darunter fällt die Leistung mit dem Quadrat der Spannung, auf ≈ 3,7–3,9 W am schwächsten Bandrand bei
10,8–11,1 V.

**Laufzeit grob geschätzt** mit ≈ 50 Wh (am 6. 12. 2026 korrigiert). Der Empfänger zieht bei jeder Eingangsspannung
≈ 0,2 A, weil seine Regler linear sind: ≈ 2,4 W bei 12 V ohne Display und Lautsprecher, ≈ 0,28 A mit gedimmtem
Display und Zimmerlautstärke. Die Sendeströme sind die aus [02-polar-simulation.md](02-polar-simulation.md) Kap. 4.8
bei 12 V.

| Betrieb | Laufzeit |
|---|---|
| Empfang ohne Display und Lautsprecher (≈ 2,4 W) | ≈ 21 h |
| Empfang mit gedimmtem Display und Lautsprecher in Zimmerlautstärke (≈ 3,4 W) | ≈ 15 h |
| SSB, 20 % Sendeanteil (Polar) | ≈ 19 h |
| FT8, 50 % Sendeanteil bei 5 W | ≈ 8–9 h |

**Dazu gehört:**
- ein BMS (Schutz vor Überladung, Tiefentladung und Überstrom, Zellausgleich);
- Laden über USB-C-PD mit einer Ladeschaltung für die Chemie (4S LiFePO4: 14,4–14,6 V Ladeschluss);
- nur Markenzellen von seriösen Händlern (bei Li-Ion z. B. Samsung, Molicel, LG, Murata), denn Fälschungen sind
  häufig;
- die Flugreise-Grenze von 100 Wh.

**Empfehlung:**
- Die Hauptplatine wird von Anfang an für 9–16 V und sparsamen Betrieb ausgelegt.
- **4S LiFePO4** ist der empfohlene Akku (am 6. 12. 2026 entschieden): Sein Plateau von ≈ 13 V gibt die
  vollen 5 W, bis er fast leer ist. Ein 3S-Li-Ion-Pack hat mehr Energie pro Gewicht, gibt bei Nennspannung aber nur
  ≈ 3,7–3,9 W.
- Der Akku kommt als **eigenes Modul** (Halter, BMS, USB-C-Laden) zusammen mit dem Gehäuse in Phase 5. Bis dahin
  laufen externe Akkus oder eine PD-Powerbank.
- 25 W eher an 4S LiFePO4 oder am Netzteil.

---

## 7. AM und FM (Roadmap)

**Hardware von Anfang an tauglich machen** (kostet so gut wie nichts):
- Abtastrate 48/96 kS/s und Basisband mindestens ±20 kHz.
- Endstufe und Kühlung für Dauerstrich auslegen (FT8 braucht das ohnehin).
- 10 m (FM) und 80/40 m (AM) sind seit v0.1 auf der Platine.

**Firmware-Aufbau:** Eine gemeinsame I/Q-Signalkette; jede Betriebsart ist ein Modul aus Demodulator (Empfang)
und Modulator (Senden). Neue Betriebsarten sind neue Module, ohne Eingriff in den Rest.

| | Empfang | Senden |
|---|---|---|
| **AM** | Hüllkurve oder Synchron-AM (SAM, weniger Verzerrung bei Fading) | Träger plus NF im I-Kanal. Trägerleistung höchstens ¼ der Spitzenleistung, bei 5 W also 1,25 W |
| **FM** | Phasendemodulator, Rauschsperre, Deemphasis, CTCSS-Erkennung | Phasenakkumulation, I/Q = cos/sin mit konstanter Hüllkurve, Preemphasis, CTCSS-Ton |

**Wo es sinnvoll ist:** FM ist auf Kurzwelle praktisch nur auf 10 m üblich (29,5–29,7 MHz, Relais und Simplex),
AM vor allem auf 80 und 40 m. Auf 20 m spielen beide kaum eine Rolle.

**Vorschlag:**

| Version | Inhalt |
|---|---|
| v1.0 | SSB, CW, Digital |
| v1.1 | AM- und FM-Empfang |
| v1.2 | AM- und FM-Senden (FM auf 10 m, AM auf 80 und 40 m) |

---

## 8. Bauform: Shield, Dev-Board-Sockel oder SOM?

| Variante | Vorteile | Nachteile | Urteil |
|---|---|---|---|
| **Eine Hauptplatine** (mit der Bandbank, dazu das Bedienteil) | am günstigsten, kurze Signalwege, wenige Steckverbinder, einfach zu bestellen | weniger wiederverwendbar | **v1** |
| **Pico-2-Sockel** (Dev-Board aufgelötet oder gesteckt) | Controller tauschbar und reparierbar, überall erhältlich (bis 2040), keine feine Controller-Bestückung, Pico 2 W (WLAN/Bluetooth) als Option | etwas Bauhöhe; Digitalstörungen nahe an der HF (beherrschbar). Das Dev-Board nimmt den Pico 2 ohne W: Dessen GPIO23 schaltet den Wandler des Pico in den PWM-Betrieb, beim W schaltet dieser Pin den Funkchip ein (dort nur über den Funkchip oder mit U202) | **ja, Teil von v1** |
| **Sockel für mehrere Dev-Boards** (Pico, ESP32, STM32, Teensy, Arduino) | Nutzer nimmt „sein“ Board | Firmware je Plattform (PIO gibt es nur beim RP2xxx; I²S, ADC und USB-Audio sind überall anders), der Testaufwand vervielfacht sich | **nein** |
| **Raspberry-Pi-HAT** (Linux) | viel Rechenleistung, große Displays, FT8-Decoder im Gerät | Stromverbrauch (schlecht für Akku), Bootzeit, SD-Karte, die Lieferbarkeit der Boards schwankte 2021–23 | nicht für v1 |
| **SOM / Kernmodul** (Pico, Synthesizer, Mischer, Codec als fertiges Modul) | andere bauen eigene Geräte drumherum (auf KW gibt es so etwas noch nicht, auf UKW etwa den SA818), feine SMD-Teile nur auf dem kleinen Modul, Trägerplatinen bastlerfreundlich, der Kern ist unabhängig testbar | zusätzliche Steckverbinder oder Lötkante, Empfängereingang im µV-Bereich über die Modulgrenze (Schirmung), Schnittstelle (Pins und Software-API) muss stabil gepflegt werden, 2–5 € Mehrkosten | **v2, wenn v1 läuft** |

**Empfehlung:**
- v1 besteht aus der Hauptplatine mit Pico-2-Sockel, der Bandbank, dem Display-Anschluss und dem
  Lautsprecherverstärker, einer Zubehörbuchse für die PA25 und später einem Akku-Modul. Seit 5. 12. 2026 gibt es
  keine Bedienteil-Platine mehr: Das Display sitzt im Gehäusedeckel (Kap. 4.8).
- Den **Kernbereich** (Pico, Synthesizer, Mischer, Codec) legen wir als zusammenhängenden, abgeschirmten Block mit
  klar definierten Signalen an seiner Grenze an. So wird er in v2 ohne Neuentwicklung zum Kernmodul „OSW-Core“,
  falls die Community das will.

---

## 9. Selbsttest und Kalibrierung (angepasst)

Bleibt ein Kernmerkmal. Beim Polar-Sender ist der Sender selbst das Testsignal: Beim Senden hört der Empfänger über
den Abgriff mit (Kap. 4.6), mit seinem LO an der anderen PLL des Si5351 (Kap. 4.1).

| Was | Wie |
|---|---|
| I/Q-Balance beim Empfang | Testton vom eigenen Sender mit kleiner Leistung über den Abgriff, Empfangs-LO versetzt; Spiegelfrequenz messen, Korrekturwerte speichern |
| I/Q-Balance und Trägerrest beim Senden | in die Dummy-Load senden, Empfangs-LO versetzen (dank getrennter LOs), Gegenseitenband und Trägerrest messen, korrigieren; Ziel ≥ 50 dB |
| Ruhestrom der Endstufe | nur in der linearen PA25 (Kap. 5.1): Auto-Bias beim Einschalten und regelmäßig im Empfang |
| Filter (Wickelfehler) | schwachen Träger über den Messpfad durchstimmen, mit der Sollkurve des Bandes in der Firmware vergleichen |
| Oberwellen | bei voller Leistung den Empfangs-LO auf 2f bzw. 3f stellen; Ziel ≥ 50 dB |
| Linearität | Zweiton-IMD der eigenen Endstufe messen |
| später, optional | digitale Vorverzerrung (Prinzip „PureSignal“), für die Grundfunktion nicht nötig |

---

## 10. Messtechnik: der vorhandene Spektrumanalysator

- **Welches Modell?** Dann lässt sich einschätzen, was er kann.
- **Eingang schützen:** nie direkt an den Sender. Ein Leistungs-Dämpfungsglied (z. B. 40 dB, ≥ 30 W) oder
  einen Auskoppler an der Dummy-Load dazwischen. Maximalen Eingangspegel beachten (oft +20 bis +30 dBm).
  Am besten misst er bei etwa −20 bis −30 dBm am Eingang.
- **Eigene Verzerrung erkennen:** Wird eine Oberwelle beim Zuschalten von 10 dB Dämpfung relativ zum Träger
  kleiner, entsteht sie im Analysator selbst.
- **Pegel prüfen:** einen Sinus an 50 Ω mit dem Oszilloskop messen (632 mV Spitze-Spitze = 0 dBm) und mit der
  Anzeige des Analysators vergleichen.
- **Frequenz prüfen:** gegen eine TCXO- oder GPS-Referenz oder eine bekannte Station.
- **Was wir brauchen:**

  | Messung | typischer Wert |
  |---|---|
  | Oberwellen | −50 bis −60 dBc |
  | Zweiton-IMD | −30 bis −40 dBc |
  | Träger- und Seitenbandunterdrückung | ≈ −50 dB |

  Dafür reichen rund 70 dB Dynamik. Ältere Laborgeräte schaffen das in aller Regel.

---

## 11. Kosten (aktualisiert, grobe Schätzung bei Bezug über LCSC/JLC)

| Baugruppe | Kosten |
|---|---|
| Hauptplatine (Pico 2, Synthesizer, 2 Mischer, Codec, OPV, Exciter, 5-W-Endstufe, T/R, SWR, Versorgung) | 30–40 € |
| Bandbank, alle vier Bänder (12 Relais, Treiber, Netzwerk, Tiefpass und Bandpass je Band) | ≈ 18–25 € (das G6K-2 kostet bei LCSC etwa 1–1,5 €); ein Band allein ≈ 5–7 € |
| Bedienteil (TFT, Drehgeber, Tasten, NF-Verstärker, Buchsen) | 7–10 € |
| Bestückung bei JLC (Rüstkosten anteilig bei 5–10 Stück) | 3–8 € |
| **Gerät 5 W, eigenständig** | **≈ 60–80 € mit vier Bändern, ≈ 45–65 € mit einem** |
| Nur USB (ohne Bedienteil) | ≈ 50–70 € mit vier Bändern |
| 25-W-Endstufe (inkl. Kühlkörper, Tiefpass, Relais) | ≈ 25–40 € |
| Akku-Modul (4S LiFePO4, BMS, Laden) | ≈ 25–40 € |

Ehrlich gesagt: Mit linearem Sender und vollwertigem Bedienteil landen wir eher bei 50–60 €. Vier Bänder auf der
Platine kosten ≈ 15–20 € mehr als eines; ein Einband-Gerät bleibt nahe an der alten Schätzung. Unter 50 € bleibt
erreichbar mit Sammelbestellung, JLC-Basisteilen und einem schlanken Bedienteil (OLED statt TFT). OSW v0.2 lässt
die Hybrid-Teile weg (10. 12. 2026); ihr 4″-Display steckt in diesen Zahlen noch nicht.

---

## 12. Fahrplan (aktualisiert)

| Phase | Inhalt |
|---|---|
| **1** | Si5351-Schnelltest (ein Abend, Pico 2, Si5351-Modul, Steckbrett): I²C-Takt, Übernahme mehrbytiger Updates (auf einmal oder byteweise), Verzögerung und Einschwingen, Phasengenauigkeit und IMD der gemessenen Phase (größtes Polar-Risiko). Firmware und Auswertung sind fertig ([firmware/si5351-quicktest](../../firmware/si5351-quicktest/)) |
| **2a** | Entwicklungsplatine v0.1: Empfänger (74LVC74A, 74CBT3253C, OPV, Codec), Polar-Sender (Schalt-Endstufe 3 × BS170, Hüllkurvenwandler) und Hybrid-Option, mit Trennstellen und Messpunkten. Codec-Vergleich, DSP-Grundgerüst (SSB-Empfang). Messungen: AM-AM, AM-PM, Durchgriff, IMD nach Kalibrierung, Oberwellen |
| **2b** | parallel dazu: PA25 entwerfen (Buchsen wie in Kap. 5.3), simulieren, erster Aufbau |
| **3** | OSW v0.2, die Produktplatine (Schaltplan vom 10. 12. 2026): alles bestückt, das 4″-Display auf der Platine; Grundriss (platziert am 10. 12. 2026), geroutet (15. 12. 2026), erster Aufbau |
| **4** | Firmware: SSB, CW und Digital über USB, Bedienung, Selbsttest und Kalibrierung |
| **5** | v1.0, Testbauer, Gehäuse, Akku-Modul, PA25 v1.0, Antennentuner (Kap. 5.2) |
| danach | AM/FM (v1.1/v1.2), ggf. Kernmodul (SOM), ggf. digitale Vorverzerrung |

---

## 13. Offene Punkte

1. ~~Folgebänder~~ → angenommen (§1), am 4. 12. 2026 erweitert: 80, 40, 20 und 10 m auf der Platine (Kap. 4.7). **Folgebänder nach 20 m?** Vorschlag: 40 m (sehr beliebt) und 10 m (bringt FM mit).
2. ~~Display~~ → angenommen (§1). **Display:** 2″-TFT mit Wasserfall oder OLED (billiger, sparsamer)? Vorschlag: TFT.
3. ~~Akku~~ → angenommen (§1). **Akku:** schon im ersten Gehäuse eingebaut oder als späteres Modul? Vorschlag: später; die Hauptplatine wird akkutauglich ausgelegt.
4. **Spektrumanalysator:** welches Modell?
5. ~~Doku-Sprache~~ → entschieden (§1). **Doku-Sprache:** öffentlich Englisch, Arbeitsdokumente Deutsch? Vorschlag: ja.
6. ~~Bauform~~ → angenommen (§1). **Bauform:** einverstanden mit Kap. 8 (Hauptplatine mit Pico-2-Sockel, Bandmodul, Bedienteil; Kernmodul später)? Seit 4. 12. 2026 sitzt die Bandbank auf der Hauptplatine.
7. ~~Repo~~ → angelegt (§1). **Repo-Grundgerüst:** README, Lizenzdateien, Ordnerstruktur und Git jetzt anlegen? Name „OpenShortWave“ beibehalten?
8. ~~Sendeprinzip~~ → entschieden: Polar mit Hybrid-Option (§1); OSW v0.2 lässt den Hybrid weg (10. 12. 2026).
9. ~~Entwicklungsplatine~~ → entschieden (§1, 3. 12. 2026). **Gleich eine Entwicklungsplatine** statt
   Steckbrett-Prototyp und Sender-Testplatine? Vorschlag: ja, als testbare Entwicklungsplatine v0.1 (Trennstellen
   zwischen den Baugruppen, Messpunkte, Hybrid-Option), vorher ein Abend Si5351-Schnelltest mit Pico 2 und
   Si5351-Modul; eine zweite Platinenrunde v0.2 fest einplanen.
10. **Schaltplan-Review:** Ein Experte prüft den Schaltplan von v0.2; noch offen (die Platine ist seit dem
    15. 12. 2026 geroutet).
11. ~~TCXO X301~~ → entschieden (5. 12. 2026): X301 in 2,0 × 1,6 mm mit Würth 830410004801 (IQD IQXT-602),
    zweite Quelle Epson TG2016SMN; X302 in 3,2 × 2,5 mm als unbestückte Option, R306/R309 an Pin 1. Seit
    8. 12. 2026 ist X302 Würth 830410011101 (IQD IQXT-604), zweite Quelle CTS, und C304 hat 100 nF
    (Si5351-Datenblatt, Figure 14). Muster beider Würth-Teile und typische Werte fürs Phasenrauschen sind bei
    Würth angefragt. Seit 10. 12. 2026 ist X301 allein das Teil in 3,2 × 2,5 mm: Würth 830410011101, zweite Quelle
    CTS 525L25010ITR.
12. ~~Touch~~ → vorbereitet (5. 12. 2026): die kapazitiven Module an I2C1, die resistiven über eine
    I²C-SPI-Brücke, kein Pin des Pico (Kap. 4.8). Seit v0.2 nur resistiv, über die Brücke.
13. ~~Drehgeber-Achse~~ → entschieden (11. 12. 2026): eine ebene Frontplatte über dem Display, dessen Glas 22,65 mm
    über der Platine liegt, über den T68-Ringkernen (≈ 18,8 mm). Der Drehgeber bekommt eine Achsverlängerung mit
    Knopf (seine Achse endet 26,6 mm über der Platine), jeder Taster einen Stößel mit Kappe (Kap. 4.8).
