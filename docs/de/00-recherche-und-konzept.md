# OpenShortWave – Recherche & Architekturkonzept

> Stand: 2. Dezember 2026 · Status: **Recherche**, Entscheidungen stehen in [01-architektur.md](01-architektur.md).
> Arbeitstitel: Projekt *OpenShortWave*, erstes Gerät z. B. *OSW-20* (20 m).
>
> **Überholt:** Der Lizenzvorschlag „Copyleft“ (Kap. 3) gilt nicht mehr, entschieden sind **freizügige Lizenzen**.
> Polar oder linear (Kurzfassung Punkt 4, Kap. 6) wurde nach einer PC-Simulation der Polar-Kette am 2. 12. 2026
> entschieden: **Polar mit Hybrid-Option**. Siehe 01-architektur.md.
> Die steckbaren Bandmodule (Kurzfassung Punkt 4, Kap. 6.4) wurden am 4. 12. 2026 durch eine Bandbank mit Relais
> für 80, 40, 20 und 10 m auf der Platine ersetzt (01-architektur.md, Kap. 4.7).
> **Arbeitsfassung (Deutsch).** Öffentliche Fassung auf Englisch: [../00-research-and-concept.md](../00-research-and-concept.md)

---

## 0. Kurzfassung

1. **Einen HF-Transceiver-Chip gibt es nicht.** Für so etwas ist der Amateurfunkmarkt zu klein.
   Die modernen Selbstbau-Transceiver (uSDX, (tr)uSDX, QMX, uSDR-pico, Pi Pico Rx) bestehen alle aus
   denselben Massenbausteinen: dem Taktgenerator **Si5351**, einem Analogschalter **74CBT3253** als
   Mischer (Tayloe-Detektor) und einem **Mikrocontroller** für die Signalverarbeitung. Das liegt genau
   zwischen „diskret“ und „wenige Teile“.
2. **Software ersetzt Bauteile.** Quarzfilter, Phasenschieber, BFO, Produktdetektor, AGC,
   Sprachkompressor und fast alle Abgleichpunkte übernimmt die Firmware. Übrig bleiben etwa 8 ICs,
   eine Handvoll Transistoren und die Filter.
3. **SSB ohne Linear-Endstufe funktioniert.** uSDX/(tr)uSDX haben gezeigt, dass Polarmodulation (EER) mit
   einer billigen Schalt-Endstufe geht. QRP Labs hat 2025 beim QMX gezeigt, dass sie mit einem
   32-bit-Controller und Selbstkalibrierung **gut** wird: IMD3 ≈ −34 dBc, das ist etwa das Niveau eines Elecraft KX2.
4. **Empfehlung:** ein „Polar-SDR“ mit
   - **RP2350** (Raspberry Pi Pico 2, Lieferzusage bis mindestens 2045),
   - **Si5351A oder dem pinkompatiblen MS5351M** (zwei Hersteller),
   - einem einseitigen Tayloe-Empfangsmischer,
   - einem 24-bit-Audio-ADC,
   - einer BS170-Schalt-Endstufe und einem linearen Amplitudenmodulator.

   Die bandabhängigen Teile kommen auf ein **steckbares Bandmodul**: zuerst 20 m, weitere Bänder später
   ohne neue Hauptplatine. USB-Audio und CAT sind eingebaut, FT8 läuft also mit einem einzigen Kabel.
5. **Wodurch wir uns abheben würden:**
   - komplett offen (Hardware und Firmware, mit klaren Lizenzen),
   - ein moderner, langlebiger Controller statt des ATmega328,
   - vor allem **Selbsttest und Selbstkalibrierung**: Das Gerät vermisst seinen eigenen Tiefpass
     („Ringkern richtig gewickelt?“), prüft seine Oberwellen und kalibriert I/Q-Balance und
     SSB-Vorverzerrung selbst. Keine Trimmer, kein Abgleich, kein Messpark.
6. **FPGA:** technisch kein Problem, denn HF ist für ein FPGA langsam. Für dieses Ziel aber zu teuer, zu
   komplex und zu abhängig von knappen Chips (der Hermes-Lite 2 stand wegen Chipknappheit still).
   Nicht für Version 1.
7. **Kosten:** unter 50 € für die Elektronik eines 20-m-Geräts sind realistisch, wenn man über LCSC/JLCPCB
   oder per Sammelbestellung einkauft. Zum Vergleich: Die (tr)uSDX-Sammelbestellung lag bei ≈ 47 € pro Bausatz.
   Kauft man einzeln bei deutschen Distributoren, sind es eher 50–80 €.
8. **Forken?** (tr)uSDX steht unter CC BY-ND, Bearbeitungen sind verboten. Ein Fork ist also nicht erlaubt.
   Die ältere uSDX-Firmware und Pi Pico Rx sind **MIT**-lizenziert. Deren Code und Algorithmen dürfen wir
   mit Namensnennung übernehmen. Vorschlag: eigenes Repo, eigene KiCad-Hardware, MIT-Code gezielt wiederverwenden.
9. **Achtung:** In Deutschland sind 20 m und 40 m **nur für Klasse A** freigegeben (AFuV Anlage 1).

---

## 1. Ziele und Randbedingungen (wie ich dich verstanden habe)

| Ziel | Bemerkung |
|---|---|
| Offene Hardware **und** Software auf GitHub | Lizenzwahl siehe Kap. 3 |
| Einfach nachbaubar | wenige Fehlerquellen, keine Spezialwerkzeuge, gute Doku |
| Möglichst diskret, keine kurzlebigen Spezialchips | über viele Jahre lieferbar, mit Zweitquellen |
| Möglichst wenige Teile | Zielkonflikt mit „diskret“, siehe Kap. 4.1 |
| Günstig, unter 50 € | notfalls Einband-Gerät (20 m), Mehrband optional |
| SSB (Sprechfunk) | weitere Betriebsarten offen |
| Ringkerne wickeln ist ok | aber: Wie prüft man die Wicklung? Wie kalibriert man? Siehe Kap. 7 |
| Erst die Platine, Gehäuse später | |

