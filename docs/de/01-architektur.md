# OpenShortWave – Architektur v1 (Arbeitsstand)

> Stand: 3. Dezember 2026 · baut auf [00-recherche-und-konzept.md](00-recherche-und-konzept.md) auf.
> **Ändert die dortige Empfehlung:** Die Lizenzen werden **freizügig**.
> **Sendeprinzip entschieden (2. 12. 2026): Polar**, Grundlage [02-polar-simulation.md](02-polar-simulation.md).
> Kap. 3–5 beschreiben teilweise noch den linearen Entwurf; die Polar-Fassung der Baugruppen folgt.
> **Arbeitsfassung (Deutsch).** Öffentliche Fassung auf Englisch: [../01-architecture.md](../01-architecture.md);
> Ergebnisse: [README](../../README.md) und [../02-polar-simulation.md](../02-polar-simulation.md).

---

## 1. Entscheidungen

| Thema | Entscheidung | Begründung / Bemerkung |
|---|---|---|
| Band | **20 m** zuerst (Klasse A vorhanden) | weitere Bänder über steckbare Bandmodule |
| Betriebsarten v1 | **SSB** Pflicht; **CW** und **FT8/Digimodes über USB**, wenn ohne Mehraufwand | alles reine Firmware |
| AM / FM | kommen später (Roadmap); die Hardware wird von Anfang an dafür ausgelegt | Kap. 7 |
| Sendeprinzip | **Polar** (2. 12. 2026): Schalt-Endstufe mit Hüllkurvenwandler. Den Takt liefert der Si5351 (Standard); die Hybrid-Teile (QSE, Begrenzer, Umschalter) kommen als Bestückungsoption auf dieselbe Platine | weniger Hardware, kein Kühlkörper, weniger Wickeln, Qualität aus der Software ([02](02-polar-simulation.md) §5). Ob die Hybrid-Teile ins Seriengerät kommen, entscheiden Messungen |
| Bedienung | **eigenständig** (Display, Drehgeber, Lautsprecher, Mikrofon) **und über USB** (Audio + CAT) | |
| Aufbau | SMD bestücken lassen (JLCPCB), bedrahtete Teile und Spulen selbst | Spulen wickeln ist ok |
| Leistung | **5 W** im Gerät; **25-W-Endstufe** als eigenes Modul (intern oder extern), die von Anfang an mitentwickelt wird | Kap. 5 |
| Versorgung | 9–16 V; Ziel ist Akkubetrieb mit 18650 oder 21700 | Kap. 6 |
| Lizenzen | freizügig: **CERN-OHL-P-2.0** (Hardware), **MIT** (Firmware), **CC BY 4.0** (Doku) | MIT-Code aus uSDX und Pi Pico Rx bleibt nutzbar; **keinen GPL-Code** übernehmen |
| Zielgruppe | Funkamateure weltweit | |
| Doku-Sprache | öffentlich **Englisch** (README, Forschungsbericht, Diagramme), Arbeitsdokumente **Deutsch** (`docs/de/`) | 2. 12. 2026 |
| Repo | **OpenShortWave**, [github.com/TechnikWeber/OpenShortWave](https://github.com/TechnikWeber/OpenShortWave) | 2. 12. 2026 |
| Folgebänder, Display, Akku, Bauform | Vorschläge aus §13 angenommen: 40 m und 10 m als nächste Bänder, TFT, Akku als späteres Modul (Hauptplatine akkutauglich), Bauform nach Kap. 8 | pauschale Zustimmung am 2. 12. 2026 |
| Prototyp | **Entwicklungsplatine v0.1** statt Steckbrett-Prototyp und Sender-Testplatine: Empfänger, Polar-Sender und Hybrid-Option auf einer testbaren Platine mit Trennstellen und Messpunkten; vorher ein Abend **Si5351-Schnelltest**; eine zweite Platinenrunde v0.2 ist eingeplant | 3. 12. 2026; Schnelltest: [firmware/si5351-quicktest](../../firmware/si5351-quicktest/) |

---

## 2. Gesamtarchitektur

```
EMPFANGEN
  Antenne → T/R-Relais → Bandpass ──────→ QSD ─────────→ 2 × OPV ──→ Codec-ADC ──→ RP2350
                         (Bandmodul)      (74CBT3253)    (I und Q)    (I²S)         (Pico 2)
                                             ↑ LO_RX = Si5351 CLK0 (4·f) → Teiler ÷4 (0°/90°)

SENDEN
  RP2350 → Codec-DAC → 4 × OPV (I+ I− Q+ Q−) → QSE ─────────→ kleiner Tiefpass → Vorstufe → Treiber
                                               (74CBT3253)   (Bandmodul)
                                                  ↑ LO_TX = Si5351 CLK1 (4·f) → Teiler ÷4
         → 2 × IRF510 Gegentakt AB → Tiefpass 5 W → SWR-Brücke → T/R-Relais → Antenne
                                      (Bandmodul)

DRUMHERUM
  Si5351 CLK2   Testsignal für Selbsttest und Kalibrierung
  RP2350        USB (Audio, CAT, Firmware-Update) · Bedienteil (TFT, Drehgeber, Tasten, NF, Mikrofon)
                Zubehörbuchse für die 25-W-Endstufe · Strom- und Temperaturmessung · Auto-Bias
  Versorgung    9–16 V: Netzteil, Akku-Modul (3S Li-Ion) oder USB-C-PD-Powerbank
```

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
| Bänder | Endstufe bandabhängig abgestimmt | Endstufe breitbandig, nur die Filter im Bandmodul hängen vom Band ab |

Mehrkosten gegenüber Polar mit Si5351: etwa 4–6 € und ein kleiner Kühlkörper (Aufschlüsselung je Variante in
[02-polar-simulation.md](02-polar-simulation.md) §5).

---

## 4. Baugruppen

### 4.1 Synthesizer
- **Si5351A-B-GT oder MS5351M** (MSOP-10, 3 Ausgänge, pinkompatibel), **25-MHz-TCXO**.
- **CLK0 = 4·f_RX** → Teiler 74AC74 oder 74LVC74A (Johnson-Zähler) → Steuerleitungen des QSD. Die Phasen
  0/90/180/270° stimmen durch die Logik exakt.
- **CLK1 = 4·f_TX** → zweiter Teiler → QSE.
- **CLK2** bleibt frei für Testsignale (Selbsttest, I/Q-Kalibrierung, Referenzpegel fürs S-Meter).
- Vorteile:
  - Empfangs- und Sende-LO sind **getrennt**. Das ermöglicht Split-Betrieb, CW-Ablage und Kalibrieren mit Frequenzversatz.
  - Es funktioniert auf allen Bändern von 160 bis 10 m (4·1,8 = 7,2 MHz bis 4·29,7 = 118,8 MHz) ohne VCO-Tricks.
- Noch prüfen: ob die gewählte Logikfamilie des Teilers die ≈ 119 MHz Eingangstakt für 10 m schafft.

### 4.2 Empfänger
- Bandpass (Bandmodul) → einseitiger Tayloe-QSD (74CBT3253) → zwei rauscharme OPV als Differenzverstärker
  für I und Q → Codec-ADC.
- Kein Übertrager am QSD-Eingang, also nichts zu wickeln.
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
| PCM3060 (TI) | ADC und DAC, 24 bit | TSSOP-16 | ein Chip, einfach, ohne Mikrofonverstärker |
| TLV320AIC3204 (TI) | ADC und DAC, flexible Signalwege, Mikrofonverstärker | QFN-32 | sparsam (gut für den Akku), viele Funktionen |
| WM8731 (Cirrus) | ADC und DAC, Mikrofon- und Line-Eingang | SSOP-28 | sehr lange am Markt, einfach anzusteuern |

Die Entscheidung fällt nach Messungen in Phase 1. Kriterien: Dynamik, 96 kS/s (für einen Hybrid-Sender DAC mit 192 kS/s, siehe 02 §4.6), Verfügbarkeit,
Stromverbrauch, Preis.

### 4.4 Sender (Exciter)
- Codec-DAC (I, Q) → OPV erzeugen I+, I−, Q+ und Q− → **QSE** (eigener 74CBT3253) → kleiner Tiefpass gegen
  die LO-Oberwellen des Schaltmischers (Bandmodul) → Vorstufe.
- Pegel am QSE-Ausgang etwa −10 bis 0 dBm.
- Gegenseitenband und Trägerrest unterdrückt die Software über die I/Q-Kalibrierung (Amplitude, Phase,
  DC-Offset). Ziel: mindestens 50 dB.

### 4.5 Endstufe 5 W
- Die Kette:
  - Vorstufe: Breitband-Gegenkopplungsverstärker mit 2N3904 o. ä. oder ein MMIC, +15 bis +20 dB.
  - Treiber: z. B. 2 × BD139 im Gegentakt wie beim uBITX, ≈ 0,3–0,5 W.
  - Endstufe: **2 × IRF510 im Gegentakt, Klasse AB**.
- **Breitbandig:** Die Übertrager sitzen auf Ferrit (Doppellochkern BN-43-202, Ringkerne FT37-43). Die Endstufe ist
  damit bandunabhängig.
- **Auto-Bias statt Trimmer:** Der Controller stellt die Gate-Vorspannung per PWM mit RC-Filter ein, misst den
  Ruhestrom über einen Shunt und regelt nach. Ein Temperaturfühler am Kühlkörper gleicht die Erwärmung aus.
- Der Ausgangsübertrager wird so dimensioniert, dass ≈ 5 W schon bei Akkuspannung (≈ 11 V) erreicht werden.
  An 13,8 V bleibt Reserve.
- Kühlung: bei Dauerstrich (FT8, FM) ≈ 5–6 W Verlust → kleiner Kühlkörper oder das Gehäuse als Kühlfläche.
- Auf 10 m verstärkt der IRF510 weniger, dort gibt es etwas weniger Leistung. 20 m betrifft das nicht.
- Alternativen für Phase 2: RD06HHF1 (sauberer bis 30 MHz, aber schwer zu beschaffen und oft gefälscht) oder
  BS170 im Gegentakt (billiger, ≈ 2–3 W).

### 4.6 T/R-Umschaltung, SWR, Schutz, Messpfad
- **Relais** für die Antennenumschaltung: robust und Standard. Halbduplex reicht für SSB, CW mit Semi-BK.
- **SWR-Brücke** (Tandem-Match mit zwei kleinen Ringkernen FT37-43) → Vor- und Rücklauf an den Pico-ADC →
  Leistungsanzeige und Schutz (Leistungsrücknahme bei hohem SWR).
- Strom- und Temperaturüberwachung der Endstufe.
- **Definierter Messpfad**: eine stark gedämpfte, resistive Auskopplung vom Antennenausgang zum Empfänger. Darüber
  laufen Selbsttest und Sendekalibrierung.
- Empfängerschutz während des Sendens (Relais und Begrenzerdioden).

### 4.7 Bandmodul (steckbar)
- Kleiner Bandpass (Empfang), kleiner Tiefpass (Sender nach dem QSE), Leistungs-Tiefpass 7. Ordnung (5 W).
- **Kleines EEPROM** (z. B. 24C02, etwa 10 Cent) mit Band-Kennung, Sollkurve der Filter und Kalibrierwerten.
  Die Firmware erkennt das gesteckte Band und vergleicht im Selbsttest mit der Sollkurve.
- Am NanoVNA prüfbar (Pads oder SMA-Footprints).

### 4.8 Bedienteil
- Eigene Platine hinter der Frontplatte, per Flachbandkabel angeschlossen.
- 2,0–2,4″-IPS-TFT (ST7789, 320 × 240) mit Spektrum und Wasserfall, Drehgeber mit Taster, 4–6 Tasten über einen
  I²C-Portexpander, NF-Verstärker für den Lautsprecher, Buchsen für Mikrofon (Elektret, ggf. mit PTT),
  Kopfhörer und Morsetaste/Paddle.

### 4.9 USB
- USB-Audio (UAC2, 48 kHz) und eine virtuelle serielle Schnittstelle (CAT, z. B. Kenwood-TS-480-kompatibel):
  FT8 mit WSJT-X über ein einziges Kabel.
- Firmware-Update per Drag & Drop (UF2-Bootloader des RP2350), auslösbar über einen Menüpunkt.
- Der Pico 2 hat Micro-USB. Für eine USB-C-Buchse am Gehäuse gibt es zwei Wege: USB über die Testpunkte des
  aufgelöteten Pico nach außen führen, oder ein Pico-2-kompatibles Board mit USB-C nehmen. Noch zu entscheiden.

### 4.10 Stromversorgung
- Eingang 9–16 V: 3S Li-Ion, 4S LiFePO4, 12-V-Akku, 13,8-V-Netzteil oder USB-C-PD-Powerbank mit 12/15 V.
- Verpol- und Überstromschutz.
- 5 V aus einem Schaltregler, dessen Schaltfrequenz und Filterung keine Pfeifstellen in den Bändern erzeugen;
  3,3 V per LDO. Die Endstufe hängt direkt an der Eingangsspannung.
- Optional ein **USB-C-PD-Trigger-IC**: Dann läuft das Gerät an jeder handelsüblichen Powerbank mit 15 V.
- GPIO-Bedarf (Codec, Synthesizer, TFT, Drehgeber, PTT, Taste, Relais, Bias, Bandmodul, Zubehörbuchse) ist für
  den Pico 2 knapp. Relais, Tasten und Bandsteuerung laufen deshalb über einen I²C-Portexpander.

---

## 5. 25-W-Endstufe „PA25“

**Grundidee:** Das Hauptgerät ist mit 5 W komplett. Die 25-W-Endstufe ist ein eigenständiger Verstärker mit
eigenem Tiefpass, eigenem Relais und eigenem Schutz. Dieselbe Platine passt **intern** (größeres Gehäuse,
gemeinsamer Kühlkörper) oder **extern** (eigenes Gehäuse).

**Warum nicht gleich 25 W im Hauptgerät?** Kühlkörper, ≈ 4 A Strom, Gehäusegröße und Preis stünden dem kleinen
Portabelgerät im Weg. Die 5-W-Stufe ist zugleich der ideale Treiber für die große Endstufe.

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
| Steuerung | Zubehörbuchse (z. B. RJ45): PTT, Bandinformation (I²C/UART), Vor- und Rücklauf, Temperatur, ALC |

**Leistung nach Faustformel (Gegentakt):** P ≈ (2·(U_B − U_sat))² / (2·R_DD). Mit R_DD = 12,5 Ω und U_sat ≈ 1,5–2 V ergibt das:

| Versorgung | Leistung |
|---|---|
| 13,8 V | ≈ 22–24 W |
| 12,6 V (voller 3S-Akku) | ≈ 18 W |
| 11 V (3S-Akku nominal) | ≈ 13 W |

**25 W brauchen also 13,8 V** (Netzteil oder 4S LiFePO4).

**Intern oder extern?** Beides geht mit derselben Platine:
- **intern** als Basisstation in einem größeren Gehäuse;
- **extern** als eigenes Kästchen, dann auch an anderen QRP-Geräten nutzbar. Dafür braucht es das Dämpfungsglied
  und eine manuelle Bandwahl, später eventuell einen eigenen kleinen Controller mit Frequenzzähler.

---

## 6. Akku und Stromversorgung

| Option | Spannung | Energie (Beispiel) | Eignung |
|---|---|---|---|
| 3S Li-Ion 18650 | 9–12,6 V (nominal 10,8 V) | 1P ≈ 35 Wh, 2P ≈ 70 Wh | 5 W gut; 25 W nur ≈ 13–18 W |
| **3S Li-Ion 21700** | 9–12,6 V | 1P ≈ 50–54 Wh | 5 W gut; **kompakter Kompromiss** |
| 4S LiFePO4 (26650/18650-LFP) | 10–14,6 V (nominal 12,8 V) | ≈ 20–40 Wh | ideal für 13,8-V-Technik und sicherere Chemie, aber weniger Energie |
| USB-C-PD-Powerbank (15 V) | 15 V | je nach Bank 40–100 Wh | keine eigene Akkuelektronik nötig |

**Laufzeit grob geschätzt** (3S1P 21700, ≈ 50 Wh):

| Betrieb | Laufzeit |
|---|---|
| Empfang (≈ 1–1,5 W) | über 30 h |
| SSB gemischt | ≈ 15 h |
| FT8 | ≈ 6–8 h |

**Dazu gehört:**
- ein BMS (Schutz vor Überladung, Tiefentladung und Überstrom, Zellausgleich);
- Laden über USB-C-PD mit einer 3S-Ladeschaltung;
- nur Markenzellen (Samsung, Molicel, LG, Murata) von seriösen Händlern, denn Fälschungen sind häufig;
- die Flugreise-Grenze von 100 Wh.

**Empfehlung:**
- Die Hauptplatine wird von Anfang an für 9–16 V und sparsamen Betrieb ausgelegt.
- Der Akku kommt als **eigenes Modul** (Halter, BMS, USB-C-Laden) zusammen mit dem Gehäuse in Phase 5. Bis dahin
  laufen externe Akkus oder eine PD-Powerbank.
- 25 W eher an 4S LiFePO4 oder am Netzteil.

---

## 7. AM und FM (Roadmap)

**Hardware von Anfang an tauglich machen** (kostet so gut wie nichts):
- Abtastrate 48/96 kS/s und Basisband mindestens ±20 kHz.
- Endstufe und Kühlung für Dauerstrich auslegen (FT8 braucht das ohnehin).
- Bandmodule für 10 m (FM) und 80/40 m (AM) kommen später.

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
| v1.2 | AM- und FM-Senden, zusammen mit dem 10-m-Bandmodul |

---

## 8. Bauform: Shield, Dev-Board-Sockel oder SOM?

| Variante | Vorteile | Nachteile | Urteil |
|---|---|---|---|
| **Eine Hauptplatine** (dazu Bandmodul und Bedienteil) | am günstigsten, kurze Signalwege, wenige Steckverbinder, einfach zu bestellen | weniger wiederverwendbar | **v1** |
| **Pico-2-Sockel** (Dev-Board aufgelötet oder gesteckt) | Controller tauschbar und reparierbar, überall erhältlich (bis 2040), keine feine Controller-Bestückung, Pico 2 W (WLAN/Bluetooth) als Option | etwas Bauhöhe; Digitalstörungen nahe an der HF (beherrschbar) | **ja, Teil von v1** |
| **Sockel für mehrere Dev-Boards** (Pico, ESP32, STM32, Teensy, Arduino) | Nutzer nimmt „sein“ Board | Firmware je Plattform (PIO gibt es nur beim RP2xxx; I²S, ADC und USB-Audio sind überall anders), der Testaufwand vervielfacht sich | **nein** |
| **Raspberry-Pi-HAT** (Linux) | viel Rechenleistung, große Displays, FT8-Decoder im Gerät | Stromverbrauch (schlecht für Akku), Bootzeit, SD-Karte, die Lieferbarkeit der Boards schwankte 2021–23 | nicht für v1 |
| **SOM / Kernmodul** (Pico, Synthesizer, Mischer, Codec als fertiges Modul) | andere bauen eigene Geräte drumherum (auf KW gibt es so etwas noch nicht, auf UKW etwa den SA818), feine SMD-Teile nur auf dem kleinen Modul, Trägerplatinen bastlerfreundlich, der Kern ist unabhängig testbar | zusätzliche Steckverbinder oder Lötkante, Empfängereingang im µV-Bereich über die Modulgrenze (Schirmung), Schnittstelle (Pins und Software-API) muss stabil gepflegt werden, 2–5 € Mehrkosten | **v2, wenn v1 läuft** |

**Empfehlung:**
- v1 besteht aus der Hauptplatine mit Pico-2-Sockel, dem steckbaren Bandmodul, der Bedienteil-Platine, einer
  Zubehörbuchse für die PA25 und später einem Akku-Modul.
- Den **Kernbereich** (Pico, Synthesizer, Mischer, Codec) legen wir als zusammenhängenden, abgeschirmten Block mit
  klar definierten Signalen an seiner Grenze an. So wird er in v2 ohne Neuentwicklung zum Kernmodul „OSW-Core“,
  falls die Community das will.

---

## 9. Selbsttest und Kalibrierung (angepasst)

Bleibt ein Kernmerkmal. Mit dem linearen Sender wird es sogar einfacher, weil der QSE beliebige Testsignale erzeugen kann.

| Was | Wie |
|---|---|
| I/Q-Balance beim Empfang | Testton aus CLK2, Spiegelfrequenz messen, Korrekturwerte speichern |
| I/Q-Balance und Trägerrest beim Senden | in die Dummy-Load senden, Empfangs-LO versetzen (dank getrennter LOs), Gegenseitenband und Trägerrest messen, korrigieren; Ziel ≥ 50 dB |
| Ruhestrom der Endstufe | Auto-Bias beim Einschalten und regelmäßig im Empfang |
| Filter (Wickelfehler) | schwachen Träger über den Messpfad durchstimmen, mit der Sollkurve im EEPROM des Bandmoduls vergleichen |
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
| Bandmodul 20 m | 3–5 € |
| Bedienteil (TFT, Drehgeber, Tasten, NF-Verstärker, Buchsen) | 7–10 € |
| Bestückung bei JLC (Rüstkosten anteilig bei 5–10 Stück) | 3–8 € |
| **Gerät 5 W, eigenständig** | **≈ 45–60 €** |
| Nur USB (ohne Bedienteil) | ≈ 35–50 € |
| 25-W-Endstufe (inkl. Kühlkörper, Tiefpass, Relais) | ≈ 25–40 € |
| Akku-Modul (3 × 21700 Markenzellen, BMS, Laden) | ≈ 20–30 € |

Ehrlich gesagt: Mit linearem Sender und vollwertigem Bedienteil landen wir eher bei 50–60 €. Unter 50 € bleibt
erreichbar mit Sammelbestellung, JLC-Basisteilen und einem schlanken Bedienteil (OLED statt TFT).

---

## 12. Fahrplan (aktualisiert)

| Phase | Inhalt |
|---|---|
| **1** | Si5351-Schnelltest (ein Abend, Pico 2, Si5351-Modul, Steckbrett): I²C-Takt, Übernahme mehrbytiger Updates (auf einmal oder byteweise), Verzögerung und Einschwingen, Phasengenauigkeit und IMD der gemessenen Phase (größtes Polar-Risiko). Firmware und Auswertung sind fertig ([firmware/si5351-quicktest](../../firmware/si5351-quicktest/)) |
| **2a** | Entwicklungsplatine v0.1: Empfänger (74AC74, 74CBT3253, OPV, Codec), Polar-Sender (Schalt-Endstufe 3 × BS170, Hüllkurvenwandler) und Hybrid-Option, mit Trennstellen und Messpunkten. Codec-Vergleich, DSP-Grundgerüst (SSB-Empfang). Messungen: AM-AM, AM-PM, Durchgriff, IMD nach Kalibrierung, Oberwellen |
| **2b** | parallel dazu: PA25 entwerfen, simulieren, erster Aufbau |
| **3** | Platinen v0.2: Hauptplatine, Bandmodul 20 m, Bedienteil |
| **4** | Firmware: SSB, CW und Digital über USB, Bedienung, Selbsttest und Kalibrierung |
| **5** | v1.0, Testbauer, Gehäuse, Akku-Modul, PA25 v1.0 |
| danach | AM/FM (v1.1/v1.2), weitere Bandmodule, ggf. Kernmodul (SOM), ggf. digitale Vorverzerrung |

---

## 13. Offene Punkte

1. ~~Folgebänder~~ → angenommen (§1). **Folgebänder nach 20 m?** Vorschlag: 40 m (sehr beliebt) und 10 m (bringt FM mit).
2. ~~Display~~ → angenommen (§1). **Display:** 2″-TFT mit Wasserfall oder OLED (billiger, sparsamer)? Vorschlag: TFT.
3. ~~Akku~~ → angenommen (§1). **Akku:** schon im ersten Gehäuse eingebaut oder als späteres Modul? Vorschlag: später; die Hauptplatine wird akkutauglich ausgelegt.
4. **Spektrumanalysator:** welches Modell?
5. ~~Doku-Sprache~~ → entschieden (§1). **Doku-Sprache:** öffentlich Englisch, Arbeitsdokumente Deutsch? Vorschlag: ja.
6. ~~Bauform~~ → angenommen (§1). **Bauform:** einverstanden mit Kap. 8 (Hauptplatine mit Pico-2-Sockel, Bandmodul, Bedienteil; Kernmodul später)?
7. ~~Repo~~ → angelegt (§1). **Repo-Grundgerüst:** README, Lizenzdateien, Ordnerstruktur und Git jetzt anlegen? Name „OpenShortWave“ beibehalten?
8. ~~Sendeprinzip~~ → entschieden: Polar mit Hybrid-Option (§1).
9. ~~Entwicklungsplatine~~ → entschieden (§1, 3. 12. 2026). **Gleich eine Entwicklungsplatine** statt
   Steckbrett-Prototyp und Sender-Testplatine? Vorschlag: ja, als testbare Entwicklungsplatine v0.1 (Trennstellen
   zwischen den Baugruppen, Messpunkte, Hybrid-Option), vorher ein Abend Si5351-Schnelltest mit Pico 2 und
   Si5351-Modul; eine zweite Platinenrunde v0.2 fest einplanen.