---

## 2. Was es schon gibt

| Projekt | Prinzip | Bänder / Leistung | SSB senden | Preis | Offenheit |
|---|---|---|---|---|---|
| **uSDX** (PE1NNZ, 2019–21) | Tayloe-QSD, DSP im ATmega328P | 160–10 m, bis 5 W PEP | Polar/EER: Phase über Si5351 (4,8 kS/s), Amplitude per PWM, Klasse-E-PA. Eigene Angabe: IMD3 −33 dBc | viele China-Nachbauten | Firmware **MIT** (laut Quelltext-Kopf), Schaltplan veröffentlicht |
| **(tr)uSDX** (DL2MAN + PE1NNZ) | wie uSDX, kompakt, zwei Platinen | 80/60/40/30/20 m, ≈ 5 W bei 13,8 V, PA-Wirkungsgrad ≈ 85 % | wie uSDX | ≈ 47 €/Bausatz (Sammelbestellung, ohne Gehäuse) | **CC BY-ND 4.0** (keine Bearbeitungen), Firmware als personalisierte Hex-Datei |
| **QMX / QMX+** (QRP Labs, G0UPL) | Embedded-SDR, 24-bit-ADC PCM1804, STM32 (Cortex-M4, 168 MHz) | 80–20 m u. a. bzw. 160–6 m, 5 W | Polar: MS5351M mit 12 kS/s, linearer Amplitudenmodulator, Selbstkalibrierung. IMD3 ≈ −40 dB PEP (≈ −34 dBc) | kommerziell | **geschlossen**, Firmware verschlüsselt |
| **uSDR-pico** (A. te Marvelde) | Si5351 → QSD/QSE, RP2040 mit internem ADC, mehrere Modulplatinen | „highly experimental“ | QSE und Linear-PA | Selbstbau | eigene Formulierung („nicht-kommerziell frei, kommerziell mit Verweis“), keine Standardlizenz |
| **Pi Pico Rx** (J. Dawson) | Tayloe-QSD, **LO direkt aus dem PIO des RP2040**, interner ADC | Empfang 0–30 MHz | nur Experimente (Zweig `xcvr`) | sehr günstig | **MIT** |
| **Hermes-Lite 2** | Direktabtastung: FPGA + AD9866 (12-bit-ADC/DAC) | 160–10 m, 5 W | linear, im FPGA | mehrere hundert € | offen; die Produktion stockte wegen Chipknappheit |
| **zBitx** (HF Signals, VU2ESE) | SDR auf Raspberry-Pi-Basis (Linux) | 80–10 m, 5 W | linear | 149–199 $, v2 (2026) 269 $ | Schaltplan, Platine und Software unter **GPL-3.0** |
| **BITX20/40, uBITX** (VU2ESE) | klassischer Superhet mit Quarzfilter und bidirektionalen Stufen | 20 m, 40 m bzw. 80–10 m | analog, Linear-PA | BITX40 kostete damals 59 $ | Schaltungen offen veröffentlicht |
| **ADX** (WB2CBA) | ATmega328 + Si5351 + BS170 | 4 Bänder | **kein SSB**, nur FT8 und Ähnliches | sehr günstig | ADX UnO V1.3 „fully open source“ |
| **RP2040-Minimal-Transceiver** (Riyas, 2026) | Empfängerchip Si4732, Si5351 als Sender, RP2040 | 2 Bänder | **kein SSB**, nur FT8/WSPR/CW | Selbstbau | nur „nicht-kommerziell“ |

### Was wir daraus lernen

- **Polar/EER mit Schalt-Endstufe ist der Weg mit den wenigsten Teilen zu SSB.** Die Qualität hängt an der
  Rechenleistung und an der Kalibrierung, nicht an der Hardware. Die uSDX-Hardware ist minimal, mit
  dem 8-bit-Controller bleibt die Signalqualität aber begrenzt: Mit 4,8 kS/s ist die Modulationsbandbreite zu
  klein. Der QMX nutzt dasselbe Prinzip mit 12 kS/s, 32-bit-Controller und Selbstkalibrierung und kommt damit auf
  IMD3 ≈ −34 dBc. Faustregel (G0UPL, M0JTS): Phasen- und Amplitudenpfad brauchen mindestens die
  **fünffache** NF-Bandbreite, damit IMD3 unter −30 dBc bleibt.
- **Selbstkalibrierung über den eigenen Empfänger ist erprobt.** Der QMX hört beim Senden über den
  geöffneten T/R-Schalter mit, misst seine Intermodulation und stellt das Timing zwischen Phase und
  Amplitude sowie die Phasen-Vorverzerrung automatisch ein, getrennt nach Band und Seitenband.
- **Der Si5351 schlägt PIO-erzeugte Sendeträger.** In Dawsons Sendeexperimenten war der Pfad QSE + Si5351
  am saubersten. Polar mit dem Si5351 war besser als mit dem internen NCO. QSE mit einem
  PIO-erzeugten LO taugte nicht.
  Für den **Empfang** reicht ein PIO-LO dagegen (Pi Pico Rx).
- **Ein Pico-Empfänger braucht sehr wenig Hardware.** Pi Pico Rx besteht aus Pico, Analogschalter und OPV.
  Der interne ADC reicht für einen einfachen Empfänger, für mehr Dynamik nimmt man einen Audio-ADC.
- **Empfängerchips (Si4732) lösen das SSB-Senden nicht.** Der Minimal-Transceiver von 2026 kann deshalb nur Digimodes.
- **FPGA-Konzepte sind leistungsfähig, aber lieferkettenanfällig** (Hermes-Lite 2).
- **Lizenzen sind ein echtes Differenzierungsmerkmal.** Das populärste Minimalgerät, der (tr)uSDX, darf nicht
  verändert werden. Eine wirklich offene Alternative fehlt.

---

## 3. Lizenzen: Was dürfen wir übernehmen?

| Quelle | Lizenz | Was heißt das für uns? |
|---|---|---|
| uSDX-Firmware (threeme3/usdx, v1.02) | MIT | Übernahme erlaubt, Copyright-Hinweis beibehalten |
| Pi Pico Rx | MIT | ebenso; guter Fundus für Empfänger-DSP, PIO und Bedienung auf dem RP2xxx |
| (tr)uSDX (Software, Schaltpläne, Layouts) | CC BY-ND 4.0 | nur unverändert weitergeben: **kein Fork**, keine abgeleiteten Dateien |
| uSDR-pico | eigene Formulierung, keine Lizenzdatei | nur Ideen nutzen, keinen Code kopieren |
| zBitx | GPL-3.0 | übernommener Code macht unsere Firmware GPL-pflichtig (kein Problem, wenn wir ohnehin GPL wählen) |
| QMX | proprietär | nur das veröffentlichte Verfahren (Paper); Ideen sind frei, Code gibt es nicht |

**Wichtig:** Das Urheberrecht schützt **Dateien und Texte** (Schaltplanzeichnung, Layout, Quellcode), nicht das
**Schaltungsprinzip**. Einen Tayloe-Mischer oder eine BS170-Endstufe dürfen wir selbst neu zeichnen.
Patente: Tayloes Patent (US 6 230 000, angemeldet 1998) ist seit etwa 2018 abgelaufen, und EER (Kahn) stammt von 1952.

**Vorschlag für unser Projekt:**

- Hardware: **CERN-OHL-S-2.0**. Starkes Copyleft: Ableitungen müssen offen bleiben, Verkauf ist erlaubt.
- Firmware: **GPL-3.0-or-later**. MIT-Code von uSDX und Pi Pico Rx darf eingebunden werden.
- Doku: **CC BY-SA 4.0**.
- Wenn maximale Verbreitung wichtiger ist als das Offenbleiben: CERN-OHL-P, MIT und CC BY 4.0.
- NC-Lizenzen („nicht-kommerziell“) vermeiden. Sie gelten nicht als Open Source und verhindern z. B., dass
  jemand Bausätze anbietet.

---

## 4. Grundsatzfragen

### 4.1 „Diskret“ und „wenige Teile“: Wie passt das zusammen?

Meine Lesart deines Wunsches: Wir vermeiden **Spezialchips**, die nur ein Hersteller baut und die nur in
dieser einen Nische Sinn ergeben. Gerne nutzen wir dagegen **Massenbausteine**, die in Millionen
anderer Geräte stecken und Zweitquellen oder Nachfolger haben. Was früher viele Spezialteile brauchte,
erledigt die Software. Das „Abstrahieren“ passiert also im Code, nicht im Silizium.

| Vermeiden | Gerne nutzen |
|---|---|
| AD9866 (Hermes-Lite 2): auslaufend, teuer | RP2350: Massen-Controller, Lieferzusage bis 2045 |
| Si4732/Si4735: nur Empfang, SSB nur mit Binär-Patch | Si5351A / MS5351M: Quasi-Standard mit zwei Quellen |
| HF-Leistungstransistoren der RD-Serie: knapp, viele Fälschungen | BS170 / 2N7000: Pfennigartikel, viele Hersteller |
| integrierte SDR-Chips (AD936x, LMS7002M): erst ab ~70 MHz bzw. auf KW schwach, teuer | 74CBT3253, 74ACT-Logik, Standard-OPV, PCM1808 |

Ergebnis: etwa 8 ICs (der Pico 2 zählt als einer), 5–8 Transistoren und gut 100 passive Bauteile.
Das ist weniger als bei jedem analogen SSB-Konzept, obwohl alles aus Standardteilen besteht.

### 4.2 FPGA: Geht das mit HF?

**Ja.** Für ein FPGA ist Kurzwelle langsam: 3–30 MHz Signal gegen 100–400 MHz Logiktakt. Es gibt zwei Wege:

1. **Direktabtastung** (Hermes-Lite 2, OpenHPSDR, Red Pitaya): Anti-Alias-Filter → schneller ADC
   (60–125 MS/s, 12–16 bit) → im FPGA NCO, Mischer und Dezimation → Daten an den PC. Gesendet wird
   spiegelbildlich über einen DAC. Leistungsmäßig das Beste.
2. **FPGA als Logik für einen Zero-IF-Empfänger**: LO-Erzeugung, I²S und DSP. Das kann ein RP2350 mit seinen
   PIO-Blöcken (kleine programmierbare Zustandsautomaten) genauso gut, für etwa 1 €.

**Warum nicht für uns:**
- **Kosten:** FPGA, schneller ADC/DAC, rauscharmer Takt und meist eine 4-lagige Platine mit BGA/QFN.
- **Lieferkette:** Die Fertigung des Hermes-Lite 2 stockte 2021–23 an den FPGAs, und der AD9866 gilt als auslaufend.
- **Aufwand:** Gateware und Toolchain kommen dazu, und bedient wird meist nur per PC.

Unser „FPGA light“ ist die Kombination aus Tayloe-Mischer und RP2350-PIO. Der Analogschalter setzt die HF
direkt ins NF-Band um, danach genügt ein billiger Mikrocontroller. Als Forschungsthema für eine
Version 2 bleibt ein FPGA denkbar, etwa ECP5 oder Gowin mit offener Toolchain.

### 4.3 Gibt es HF-Chips, die uns Arbeit abnehmen?

| Chip | Funktion | Urteil |
|---|---|---|
| **Si5351A** (Skyworks) / **MS5351M** (Ruimeng) | 3 Taktausgänge, ~8 kHz–160 MHz, I²C | ✔ Quasi-Standard; pinkompatibel, gleiche I²C-Adresse; QRP Labs verbaut inzwischen nur noch den MS5351M |
| **74CBT3253** / FST3253 / 74CBTLV3253 | zweifacher 4:1-Analogschalter, also der Tayloe-Mischer | ✔ mehrere Hersteller (TI, onsemi, Nexperia, Diodes …) |
| **PCM1808** (TI), PCM1804 | Audio-ADC, 24 bit | ✔ billig und verbreitet; alternativ der interne ADC |
| Si4732 / Si4735 | kompletter AM/FM/KW-Empfänger | ✘ kann nicht senden, SSB nur mit Binär-Patch |
| AD9866 | ADC/DAC-Frontend (Hermes-Lite 2) | ✘ Lieferrisiko, teuer |
| AD936x, LMS7002M | integrierte SDR-Transceiver | ✘ erst ab ~70 MHz bzw. auf KW nur mit Zusatzaufwand, teuer |
| SA612 / NE612 | Gilbertzellen-Mischer mit Oszillator | ○ nur beim Superhet-Konzept nötig |

Ein Chip, der „alles“ macht, existiert also nicht. Die Kombination **Si5351 + 74CBT3253 + RP2350**
erledigt aber 80 % der Arbeit, für zusammen etwa 3 € in Stückzahlen.

### 4.4 Lieferbarkeit und Zweitquellen

| Bauteil | Hersteller / Zweitquelle | Einschätzung |
|---|---|---|
| RP2350 | Raspberry Pi; Fertigung „bis mindestens Januar 2045“ (Pico-2-Board: 2040, RP2040: 2041) | sehr gut |
| Si5351A / MS5351M | Skyworks und Ruimeng, pinkompatibel | gut |
| 74CBT3253 und Verwandte | TI, onsemi, Nexperia, Diodes | sehr gut |
| PCM1808 | nur TI; andere I²S-ADCs passen nicht auf denselben Footprint | mittel; Rückfallebene ist der interne ADC |
| BS170 / 2N7000, Standard-OPV | viele Hersteller | sehr gut |
| Ringkerne (Micrometals/Amidon T37/T50) | wenige Händler, Fälschungen kommen vor | mittel; SMD-Spulen als Alternative prüfen |

---

## 5. Architekturvarianten

**A – Klassischer Superhet (BITX-Prinzip).** Quarzleiterfilter, bidirektionale Transistorstufen, Si5351 als VFO/BFO,
Controller nur für die Bedienung. Sehr diskret und lehrreich, aber viele Teile, mehrere Übertrager zum Wickeln,
Quarze müssen ausgemessen werden, mehrere Abgleichpunkte. Digimodes nur mit externer Soundkarte.

**B – SDR mit QSE und Linear-Endstufe.** Gleicher Empfänger wie C. Senden: Der Controller erzeugt I/Q-NF, ein
Tayloe-Exciter (QSE) setzt sie auf HF, dann folgt eine lineare Kette (z. B. 2N3904 → BD139 → BS170 oder IRF510).
Sauberstes Signal und einfachere Firmware, aber mehr Hardware, Ruhestromabgleich, Wärme, Übertrager zum Wickeln.

**C – SDR mit Polarmodulation und Schalt-Endstufe (Empfehlung).** Der Empfänger ist wie bei B.
Beim Senden zerlegt der Controller das SSB-Signal in Phase und Amplitude:

- Die Phase steuert den Si5351, der die Endstufe treibt.
- Die Amplitude stellt die Versorgungsspannung der Endstufe ein.

Die Endstufe arbeitet als Schalter mit ≈ 85 % Wirkungsgrad, braucht keinen Kühlkörper und keinen Ruhestromabgleich.
Die Schwierigkeit steckt in der Firmware.

**D – FPGA-Direktabtastung (Hermes-Lite-2-Prinzip).** Höchste Leistung, siehe Kap. 4.2: für uns zu teuer und zu riskant.

**E – Alles im RP2350, ohne Si5351.** LO und Sendeträger kommen aus PIO bzw. HSTX. Das ist minimal,
aber die spektrale Reinheit beim Senden ist unbewiesen (Dawson: „moderate, unverified“). Spannend als Experiment,
nicht als Basis.

| Kriterium | A Superhet | B QSE + Linear-PA | **C Polar** | D FPGA | E nur RP2350 |
|---|---|---|---|---|---|
| Teilezahl | −− | o | **++** | o | ++ |
| Wickeln / Abgleich | −− | o | **++** | + | ++ |
| Sendesignal | + | ++ | **+** (≈ QMX) | ++ | − |
| Kosten | o | o | **++** | −− | ++ |
| Lieferkettenrisiko | + | + | **+** | −− | ++ |
| Entwicklungsaufwand | o | + | **−** (Firmware) | −− | − |
| Erweiterbar (Bänder, Modi) | − | ++ | **++** | ++ | + |

---

## 6. Empfehlung: Polar-SDR auf RP2350

### 6.1 Blockschaltbild

```
   Antenne (BNC)
        |
 +------+------------------------------+
 | Bandmodul 20 m (steckbar)           |   Tiefpass 7. Ordnung + PA-Anpassung
 +------+------------------------^-----+   (später 40/30/17/15/10 m)
        | RX                     | TX
 +------+-------+        +-------+------------+
 | T/R-Umschal- |        | Schalt-PA          |<--- Versorgung 0 … 12 V
 | tung, zu-    |        | 2–4 × BS170        |     = Hüllkurve aus dem
 | gleich Mess- |        +-------^------------+       Amplitudenmodulator
 | pfad         |                | TX-Träger, phasenmoduliert
 +------+-------+        +-------+------------------+
        |           LO   | Si5351A / MS5351M + TCXO |
 +------+--------+<------+ CLK0/1: RX-LO 0°/90°     |
 | QSD 74CBT3253 |       | CLK2:   TX-Träger        |
 | + 2 × OPV     |       +-------^------------------+
 +------+--------+               | I²C 1 MHz (Phase, ~12 000 Updates/s)
        | I/Q (NF)       +-------+--------------------------+
 +------+--------+  I²S  | RP2350 (Raspberry Pi Pico 2)     |---> PWM → Amplitudenmodulator
 | ADC PCM1808   +------>| DSP, Polar-SSB, Selbsttest       |<--- Mikrofon
 | 24 bit        |       | USB: Audio + CAT (FT8 am PC)     |---> NF → Lautsprecher
 +---------------+       +-------^--------------------------+
                                 | Display, Drehgeber, Tasten (optional)
```

### 6.2 Baugruppen

| Block | Vorschlag | Alternative / Zweitquelle | Bemerkung |
|---|---|---|---|
| Steuerung + DSP | **Raspberry Pi Pico 2** (RP2350: 2 × Cortex-M33 mit FPU, 150 MHz, 520 KB RAM, 12 PIO-State-Machines, USB) | RP2350 direkt auf der Platine; RP2040 nur als Notlösung (ohne FPU) | Modul ist austauschbar und spart Designrisiko |
| Taktgenerator | **Si5351A-B-GT** oder **MS5351M**, 25-MHz-TCXO | fertiges Si5351-Modul; dann Quarz statt TCXO, also Frequenzkalibrierung nötig | CLK0/1 = Empfangs-LO 0°/90° (per Phasenoffset, bis hinunter zu etwa 4,7 MHz), CLK2 = Sendeträger |
| Empfangsmischer | **einseitiger Tayloe-QSD** mit 74CBT3253 (SOIC-16) | FST3253, 74CBTLV3253 … | ohne Eingangsübertrager, also nichts zu wickeln. Die zweite Schalterhälfte bleibt für eine spätere QSE-Option frei |
| I/Q-Vorverstärker | 2 × rauscharmer Doppel-OPV als Instrumentenverstärker | viele Typen | bestimmt die Empfindlichkeit |
| I/Q-ADC | **PCM1808** (24 bit, 99 dB) über I²S per PIO | interner ADC des RP2350 (spart ≈ 1,5 €, deutlich weniger Dynamik) | in Phase 1 messen und entscheiden |
| Mikrofon | Elektret → OPV → interner ADC (überabgetastet, wie beim QMX) | | |
| NF-Ausgang | PWM → RC-Filter → kleiner Klasse-D-Verstärker | I²S-DAC (z. B. PCM5102A) | |
| Endstufe | **Schalt-PA (Klasse D/E) mit 2–4 × BS170** (TO-92), Treiber aus 74ACT-Gattern | 2N7000; später IRF510 für mehr Leistung | ≈ 5 W an 12 V, kein Kühlkörper |
| Amplitudenmodulator | **linearer Längsregler**: P-MOSFET mit Transistor- bzw. OPV-Gegenkopplung, angesteuert über PWM mit Filter oder einen kleinen DAC | | wie beim QMX: Die Linearität entsteht im NF-Bereich, wo sie leicht zu erreichen ist |
| T/R-Umschaltung | Halbleiterumschalter (BS170 + Dioden) | Kleinsignalrelais | definierte Restkopplung vom Sender zum Empfänger = Messpfad für die Selbstkalibrierung |
| Bandmodul 20 m | Tiefpass 7. Ordnung (Ringkerne T37/T50-6 oder SMD-Spulen) und PA-Anpassung | | steckbar, auch einzeln am NanoVNA prüfbar |
| Bedienung | 1,3″-OLED oder 2″-TFT (mit Wasserfall), Drehgeber, 2–3 Taster | ganz ohne Bedienelemente: Steuerung über USB vom PC/Handy | |
| Versorgung | 9–15 V, Verpolschutz, 5-V-Schaltregler + 3,3-V-LDO | | |

### 6.3 So entsteht SSB im Polar-Verfahren

1. Das Mikrofonsignal wird digital bandbegrenzt (300–2700 Hz), komprimiert (optional CESSB nach W9GER)
   und per Hilbert-Transformation in ein komplexes Signal I + jQ verwandelt.
2. Umrechnung in Polarkoordinaten: Amplitude A = √(I² + Q²), Phase φ = atan2(Q, I).
3. **Phase:** Jede Phasenänderung pro Abtastschritt wird zu einer kurzen Frequenzverstimmung des Si5351
   (Δf = Δφ / (2π·T)). Der QMX schreibt dafür vier Register per I²C mit 1 MHz und schafft maximal etwa
   16 000 Updates/s. Er arbeitet mit 12 kS/s, und der Synthesizer schwingt in etwa 1 µs ein.
4. **Amplitude:** Sie wird auf eine höhere Rate interpoliert und gibt über den Linearregler die
   Versorgungsspannung der Endstufe vor.
5. **Kalibrierung (automatisch, mit Dummy-Load):**
   - die zeitliche Ausrichtung von Phase und Amplitude: Bei falschem Timing liegt IMD3 nur bei ≈ −15 dBc;
   - die Phasen-Vorverzerrung, also eine Phasendrehung der Endstufe, die von der Amplitude abhängt.

   Das Gerät misst beides über den eigenen Empfänger.

Für uns heißt das: Der RP2350 hat mit zwei Cortex-M33 (FPU) bei 150 MHz mindestens so viel Rechenleistung wie
der STM32 im QMX. Die Grenze setzt die I²C-Update-Rate des Si5351, nicht der Controller. Später lässt sich
untersuchen, ob man mit HSTX oder PIO noch schneller wird (Dawson experimentiert damit).

### 6.4 Plattform statt Einzelgerät

- **Die Hauptplatine ist bandunabhängig.** Si5351 und QSD decken 1,8–30 MHz ab (unterhalb ≈ 4,7 MHz mit kleinem Kniff,
  z. B. einem 74AC74-Teiler oder einem anders betriebenen VCO, noch zu entscheiden).
- **Das Bandmodul** trägt Tiefpass und PA-Anpassung. Zuerst kommt 20 m. Weitere Bänder bedeuten nur ein weiteres
  kleines Modul, später eventuell eine Filterbank mit Relais für Mehrbandbetrieb.
- **Die QSE-Option** (zweite Hälfte des 74CBT3253 auf Lötpads geführt) hält eine lineare Variante offen, falls Polar
  nicht reicht.
- **Die Bedienung ist abtrennbar.** Die Grundplatine funktioniert allein über USB. Bedienteil mit Display, Drehgeber und
  Lautsprecher ist optional.

### 6.5 Was wäre neu gegenüber (tr)uSDX und QMX?

| | (tr)uSDX | QMX | **OpenShortWave** |
|---|---|---|---|
| Hardware offen und veränderbar | nein (ND) | nein | **ja** |
| Firmware offen | alte uSDX-Version (MIT) | nein | **ja** |
| Controller | ATmega328P, 8 bit | STM32, 32 bit | **RP2350, 32 bit, lieferbar bis 2045** |
| SSB-Qualität | begrenzt | gut | Ziel: QMX-Niveau |
| Selbsttest / Selbstkalibrierung | Basisdiagnose | SSB-Kalibrierung | **zentrales Merkmal, inklusive Filter- und Oberwellenprüfung** |
| Bänder | fest bestückt | festes Paket | **steckbare Bandmodule** |
| USB-Audio + CAT | CAT, Audio eingeschränkt | ja | **ja** |

### 6.6 Aufbauvarianten

| Variante | Vorteile | Nachteile |
|---|---|---|
| **Module auf Stiftleisten** (Pico 2, Si5351-Breakout, ADC-Modul), Rest bedrahtet bzw. SOIC | auch für Anfänger lötbar | Module unterschiedlich gut, Quarz statt TCXO, größere Platine |
| **Handlöt-SMD** (SOIC, 0805/1206) | kompakt, ein Design | MSOP-10 (Si5351) und TSSOP (PCM1808) brauchen Übung |
| **SMD bei JLCPCB vorbestückt**; selbst gelötet werden nur Ringkerne, Buchsen und Bedienteile | am wenigsten Fehlerquellen, ab ≈ 5 Platinen günstig | „weniger Selbstbau“ |

Vorschlag: auf JLC-Bestückung auslegen, aber mit handlötbaren Bauformen (0805, SOIC), damit beide Wege gehen.

---

## 7. Ringkerne, Testen und Kalibrieren

### 7.1 Weniger wickeln

- **Einseitiger QSD**: Der trifilare Eingangsübertrager entfällt, beim QCX der gefürchtete T1.
- **Empfangsfilter mit SMD-Spulen**: Ohne Leistung reicht deren Güte locker.
- **Leistungs-Tiefpass mit 3 Spulen**, zwei Möglichkeiten:
  - Ringkern T37-6/T50-6 (Güte > 150),
  - SMD-Drahtspulen (Güte ≈ 40–60). Abgeschätzt ergibt das ≈ 0,5 dB Verlust bei 7. Ordnung. Ob die Erwärmung
    bei 5 W passt, klären wir im Experiment.
- **Keine Trimmer**: Festkondensatoren C0G mit 2–5 % Toleranz. Die Schaltung muss diese Toleranzen ohne Abgleich vertragen.

### 7.2 Selbsttest: Das Gerät prüft sich selbst

Dafür nötig ist nur eine 50-Ω-Dummy-Load. Geplant ist Folgendes, die Machbarkeit muss Phase 2 zeigen:

| Test | Ablauf | Was er findet |
|---|---|---|
| **Einschaltdiagnose** | Spannungen, I²C-Geräte, ADC-Offsets und LO prüfen (wie beim uSDX) | Lötfehler, falsche oder fehlende ICs |
| **Filter-Sweep** | PA mit ≈ 1 V Versorgung, Sendeträger von 5 bis 50 MHz durchstimmen; der Empfänger misst über den Messpfad mit | Durchlasskurve von Tiefpass und Anpassnetzwerk, verglichen mit der Sollkurve. Beispielmeldung: „Grenzfrequenz 1,2 MHz zu tief, L2 hat vermutlich eine Windung zu viel“ |
| **Oberwellen-Check** | bei voller Leistung den Empfangs-LO auf 2f bzw. 3f stellen | Pegel von H2/H3 relativ zum Träger (Ziel ≥ 50 dB) |
| **PA-Strom** | Shunt in der PA-Versorgung | Wirkungsgrad, Fehlanpassung, defekte FETs |
| **Polar-Kalibrierung** | Zweiton senden, Intermodulation messen, Timing und Vorverzerrung einstellen | Bauteilstreuung der PA |
| **I/Q-Balance (Empfang)** | Testton aus CLK2, Spiegelfrequenz messen, Korrekturwerte speichern | Toleranzen von OPV und Kondensatoren |

Physik dahinter: Ein Tayloe-Mischer setzt nur Signale bei Vielfachen seiner LO-Frequenz ins Basisband um.
Steht der LO auf 28 MHz, stört der 14-MHz-Träger die Messung der 2. Oberwelle also nicht.
Er landet nicht im Basisband und übersteuert den ADC nicht.

### 7.3 Kalibrierungen im Überblick

| Größe | Ohne Maßnahme | Unsere Lösung |
|---|---|---|
| Frequenz | Quarz mit ±10–30 ppm, also bis zu ±400 Hz auf 20 m | **TCXO** (±0,5–2,5 ppm, ≤ 35 Hz): keine Kalibrierung nötig. Optional Abgleich auf RWM 14 996 kHz oder CHU 14 670 kHz |
| Spiegelunterdrückung beim Empfang | unkalibriert typisch 25–35 dB | automatisch per Testton, Ziel 50–60 dB |
| Polar-Timing und -Vorverzerrung | IMD3 bis −15 dBc bei falschem Timing | automatisch über den Messpfad (wie beim QMX) |
| S-Meter / Leistung | | über eine bekannte Referenz (Pegel, Shunt), ±2 dB reichen |
| Filter (Wickelfehler) | | Selbsttest-Sweep, siehe 7.2 |

### 7.4 Wenn doch Messgeräte, dann diese

- **NanoVNA** (≈ 50–80 €): misst Tiefpass und Bandmodul direkt (S21/S11). Dafür bekommt das Bandmodul Prüfpads bzw. SMA-Footprints.
- **LC-Meter** (z. B. LC100-A, ≈ 15 €): prüft die Induktivität jedes Ringkerns vor dem Einlöten.
- **tinySA** (≈ 60–130 €): Spektrum und Oberwellen. Für die Entwicklung sinnvoll, für Nachbauer dank Selbsttest nicht nötig.

---

## 8. Kosten (grobe Schätzung, Elektronik eines 20-m-Geräts ohne Gehäuse, Mikrofon und Lautsprecher)

| Position | LCSC / JLC / AliExpress | Einzelkauf DE |
|---|---|---|
| Raspberry Pi Pico 2 | 5 € | 5–6 € |
| Si5351A/MS5351M + TCXO | 1–2 € | 3–5 € |
| 74CBT3253, 2 × OPV, PCM1808 | 2–4 € | 6–10 € |
| PA (3 × BS170, 74ACT08) + Amplitudenmodulator | 1–2 € | 3–5 € |
| T/R-Umschaltung, Schutzbeschaltung | 0,5–1 € | 2–3 € |
| Bandmodul 20 m (3 Ringkerne oder SMD-Spulen, C0G-Kondensatoren) | 2–4 € | 5–8 € |
| Spannungsregler, Verpolschutz | 1 € | 2–4 € |
| Display 1,3″ OLED, Drehgeber, Taster | 4–5 € | 8–12 € |
| NF-Verstärker, Buchsen, BNC, DC-Buchse | 3–4 € | 6–10 € |
| Passive Kleinteile (≈ 120 Stück) | 2–3 € | 6–12 € |
| Leiterplatten (Anteil inkl. Versand) | 3–6 € | 3–6 € |
| **Summe** | **≈ 25–40 €** | **≈ 50–80 €** |

Mit Sammelbestellung oder JLC-Bestückung sind die 50 € gut erreichbar. Zum Vergleich hat die (tr)uSDX-Sammelbestellung
mit 50 Sätzen ≈ 47 € pro Bausatz ergeben, für fünf Bänder und ohne Gehäuse.

---

## 9. Rechtliches

- **Bänder nach Klasse (AFuV Anlage 1, Fassung 2024):**
  - 20 m (14,000–14,350 MHz) und 40 m (7,0–7,2 MHz) nur **Klasse A** (750 W PEP).
  - Klasse E auf KW: 160 m, 80 m (100 W PEP), 15 m und 10 m (100 W PEP).
  - Klasse N: nur 10 m (10 W ERP), 2 m und 70 cm.

  Für Klasse-E-Inhaber wäre ein 15-m- oder 80-m-Bandmodul interessant.
- **Nebenaussendungen:** Die AFuV verlangt in § 16 Abs. 4: *„Unerwünschte Amateurfunk-Aussendungen sind auf das
  geringstmögliche Maß zu beschränken.“* Die konkreten Richtwerte veröffentlicht die BNetzA im Amtsblatt, die müssen wir noch nachschlagen.
  Zur Orientierung: Die FCC verlangt unter 30 MHz mindestens 43 dB Abstand, und der (tr)uSDX gibt „besser als −43 dB“ an.
  **Unser Ziel: ≥ 50 dB.**
- **CE und Funkanlagenrichtlinie (RED):** Bausätze für Funkamateure gelten nach Anhang I der RED nicht als „auf dem
  Markt bereitgestellt“, Selbstbau und Bausätze sind also unkritisch. Fertig aufgebaute Geräte zu verkaufen
  wäre ein anderes Thema.
- **Projektname:** Markennamen meiden, also kein „Pico“ (Raspberry Pi) und kein „SDX“ im Namen.

---

## 10. Projektaufbau und Werkzeuge

```
OpenShortWaveProject/
├── hardware/
│   ├── mainboard/        KiCad-Projekt Hauptplatine
│   ├── bandmodul-20m/    KiCad-Projekt Bandmodul
│   └── lib/              gemeinsame Symbole und Footprints
├── firmware/             C/C++ mit Raspberry Pi Pico SDK und TinyUSB
├── docs/                 Konzept, Aufbauanleitung, Test und Kalibrierung
├── sim/                  Filter- und Schaltungssimulation (ngspice/Qucs-S, Python)
├── tools/                PC-Hilfsprogramme (Filterrechner, Messauswertung)
└── LICENSE…              getrennt für Hardware, Firmware und Doku
```

- **KiCad 9** (Open Source), dazu KiBot in GitHub Actions: ERC/DRC, Gerber, Stückliste und Bestückungsdatei
  bei jedem Release automatisch.
- **Pico SDK** (C/C++), **TinyUSB** für USB-Audio und CAT, CI-Build der Firmware.
- **Python/scipy und Qucs-S** für Filterentwurf und Toleranzanalyse (Monte-Carlo: Hält der Tiefpass auch mit 5-%-Teilen?).

---

## 11. Fahrplan

| Phase | Inhalt | Ergebnis |
|---|---|---|
| **0** | Anforderungen festzurren (jetzt) | Entscheidungsliste |
| **1** | Empfänger-Prototyp: Pico 2, Si5351-Modul, 74CBT3253 und OPV auf Lochraster oder kleiner Platine | Empfang auf 20 m, Vergleich interner ADC gegen PCM1808, DSP-Grundgerüst |
| **2** | Sendeexperimente: BS170-PA, Amplitudenmodulator, Phasenmodulation per Si5351 | Zweitonmessung, Kalibrieralgorithmen, Klärung der Selbsttest-Machbarkeit |
| **3** | Erste Platine v0.1 (Hauptplatine + Bandmodul 20 m), Bestellung bei JLCPCB | lauffähiges Gerät |
| **4** | Firmware: Selbsttest, USB-Audio/CAT, Bedienung; Aufbauanleitung | Release-Kandidat |
| **5** | Testbauer, v1.0, weitere Bandmodule, Gehäuse (3D-Druck) | Version 1.0 |

---

## 12. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Polar-SSB-Firmware ist anspruchsvoll: Beim QMX hat sie selbst G0UPL neun Monate gekostet | veröffentlichtes Vorgehen (G0UPL-Paper, M0JTS), MIT-Code von uSDX, früh messen; QSE-Option als Rückfallebene |
| Die I²C-Update-Rate des Si5351 begrenzt die Phasenbandbreite | 12 kS/s reichen für ≈ −34 dBc; HSTX/PIO als Forschungsthema |
| BS170 sterben bei schlechtem SWR | PA-Strommessung, Begrenzung, Schutzdioden; SWR-Messung (Tandem-Match mit zwei kleinen Ringkernen oder Alternative) noch zu entscheiden |
| Der interne ADC hat zu wenig Dynamik | PCM1808 einplanen; Entscheidung nach Messung in Phase 1 |
| Der Messpfad ist zu ungenau für den Selbsttest | resistive Auskopplung mit flachem Frequenzgang, Kalibrierung gegen den Si5351-Pegel; im Notfall NanoVNA-Anleitung |
| Ringkerne schwer zu bekommen bzw. gefälscht | SMD-Spulen als Alternative testen, Selbsttest erkennt Abweichungen |

---

## 13. Offene Fragen

1. **Lizenzklasse:** Hast du Klasse A? Sonst wäre 15 m oder 80 m das erste Bandmodul.
2. **Betriebsarten:** nur SSB, oder auch CW und FT8/Digimodes über USB? Letzteres kostet in diesem Konzept fast nichts extra.
3. **Bedienung:** eigenständig mit Display, Drehgeber und Lautsprecher, nur über USB am PC/Handy, oder beides?
4. **Aufbau:** Module auf Stiftleisten, Handlöt-SMD oder SMD vorbestückt (siehe 6.6)?
5. **Leistung:** Reichen ≈ 5 W (QRP, BS170), oder sollen es 10 W und mehr werden (andere PA, Kühlkörper)?
6. **Zielgruppe und Lizenzmodell:** für dich und ein paar Leute oder ein Community-Projekt mit Bausätzen?
   Copyleft oder permissiv?
7. **Messgeräte:** Was steht dir für die Entwicklung zur Verfügung (Oszilloskop, NanoVNA, tinySA oder Spektrumanalysator,
   Dummy-Load, Labornetzteil)?
8. **Architektur:** Ist Polar (wenige Teile, effizient, anspruchsvolle Firmware) ok, oder ist dir das sauberste
   Signal (QSE + Linear-PA, mehr Hardware) wichtiger?

---

## 14. Quellen

- uSDX (Firmware, Daten, MIT-Lizenz im Quelltext): https://github.com/threeme3/usdx
- (tr)uSDX, Lizenz CC BY-ND 4.0, Sammelbestellung, Daten: https://dl2man.de/ · https://dl2man.de/1-trusdx-group-buy/ · https://dl2man.de/3b-trusdx-firmware/
- Hans Summers G0UPL, „Bringing SSB to QMX“ (FDIM 2025): https://qrp-labs.com/images/qmx/fdim/G0UPL.pdf · https://qrp-labs.com/qmx/fdim2025.html
- QMX-SSB-Beta-Seite (Messwerte, Kalibrierung): https://qrp-labs.com/qmxp/ssbbeta.html
- Dave M0JTS zur Polarmodulation: https://daveshacks.blogspot.com/2025/02
- MS5351M als Ersatz für den Si5351A (QRP Labs): https://www.qrp-labs.com/synth/ms5351m.html
- Pi Pico Rx (MIT): https://github.com/dawsonjon/PicoRX · Sendeexperimente: https://101-things.readthedocs.io/en/latest/transmitter_experiments.html
- uSDR-pico: https://github.com/ArjanteMarvelde/uSDR-pico
- Hermes-Lite 2, Lieferprobleme: https://groups.google.com/g/hermes-lite/c/F4k6NsQ-eZ0/m/p-a1aprCAwAJ
- zBitx (GPL-3.0, Preise): https://www.hfsignals.com/index.php/zbitx/ · https://www.amateurradio.com/zbitx-from-hf-signals/
- RP2040-Minimal-Transceiver (Hackaday, 09/2026): https://hackaday.com/2026/09/03/a-thoroughly-modern-minimalist-transceiver/
- ADX (WB2CBA): https://github.com/WB2CBA/ADX-UnO-V1.3
- RP2350 Product Brief (Lieferzusage bis mindestens 01/2045): https://datasheets.raspberrypi.com/rp2350/rp2350-product-brief.pdf
- Raspberry Pi Longevity (RP2040: 2041, Pico 2: 2040): https://pip-assets.raspberrypi.com/categories/1258-marketing-material/documents/RP-008008-MM-2-250304%20Raspberry%20Pi%20Longevity%20Marketing%20Doc.pdf
- AFuV Anlage 1: https://www.gesetze-im-internet.de/afuv_2005/anlage_1.html · AFuV § 16: https://www.gesetze-im-internet.de/afuv_2005/__16.html
- Ablauf des Tayloe-Patents (Diskussion): https://www.eevblog.com/forum/rf-microwave/patent-expiration-tayloe-mixer-quadrature-sampling-detector/
