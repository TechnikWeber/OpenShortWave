# OpenShortWave – Polar-Simulation: Wie sauber kann ein Polar-SSB-Sender werden?

> Stand: 3. Dezember 2026 · Status: **Forschung** · Code: [sim/polar/](../../sim/polar/) · Rohdaten: [summary.md](../../sim/polar/results/summary.md)
> Frage aus [01-architektur.md](01-architektur.md) §1: Polar oder linear? Diese Simulation liefert die Zahlen dafür.
> **Arbeitsfassung (Deutsch).** Öffentliche, aktuelle Fassung auf Englisch: [../02-polar-simulation.md](../02-polar-simulation.md)
> (dort auch die Ergebnisse mit echter Sprache). Entschieden wurde am 2. 12. 2026: Polar mit Hybrid-Option. Seit
> 10. 12. 2026 lässt die Produktplatine OSW v0.2 die Hybrid-Teile weg; die Entwicklungsplatine v0.1 (Tag
> `devboard-v0.1`) behält sie.

## Kurzfassung

- **Das Modell ist gegen Grenzfälle und eine geschlossene Formel geprüft** (Abweichung ≤ 0,5 dB). Ein Szenario wie
  beim QMX (12 kS/s, kalibriert) ergibt −34,4 dBc, der QMX misst ≈ −34 dBc (−40 dB unter PEP). Die Endstufendaten
  sind dabei angenommen. Das ist also eine Plausibilitätsprüfung, keine Bestätigung durch Messung.
- **Engpass ist der Phasenpfad über den Si5351.** Jede Verdopplung der Update-Rate bringt ≈ 12 dB.
  - Mit I²C im Datenblatt-Limit sind nur ≈ 8 kS/s möglich, das ergibt ≈ −34 dBc.
  - Mit 1 MHz I²C-Takt (außerhalb des Datenblatts) sind 16–20 kS/s möglich.
  - Außerdem erzeugt der Si5351-Weg Abbilder der Update-Rate 20–25 kHz neben dem Signal mit ≈ −50 dBc. Kein Filter
    kann sie entfernen.
- **Zwei eigene Firmware-Verfahren bringen 7–9 dB ohne zusätzliche Hardware:** Die Updates werden zeitlich auf die
  Hüllkurven-Nullstellen gelegt, und die Hüllkurve wird auf die tatsächliche Phase projiziert. Beim Sprachsignal sind
  es nur ≈ 2 dB. Mit 16 kS/s ergibt das **−43 dBc** (S3), rund 9 dB besser als die QMX-Klasse.
- **Der Hybrid beseitigt den Engpass.** Er erzeugt die Phase über Codec-DAC, QSE und Begrenzer statt über den Si5351,
  der Phasenpfad allein erreicht dann −78 dBc. Danach begrenzen Endstufe und I/Q-Abgleich: **−51 dBc** gut kalibriert
  (S4), −44 dBc grob kalibriert.
- **Ohne Selbstkalibrierung ist Polar nicht sauber.** Der größte Einzelfehler ist AM-PM der Endstufe:
  - 20° AM-PM ergeben unkorrigiert −39 dBc.
  - Mit einem Modell, das auf ≈ 10 % stimmt, sind es −58 dBc.
- **Toleranzen:**
  - Zeitversatz ≤ 10 µs für −60 dBc.
  - I²C-Jitter ≤ 0,1–0,3 µs, also PIO-getaktet.
  - PWM mittenzentriert, ≥ 384 kHz, LC-Filter 4. Ordnung.
  - PLL-Bandbreite ab 30 kHz unkritisch.
- **Strom beim Senden (Abschätzung):** Polar braucht bei FT8 rund 40 % weniger Strom als linear, beim Sprechen nur
  etwa ein Fünftel.
- **Rückkopplung im Hybrid** (3. 12. 2026): Was vom Ausgang in den Begrenzereingang zurückkoppelt, wirkt wie eine
  AM-PM proportional zur Hüllkurve. Der ganze Hybrid verträgt −30 dB relativ zur Ansteuerung des Begrenzers (≈ 1 dB
  Verlust), also ≥ 63 dB Entkopplung zwischen Ausgang und Begrenzereingang bei 5 W. Der Si5351-Weg ist ≈ 35 dB
  unempfindlicher.
- **Vorschlag (offen):** Ein Sender-Forschungsboard mit dem gemeinsamen Exciter (Codec + QSE) und einer Schalt-Endstufe
  mit umschaltbarer Ansteuerung, entweder vom Si5351 oder über QSE und Begrenzer. Der QSE-Ausgang bleibt für eine
  lineare Endstufe nutzbar. Entschieden wird nach Messungen.

---

## 1. Fragestellung

1. Welche Intermodulation (IMD) erreicht ein Polar-SSB-Sender mit den Bauteilen, die für OpenShortWave in Frage kommen?
2. Welche Fehlerquelle begrenzt, und wie empfindlich ist das Ergebnis auf Toleranzen?
3. Lässt sich die bekannte Grenze (QMX ≈ −34 dBc) mit offener Firmware verbessern?
4. Was folgt daraus für die Architektur?

**Maßstab:**
- Zweiton-Test mit 700 Hz und 1900 Hz. **dBc** = relativ zu einem der beiden Töne; dB unter PEP sind 6 dB mehr.
- Zusätzlich ein **sprachähnliches Signal**: bandbegrenztes Rauschen 300–2700 Hz, Spitze = PEP. Gemessen wird
  die Leistung in den 3-kHz-Nachbarkanälen relativ zum Nutzkanal.
- Zielmarke aus der Recherche ([00](00-recherche-und-konzept.md), Kap. 9): unerwünschte Aussendungen mindestens 50 dB unter dem Nutzsignal.

## 2. Modell

```
                    ┌── Phasenpfad ──────────────────────────────────────┐
                    │  ideal | Si5351: Frequenz-Updates über I²C          │
 SSB-Basisband x ──►│        | QSE: Codec-DAC → Tayloe-Exciter → Begrenzer├─► Ansteuerung u (|u| = 1) ─┐
  (Pico, DSP)       └────────────────────────────────────────────────────┘                             ▼
                    ┌── Hüllkurvenpfad ──────────────────────────────────┐                    ┌──────────────┐
                    │  DSP → PWM (mittenzentriert) → Synchron-Buck        ├─► Versorgung V ───►│ Schalt-PA    ├─► y
                    │       → LC-Tiefpass → Versorgung der Endstufe      │                    │ AM-AM, AM-PM,│
                    └────────────────────────────────────────────────────┘                    │ Durchgriff   │
                                                                                               └──────────────┘
```

Gerechnet wird im komplexen Basisband rund um den unterdrückten Träger. Der Träger selbst (14 MHz) muss dafür nicht
simuliert werden, weil das Ausgangsfilter der Endstufe die Oberwellen entfernt.

| Baustein | Was modelliert ist | Standardannahme |
|---|---|---|
| **Si5351-Phasenpfad** | Pro Update setzt die Firmware die Frequenz so, dass die Phase zum nächsten Update-Zeitpunkt den Sollwert erreicht. Zwischen den Updates läuft die Phase linear. Optional: PLL-Tiefpass, Zeitjitter, Frequenzauflösung. | 12 kS/s, 0,5 Hz Auflösung |
| **QSE-Phasenpfad** | Codec-DAC gibt cos φ und sin φ aus, Interpolationsfilter wie beim PCM5102A, QSE mit Spiegel- und Trägerfehler, idealer Begrenzer | DAC 96 kHz |
| **Hüllkurvenpfad** | PWM mit Rauschformung (RP2350, 150 MHz Takt), Synchron-Buck, LC-Tiefpass (Butterworth), Laufzeitausgleich durch die Firmware | 384 kHz (≈ 195 Stufen, mittenzentriert), LC 4. Ordnung, 40 kHz |
| **Endstufe** | y = u · (g(V)·e^{jθ(V)} + Durchgriff). AM-AM leicht gekrümmt, AM-PM vor allem bei kleiner Spannung (nichtlineare Drain-Kapazität), Durchgriff der Gate-Ansteuerung über C_rss | AM-PM 20°, Durchgriff −40 dB, AM-AM 10 % |
| **Vorverzerrung** | Die Firmware invertiert ein kalibriertes Endstufenmodell. Dessen Fehler wird als Prozentsatz vorgegeben. | 10 % („gut kalibriert“) |
| **Laufzeit-Kalibrierung** | In den Szenarien sucht die Simulation den besten Zeitversatz, so wie es die Selbstkalibrierung über den Empfänger tun würde | |

**Zwei eigene Verfahren** habe ich für den Si5351-Pfad entworfen und ausprobiert. Ob es sie in der Fachliteratur schon gibt, habe ich nicht geprüft.
- **Projektion der Hüllkurve:** Die Firmware kennt die Phase, die der Si5351 zwischen zwei Updates *tatsächlich*
  durchläuft (stückweise linear). Statt |x| gibt sie als Hüllkurve den Anteil von x aus, der in diese Richtung zeigt.
  Damit fällt der gleichphasige Teil des Fehlers weg.
- **Nullstellen-synchrone Updates:** Bei jeder Nullstelle der Hüllkurve springt die Phase um bis zu 180°. Die
  Firmware sieht die Nullstelle im Voraus und legt zwei Updates symmetrisch darum, sodass der Phasensprung genau in
  der Mitte eines Update-Intervalls liegt. Dazwischen laufen die Updates so schnell wie der Bus erlaubt. Die mittlere
  Update-Rate sinkt dabei leicht (≈ 5 %).
- Ein drittes Verfahren, **„Hole Punching“** (Hüllkurve nie ganz auf null fallen lassen), hat sich nicht gelohnt:
  Bei einer Mindest-Hüllkurve von 10 % entsteht im eigenen Kanal ein Fehler von −20 dB, und die IMD wird nur 1–3 dB besser.

## 3. Validierung

Das Prüfskript [`test_polarsim.py`](../../sim/polar/test_polarsim.py) vergleicht die Simulation mit Grenzfällen und
mit einer geschlossenen Formel. Alle Prüfungen bestehen:

| Prüfung | Erwartung | Simulation |
|---|---|---|
| Ideale Kette | Ausgang = Eingang | Fehler 5·10⁻¹⁵ |
| Zeitversatz τ zwischen Hüllkurve und Phase | IMD = 20·log(2π(Δf·τ)²) für alle ungeraden Ordnungen, hergeleitet aus den Knicken der Hüllkurve an den Nullstellen | 2 µs: −89,3 statt −88,8 dBc; 5 µs: −73,1 statt −72,9; 10 µs: −61,0 statt −60,9 |
| Si5351 mit 768 kS/s | nähert sich dem Ideal | −115 dBc |
| QSE-Pfad mit 768 kS/s | nähert sich dem Ideal | −138 dBc |
| Si5351 trifft die Sollphase zu jedem Update-Zeitpunkt | exakt | 1,5·10⁻¹⁴ rad |
| 0,5-Hz-Frequenzschritte des Si5351 | wegen Regelschleife bedeutungslos | Änderung < 0,01 dB |
| PWM + LC bei konstanter Hüllkurve | Ausgang = Sollwert | Abweichung 0,1 % |
| Vorverzerrung mit exaktem Modell | entfernt die Endstufenfehler | −32,8 → −111,6 dBc |

**Plausibilität gegen ein reales Gerät:** Mit 12 kS/s (der Rate des QMX) und idealer Hüllkurve liefert die
Simulation −36 dBc. Der QMX misst ≈ −34 dBc. Das Modell trifft also die Größenordnung. Es spricht außerdem dafür,
dass beim QMX der Phasenpfad begrenzt und nicht die Endstufe. Das ist eine Folgerung aus dem Modell, keine Messung.

## 4. Ergebnisse

### 4.1 Engpass ist der Phasenpfad über den Si5351

![IMD3 und Nachbarkanal über der Si5351-Update-Rate](../../sim/polar/results/fig1_phase_path.png)

Hüllkurve und Endstufe sind hier ideal, gezeigt wird nur der Fehler des Phasenpfads.

| Updates/s | Standard | + Projektion | + nullstellen-synchron | Sprache, Nachbarkanal: Standard → nullstellen-synchron |
|---|---|---|---|---|
| 8 k | −30,6 dBc | −33,9 dBc | −37,5 dBc | −29,9 → −31,8 dB |
| 12 k | −35,9 dBc | −38,5 dBc | −44,8 dBc | −39,5 → −41,9 dB |
| 16 k | −42,5 dBc | −46,7 dBc | −50,0 dBc | −45,2 → −47,3 dB |
| 24 k | −48,1 dBc | −50,7 dBc | −57,4 dBc | −52,7 → −54,1 dB |

- Jede **Verdopplung der Update-Rate bringt ≈ 12 dB**. Zwischen zwei Updates läuft die Phase linear, die
  wahre Phase macht aber an jeder Hüllkurven-Nullstelle einen Sprung. Der Fehler wächst mit dem Quadrat des Update-Abstands.
- **12 kS/s ergeben −36 dBc**, passend zum QMX (≈ −34 dBc gemessen).
- **Projektion und nullstellen-synchrone Updates** bringen zusammen im Zweiton-Test 7–9 dB, beim Sprachsignal nur
  ≈ 2 dB. Die
  Zweiton-Hüllkurve hat ideale Nullstellen. Sprache hat viele flache Einbrüche, bei denen sich die Phase schnell, aber
  nicht in einem Sprung dreht.
- Unter ≈ 6 kS/s kann der Phasenpfad ein 2,7 kHz breites Sprachband gar nicht darstellen (Nyquist).
- **QSE-Phasenpfad:** −65 dBc mit 48 kHz DAC, −78 dBc mit 96 kHz. Damit ist der Phasenpfad kein Engpass mehr.

**Welche Update-Rate schafft der Si5351?** Ein Update schreibt mindestens 3 Datenbytes plus Adresse und
Registernummer, also ≈ 47 I²C-Takte:

| I²C-Takt | Zeit pro Update | Update-Rate |
|---|---|---|
| 400 kHz (Grenze laut Datenblatt) | ≈ 118 µs | ≈ 8 kS/s |
| 1 MHz (außerhalb des Datenblatts, in der Praxis oft betrieben, aber nicht zugesichert) | ≈ 47 µs | ≈ 16–21 kS/s |

### 4.2 Zeitversatz zwischen Hüllkurve und Phase

![IMD über dem Zeitversatz](../../sim/polar/results/fig2_delay.png)

- Ein Versatz τ erzeugt Produkte **aller ungeraden Ordnungen mit gleicher Stärke**: IMD = 20·log(2π(Δf·τ)²).
  Diese breitbandigen Spritzer sind typisch für Polar. Beim linearen Sender werden die höheren Ordnungen dagegen
  schnell schwächer.
- −50 dBc verlangen τ ≤ 19 µs, −60 dBc verlangen τ ≤ 10 µs. Jede Verdopplung des Versatzes kostet 12 dB.
- Das ist gut machbar: Die Firmware verschiebt die Hüllkurve in 96-kHz-Schritten (10,4 µs) oder feiner, und die
  Selbstkalibrierung findet den besten Wert.

### 4.3 Hüllkurvenpfad: PWM und LC-Filter

![Hüllkurvenpfad](../../sim/polar/results/fig3_envelope.png)

- **Mit Laufzeitausgleich ist die Filterbandbreite fast egal.** LC 4. Ordnung: −57 dBc bei 10 kHz Grenzfrequenz,
  −80 dBc bei 40 kHz.
- **Die Grenzfrequenz ist ein Kompromiss** (Abb. 3 rechts, stärkste Linie mehr als 20 kHz neben dem Signal):
  - Ist sie zu niedrig, reichen die Verzerrungen der langsamen Hüllkurve weit hinaus. Bei 5 kHz sind es −52 dBc.
  - Ist sie zu hoch, kommt der PWM-Rest als Nebenlinie bei ±384 kHz durch. LC 2. Ordnung bei 40 kHz: −52 dBc.
  - LC 4. Ordnung bei 30–40 kHz liegt dazwischen: −75 bis −80 dBc.
- **Mittenzentrierte PWM ist Pflicht.** Flankengesteuert erreicht sie nur −53 dBc, mittenzentriert −80 dBc. Der RP2350
  kann das („phase-correct“).
- Bei 384 kHz hat die RP2350-PWM ≈ 195 Stufen: Mittenzentriert zählt ihr Zähler hoch und wieder herunter
  („phase-correct“), das halbiert die 391 Stufen der flankengesteuerten PWM. Rauschformung 1. Ordnung reicht:
  −80,5 dBc wie mit 391 Stufen (−80,7 dBc).
- Ändert ein schlechtes SWR die Last der Endstufe, verschiebt sich die Güte des LC-Filters. Bei Faktor 0,5 bis 2
  bleibt es bei −72 dBc oder besser. Das ist unkritisch.

### 4.4 Endstufe: AM-PM und Durchgriff

![Endstufenfehler](../../sim/polar/results/fig4_pa.png)

| Fehler der Endstufe | ohne Korrektur | Modell 25 % ungenau | Modell 10 % ungenau | Modell exakt |
|---|---|---|---|---|
| AM-PM 10° | −44,7 dBc | −56,4 dBc | −63,6 dBc | −78 dBc |
| AM-PM 20° | −38,7 dBc | −50,6 dBc | −58,2 dBc | −78 dBc |
| AM-PM 40° | −32,7 dBc | −44,7 dBc | −52,5 dBc | −78 dBc |
| Durchgriff −40 dB | −47,3 dBc | | −64,5 dBc | |
| Durchgriff −30 dB | −37,4 dBc | | −55,0 dBc | |

- **AM-PM ist der größte Einzelfehler.** Die Drain-Kapazität der MOSFETs hängt von der Spannung ab, deshalb dreht
  sich die Phase der Endstufe, wenn die Versorgung absinkt.
- **Ohne Selbstkalibrierung ist Polar nicht sauber.** Das Gerät muss Amplitude und Phase seines eigenen Ausgangs über
  den Empfänger messen und daraus die Vorverzerrung bilden. Ein Modell, das auf ≈ 10 % stimmt, reicht für −58 dBc.
- Die echten Werte unserer Endstufe kennen wir noch nicht. Sie zu messen ist die erste Hardware-Aufgabe (§6).

### 4.5 Si5351: PLL-Bandbreite und Zeitjitter

![Si5351](../../sim/polar/results/fig5_si5351.png)

- **PLL-Bandbreite:** unkritisch ab ≈ 30 kHz. Zwischen 30 und 50 kHz glättet die PLL die Ecken der Phasenkurve
  sogar und verbessert das Ergebnis leicht. Unter 20 kHz schadet sie. Den echten Wert müssen wir messen. Er liegt
  vermutlich deutlich höher.
- **Zeitjitter der Updates:** Die Firmware kennt die tatsächlichen Update-Zeitpunkte nicht. Deshalb summieren sich
  Zeitfehler in der Phase auf.
  - Beim Sprachsignal kosten 0,3 µs Jitter weniger als 0,3 dB, 1 µs kostet ≈ 2 dB, 3 µs ≈ 7 dB.
  - Im Zweiton-Spektrum zeigt sich schon bei 0,2 µs ein Rauschsockel um die Töne.
  - **Die I²C-Übertragungen gehören deshalb in die PIO oder an DMA mit Timer,** nicht in einen Software-Interrupt.
    PIO-getaktet sind ≈ 20 ns realistisch, so ist S3 gerechnet. Auch dann bleibt ein schwacher Sockel um −60 dBc
    im eigenen Kanal (Abb. 6, S3).

### 4.6 Hybrid: Der I/Q-Abgleich wird wichtiger

![Hybrid und I/Q-Abgleich](../../sim/polar/results/fig8_hybrid_iq.png)

- Beim linearen Sender erzeugt eine I/Q-Unsymmetrie nur ein Spiegelsignal im Gegenseitenband. Beim Hybrid macht der
  Begrenzer daraus zusätzlich **breitbandige Verzerrung**, und der Trägerrest wirkt genauso.
- Für ≈ −55 dBc braucht der Hybrid **≥ 50 dB Spiegelunterdrückung und ≤ −50 dB Trägerrest**. Das leistet die
  automatische I/Q-Kalibrierung, die auch für den linearen Entwurf vorgesehen war. Bei 40 dB bleibt es bei −46 dBc.
- Selbst bei perfektem Abgleich bleibt mit 96 kHz DAC-Rate eine Linie um ±45 kHz bei −60 dBc. Sie liegt im
  Übergangsbereich des Interpolationsfilters im DAC (43–53 kHz). **Mit 192 kHz DAC-Rate sinkt sie auf −77 dBc.** Für
  den Hybrid sollte der Codec-DAC also 192 kHz können. Der PCM5102A kann das, der WM8731 nicht (höchstens 96 kHz).

### 4.7 Gesamtszenarien

Alle Szenarien enthalten die realistische Endstufe (AM-PM 20°, Durchgriff −40 dB, AM-AM 10 %), die PWM-Hüllkurve
(384 kHz, LC 4. Ordnung 40 kHz) und eine Laufzeit-Kalibrierung.

| | Szenario | IMD3 | IMD5 | IMD9–13 | IMD3, ungünstigste Lage | stärkste Linie > 20 kHz | Gegenseitenband | Sprache: Nachbarkanal | Sprache: Fehler im Kanal |
|---|---|---|---|---|---|---|---|---|---|
| S1 | Si5351 12 kS/s, Endstufe unkalibriert | −29,6 | −33,6 | −35,2 | −28,0 | −49,1 | < −90 | −31,7 | −25,9 |
| S2 | Si5351 12 kS/s, kalibriert (Klasse QMX) | −34,4 | −35,8 | −36,8 | −30,3 | −49,5 | < −90 | −38,7 | −35,7 |
| S3 | **OSW-Polar:** Si5351 16 kS/s, nullstellen-synchron | **−43,3** | −45,4 | −47,7 | −43,2 | −49,4 | −90 | **−43,9** | −40,2 |
| S3b | wie S3, aber 8 kS/s (I²C im Datenblatt-Limit) | −34,1 | −36,3 | −39,1 | −34,1 | −51,2 | < −90 | −31,4 | −29,7 |
| S4 | **OSW-Hybrid:** QSE-Phasenpfad, gut kalibriert (I/Q 50 dB, Endstufe 10 %) | **−51,4** | −57,2 | −63,3 | −51,1 | −56,1 | −56,0 | **−50,7** | −45,9 |
| S4b | OSW-Hybrid, grob kalibriert (I/Q 40 dB, Endstufe 25 %) | −43,9 | −50,1 | −57,3 | −43,7 | −56,1 | −46,0 | −42,3 | −37,6 |

Alle Werte in dBc, gemittelt über 8 Signallagen. „Nachbarkanal“ ist die schlechtere der beiden Seiten. „Fehler im
Kanal“ ist die Verzerrung im eigenen 3-kHz-Kanal (betrifft nur die eigene Modulation). Der Si5351-Weg hat praktisch
kein Gegenseitenband, weil er die Phase direkt erzeugt.

**Abtastbilder:** Die stärksten Linien weit neben dem Signal kommen beim Si5351-Weg vom Phasenpfad selbst. Es sind
Abbilder der Update-Rate (S2 um ±24 kHz, S3 um −20 kHz) mit ≈ −50 dBc, das sind ≈ −56 dB unter PEP. Das liegt
knapp an unserer Zielmarke von 50 dB. Das Bandfilter kann sie nicht entfernen, dafür liegen sie zu nah am Signal.
Beim Hybrid liegen die entsprechenden Linien um ±45 kHz bei −56 dBc.

![Zweiton-Spektren](../../sim/polar/results/fig6_spectra_twotone.png)

![Sprachsignal-Spektren](../../sim/polar/results/fig7_spectra_speech.png)

- **S1 → S2:** Die Kalibrierung der Endstufe bringt ≈ 5 dB im Zweiton-Test und ≈ 7 dB beim Sprachsignal. Danach
  begrenzt bei 12 kS/s der Phasenpfad.
- **S2 → S3:** Nullstellen-synchrone Updates und 16 kS/s bringen weitere 9 dB (Zweiton) bzw. 5 dB (Sprache).
- **S3b** zeigt: Mit I²C im Datenblatt-Limit (≈ 8 kS/s) bleibt der Si5351-Weg auf QMX-Niveau.
- **S4:** Der Hybrid fällt außerhalb des Kanals am schnellsten ab (Abb. 7). Er bekommt aber als einziger ein
  Gegenseitenband, weil er über den QSE läuft.
- **S4b:** Grob kalibriert verliert der Hybrid 8 dB und landet auf dem Niveau von S3.
- **Die Abtastrate der Platine:** Der PCM3060 der Entwicklungsplatine läuft mit 93,75 statt 96 kS/s (01 Kap. 4.3).
  Eine Prüfung vom 6. 12. 2026 mit 20 ms Signalperiode (93,75 kHz passen nicht in ganzen Abtastwerten in die 10 ms
  des Zweitons): S4 −51,0 statt −51,4 dBc, S4b −43,7 statt −43,9 dBc; der QSE-Pfad allein −84,0 statt −78,3 dBc,
  sein Nachbarkanal −92,9 statt −92,4 dB. Für den Hybrid praktisch kein Unterschied.

### 4.8 Stromaufnahme (Abschätzung, keine Simulation)

5 W PEP an 12 V. Angenommen sind:
- **Linear:** Klasse AB, 55 % Wirkungsgrad bei PEP, 0,10 A Ruhestrom, 0,15 A Treiber.
- **Polar:** Schalt-Endstufe 85 %, Hüllkurvenwandler 92 %, 0,35 W für die Ansteuerung.

| Signal | mittlere Ausgangsleistung | linear | Polar | Faktor |
|---|---|---|---|---|
| FT8 / CW (konstante Hüllkurve) | 5,0 W | 0,91 A | 0,56 A | 1,6 |
| Zweiton | 2,5 W | 0,67 A | 0,30 A | 2,3 |
| Sprache, unkomprimiert (≈ 9 dB Spitzen-zu-Mittelwert) | 0,64 W | 0,46 A | 0,10 A | 4,7 |

Damit korrigiere ich meine frühere Aussage „bei SSB ähnlicher Strom“: Beim Sprechen braucht Polar etwa ein Fünftel.
Ein Beispiel mit einem 50-Wh-Akku, ≈ 2,4 W Empfang (≈ 0,2 A bei 12 V, ohne Display und Lautsprecher) und 20 %
Sendeanteil in SSB: linear ≈ 14 h, Polar ≈ 19 h. (Am 6. Dezember 2026 korrigiert: Die erste Schätzung ging von
1,5 W Empfang aus und kam auf 19 und 29 h.)

### 4.9 Hybrid: Rückkopplung von der Endstufe in den Begrenzer

![Rückkopplung von der Endstufe in den Begrenzereingang](../../sim/polar/results/fig10_feedback.png)

Im Hybrid steuert ein kleines Signal aus dem QSE den Begrenzer, dahinter liegen ≈ 40–50 dB Verstärkung bis zur
Antenne. Was vom Ausgang in den Begrenzereingang zurückkoppelt, addiert sich zur Ansteuerung: z = r + k·y(t − d). Das
Modell löst diese Schleife über die ganze Periode als Fixpunkt. k ist die Rückkopplung bei PEP relativ zur
Ansteuerung des Begrenzers, ihre Phase enthält die Trägerphase der Schleife.

| Rückkopplung bei PEP | unkorrigiert | kalibriert, Modellfehler 10 % | ganzer Hybrid (S4) |
|---|---|---|---|
| −50 dB | −64,1 dBc | −75,8 dBc | −51,3 dBc |
| −40 dB | −55,0 dBc | −71,5 dBc | −51,0 dBc |
| −30 dB | −45,3 dBc | −64,1 dBc | −50,2 dBc |
| −20 dB | −35,3 dBc | −55,0 dBc | −47,9 dBc |
| −10 dB | −25,1 dBc | −45,0 dBc | −42,3 dBc |

Zweiton-IMD3 in der ungünstigsten Schleifenphase. Ohne Rückkopplung erreicht S4 −51,4 dBc.

- **Gleichphasig (0° oder 180°) ändert die Rückkopplung nur die Amplitude der Ansteuerung,** und die nimmt der
  Begrenzer heraus. **In Quadratur (90° oder 270°) verbiegt sie die Phase** proportional zur Hüllkurve, wie eine AM-PM,
  die bei PEP am größten ist. Unkorrigiert gilt IMD3 ≈ 20·log k − 15 dB.
- **Der Fehler ist statisch.** 100 ns Hüllkurven-Verzögerung im Koppelweg ändern nichts (beide Male −35,3 dBc). Die
  Selbstkalibrierung misst ihn zusammen mit der Endstufe; bei 10 % Modellfehler ist er ≈ 20 dB kleiner.
- **Der ganze Hybrid (S4)** verliert bis −30 dB Rückkopplung weniger als 1,5 dB, bei −20 dB 3,5 dB und bei −10 dB 9 dB.
- **Die Schleifenphase hängt von Antenne und Frequenz ab.** Ein statischer Fehler, der sich mit der Last ändert,
  heißt: neu kalibrieren, sobald die Antenne wechselt. Besser die Rückkopplung in der Hardware bei −30 dB oder weniger
  halten:
  - Bei 5 W an 50 Ω führt der Ausgang 22 V Spitze. Mit 0,5 V Ansteuerung am Begrenzer sind das 33 dB mehr, der
    Begrenzereingang braucht also mindestens ≈ 63 dB Entkopplung vom Ausgang, mit der 25-W-Endstufe ≈ 70 dB. Am Drain
    der Endstufe liegen noch höhere HF-Spannungen.
  - Layout: Begrenzer weit weg von Endstufe und Tiefpass, hinter Massefläche oder Abschirmung; ein Komparator mit
    Differenzeingang; die Ansteuerung am Begrenzer so groß, wie der QSE hergibt.
- **Der Si5351-Weg ist ≈ 35 dB unempfindlicher.** Sein Gattertreiber sieht eine Logikflanke: Eine 3,3-V-Flanke mit
  ≈ 1 ns Anstiegszeit verschiebt sich zeitlich so wenig wie ein Sinus mit ≈ 30 V Amplitude (Steilheit / ω).
  Rückkopplung in die Ansteuerung ist dort kein Thema.

## 5. Bewertung: Was heißt das für OpenShortWave?

**1. Polar ist machbar, und offene Firmware kann besser werden als die QMX-Klasse.** Die Simulation ergibt mit dem
Si5351 und nullstellen-synchronen Updates −43 dBc (bei I²C über Datenblatt-Takt) und mit dem Hybrid −51 dBc. Der
QMX erreicht ≈ −34 dBc.

**2. Was Polar dafür braucht:**

| Bereich | Anforderung |
|---|---|
| Selbstkalibrierung | über den Empfänger: Zeitversatz (±10 µs), AM-AM, AM-PM und Durchgriff (Modell auf ≈ 10 % genau), beim Hybrid zusätzlich I/Q (≥ 50 dB) |
| Hüllkurvenwandler | mittenzentrierte PWM ≥ 384 kHz, Synchron-Buck, LC 4. Ordnung um 40 kHz |
| Si5351-Weg | PIO-getaktetes I²C (Jitter ≤ 0,1–0,3 µs), ≥ 16 kS/s für −43 dBc. Im Datenblatt-Limit nur ≈ −34 dBc |

**3. Fehlerquellen ehrlich gezählt.**
- **Polar** hat mehr Fehlerquellen als linear: Zeitversatz, AM-PM, Durchgriff und beim Hybrid den I/Q-Abgleich. Die
  Simulation beziffert aber jede einzelne mit ihrer Toleranz, und das Gerät kann jede selbst messen.
- **Linear** hat weniger Fehlerquellen. Sein Hauptfehler, die Nichtlinearität der AB-Endstufe, ist allerdings ohne
  digitale Vorverzerrung kaum besser als −30 bis −36 dBc zu bekommen.
- Den linearen Weg habe ich nicht simuliert. Ein Endstufenmodell ohne Messdaten wäre hier nur geraten. Die Zahlen
  stammen aus der Recherche (z. B. KX2: −36 dBc).

**4. Der Hybrid verbindet beide Welten.** Er braucht denselben Exciter (Codec-DAC + QSE) wie der lineare Entwurf.
Ein Hauptboard mit diesem Exciter kann also eine lineare Endstufe treiben oder über einen Begrenzer eine Schalt-Endstufe.

**5. Teilekosten des Senderteils** (grobe Schätzung auf LCSC/JLC-Preisniveau bei 10–50 Stück, nicht tagesaktuell
geprüft, ±30 %):

| Baugruppe | Linear | Polar mit Si5351 | Hybrid | Forschungsboard |
|---|---|---|---|---|
| Exciter: QSE, 2 Doppel-OPV, Tiefpass | 1–2 € | – | 1–2 € | 1–2 € |
| Vorstufe und Treiber (2 × BD139, Übertrager) | 2–3 € | – | – | – |
| Endstufe | 3–4 € (2 × IRF510 Klasse AB, Auto-Bias, 2 Übertrager) | 1–1,5 € (3 × BS170 Klasse E, Gattertreiber, Schwingkreis) | 1–1,5 € | 1–1,5 € |
| Kühlkörper | 1–2 € | – | – | – |
| Hüllkurvenwandler (Synchron-Buck, LC 4. Ordnung) | – | 1,5–3 € | 1,5–3 € | 1,5–3 € |
| Begrenzer (Gatterkette oder schneller Komparator) | – | – | 0,3–2 € | 0,3–2 € |
| Umschalter und Buchse für eine lineare Endstufe | – | – | – | 0,5–1,5 € |
| **Senderteil** | **7–11 €** | **3–5 €** | **4–8 €** | **5–9 €** |
| **Gerät 5 W, eigenständig** (Basis: 01 §11, dort linear gerechnet) | **≈ 45–60 €** | **≈ 40–55 €** | **≈ 42–57 €** | **≈ 43–58 €** |

- Alles andere (Pico 2, Synthesizer, Empfänger, Codec, Bedienteil, Platine, Bestückung) ist bei allen Varianten gleich
  und macht den Großteil der Kosten aus.
- Bei Kleinserien kostet bei JLC jede zusätzliche Teilesorte eine Rüstgebühr (≈ 3 $ je Sorte und Bestellung, außer
  bei Basisteilen). Polar und Hybrid bringen 3–5 neue Sorten mit: Buck-Treiber, MOSFETs, Speicherdrosseln, beim
  Hybrid den Komparator. Der lineare Sender nutzt QSE und OPV vom Empfänger mit. Bei 5–10 Platinen schrumpft der
  Vorteil von Polar dadurch um 1–3 €.
- Polar braucht weniger Wickelarbeit: zwei einfache Ringkerne statt 2–3 Übertrager.
- Das Forschungsboard hat keine lineare Endstufe an Bord. Eine lineare Test-Endstufe als Zusatzplatine kostet
  ≈ 10–15 €, oder wir testen den linearen Weg später mit der PA25.
- Die PA25 (≈ 25–40 €) kostet in allen Varianten gleich viel, solange sie linear bleibt.
- Indirekt spart Polar beim Akku: Mit demselben Akku läuft das Gerät im Beispiel aus §4.8 ≈ 50 % länger.

**6. HF-Layout.** Empfänger, Synthesizer und Ausgangsfilter brauchen in jeder Variante sorgfältiges HF-Layout: Der
Empfängereingang arbeitet im µV-Bereich, die Mischer bekommen Rechtecktakte mit der vierfachen Frequenz (≈ 57 MHz),
am Ausgang liegen 5 W. Unterschiede gibt es nur im Senderteil:

| Variante | zusätzliche HF-Wege im Sender | heikelste Stelle |
|---|---|---|
| Polar mit Si5351 | eine Taktleitung vom Si5351 über den Gattertreiber zur Endstufe | Strom- und Ansteuerschleifen der Klasse-E-Endstufe, Abstand zum Si5351 |
| Hybrid | QSE mit eigenem LO → kleiner Tiefpass → Begrenzer → Gattertreiber → Endstufe | Begrenzereingang: kleiner Pegel, dahinter ≈ 40–50 dB Verstärkung bis zur Antenne. Rückkopplung von der Endstufe verbiegt die Phase oder lässt den Kreis schwingen |
| Forschungsboard | wie Hybrid, dazu der zweite Ansteuerweg vom Si5351, der Umschalter und ein 50-Ω-Ausgang für eine lineare Endstufe | wie Hybrid, mehr Leitungen |
| Linear | QSE mit eigenem LO → Tiefpass → Vorstufe → Treiber und Endstufe im Gegentakt | ≈ 40–50 dB lineare Verstärkung auf einer Platine: Schwingneigung (MOSFET-Endstufen auch parasitär im UKW-Bereich), Symmetrie der Gegentaktstufen, 2–3 Übertrager |

- Polar, Hybrid und Forschungsboard haben dafür den Hüllkurvenwandler, einen Schaltwandler mit 384 kHz und Flanken im
  ns-Bereich. Sein Layout ist Leistungselektronik: kleine Schleifenflächen und kurze Wege, sonst landen Störungen im
  KW-Bereich (§6, Frage 7).
- Bei 14 MHz sind Leiterbahnen elektrisch kurz (Wellenlänge auf FR4 ≈ 11 m). 50-Ω-Leitungen braucht es nur an Buchsen
  und auf längeren Wegen. Entscheidend sind eine durchgehende Massefläche, kurze Rückstromwege und Abstand zwischen
  großen und kleinen Pegeln. Eine 4-lagige Platine erleichtert das in jeder Variante.
- Für mehrere Bänder muss die Klasse-E-Endstufe je Band abgestimmt werden. Ihr Schwingkreis wandert dann ins
  Bandmodul, und mehr HF läuft über den Steckverbinder. Die lineare Endstufe ist breitbandig. *Nachtrag 4. 12. 2026:*
  Die Netzwerke für 80, 40, 20 und 10 m sitzen jetzt hinter Relais auf der Platine, es läuft also keine HF über einen
  Steckverbinder ([01-architektur.md](01-architektur.md), Kap. 4.7).

**Mein Vorschlag (noch nicht entschieden): ein Sender-Forschungsboard für Phase 2**
- **Gemeinsamer Exciter:** Codec + QSE, wie im linearen Entwurf geplant.
- **Schalt-Endstufe 5 W mit Hüllkurvenwandler:** Synchron-Buck, LC 4. Ordnung.
- **Umschaltbare Ansteuerung:** ein Multiplexer für ≈ 0,10 € wählt zwischen Si5351 direkt (Polar wie QMX, mit unseren
  Verbesserungen) und QSE + Begrenzer (Hybrid).
- **QSE-Ausgang herausgeführt** für eine lineare Endstufe als Vergleich und Rückfallebene. Das kann auch die PA25 sein.
- **Messpfad zum Empfänger** für die Selbstkalibrierung.

Damit vergleichen wir alle drei Wege an echter Hardware und entscheiden mit Messwerten statt mit Annahmen.

## 6. Offene Forschungsfragen für die Hardware-Phase

1. **Si5351- bzw. MS5351M-Updates:**
   - Ab welchem Byte wirkt ein Update?
   - Wie groß sind die Zwischenzustände bei Mehrbyte-Updates?
   - Welcher I²C-Takt läuft zuverlässig?
   - Wie sieht die Sprungantwort der PLL aus?

   Messbar mit dem eigenen Empfänger. Das ist das größte Risiko des Si5351-Wegs.
2. **AM-AM, AM-PM und Durchgriff** der echten Schalt-Endstufe (BS170 bzw. IRF510): über der Versorgungsspannung, der
   Temperatur und der Last.
3. **Begrenzer im Hybrid:** amplitudenabhängige Laufzeit bei 14 MHz.
4. **Stabilität der Kalibrierung** über Temperatur, Akkuspannung und Antenne: Wie oft muss nachkalibriert werden?
5. **Messgenauigkeit des Selbsttests:** Misst der Empfängerpfad −50 bis −60 dBc sicher? Der Koppler und die
   Dämpfung müssen dafür linear genug sein.
6. ~~Echte Sprache statt Rauschen~~ → erledigt mit einer echten Sprachaufnahme (englische Fassung §4.8). Ergebnis:
   Unbearbeitete Sprache liegt fast die Hälfte der Zeit mehr als 30 dB unter PEP; dort begrenzt der Durchgriff der
   Endstufe alle gut kalibrierten Varianten auf ≈ −42 dB Nachbarkanal.
7. **Hüllkurvenwandler in der Praxis:** Sättigung und Verluste der Drosseln, Wirkungsgrad, Störungen. Die
   Schaltflanken des Buck reichen bis in den KW-Bereich und müssen sauber gefiltert werden.
8. ~~Rückkopplung im Hybrid~~ → simuliert (§4.9): Der Begrenzereingang braucht bei 5 W ≥ 63 dB Entkopplung vom
   Ausgang. Am Board noch zu messen: die tatsächliche Kopplung und ihre Phase. Die Selbstkalibrierung sieht sie als
   AM-PM, die mit der Hüllkurve wächst.
9. **Durchgriff bei echter Sprache:** Wie groß ist er an der echten Endstufe, wie genau misst ihn die
   Selbstkalibrierung bei 0 V Versorgung, und hilft eine verringerte Gate-Ansteuerung bei kleiner Hüllkurve?

## 7. Grenzen der Simulation

- **Endstufe:** parametrisches Modell, kein Bauteilmodell. Die Zahlen für AM-PM und Durchgriff sind begründete
  Annahmen. Sie müssen an der echten Endstufe gemessen werden (das Gerät kann das selbst über den Empfänger). Thermische
  Gedächtniseffekte und Drift der Kalibrierung sind nicht enthalten. Eine Schaltungssimulation der Klasse-E-Stufe der
  Entwicklungsplatine v0.1 ([sim/pa](../../sim/pa/README.md)) ergibt auf 20 m dieselbe Zweiton-IMD3 wie diese
  Annahmen, unkorrigiert und vorverzerrt (−32,4 und −52,2 dBc gegenüber −32,7 und −52,0 dBc). Auf 80 und 40 m ist sie
  10 dB besser, auf 10 m 5 dB schlechter (−47,2 dBc vorverzerrt), weil dort die Ausgangskapazität des BS170 den
  größten Teil des Netzwerks ausmacht.
- **Si5351:** als ideales Bauteil mit sofort oder über eine PLL wirksamen Frequenz-Updates modelliert. Nicht enthalten:
  Zwischenzustände, wenn ein Update aus mehreren Registerbytes besteht. Das kann real der größere Fehler sein (siehe §6).
- **Begrenzer:** ideal, ohne amplitudenabhängige Laufzeit (AM-PM des Komparators). Im Rückkopplungsmodell (§4.9) ist
  die Schleife bis auf eine Hüllkurven-Verzögerung gedächtnislos; eine schwingende Schleife (Rückkopplung so groß wie
  die Ansteuerung oder größer) ist nicht modelliert.
- **Rauschen:** kein Phasenrauschen des Si5351, kein DAC-Rauschen. Beides ist für IMD unerheblich, begrenzt aber
  den Rauschteppich weit weg vom Signal.
- **Sprachsignal:** bandbegrenztes Gaußrauschen. Es hat viele tiefe Hüllkurven-Einbrüche und ist damit eher ein
  ungünstiger Fall. Echte, komprimierte Sprache hat weniger tiefe Nullstellen.

## 8. Reproduzieren

```sh
python3 -m venv .venv && .venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py
.venv/bin/python sim/polar/study.py               # alles, schreibt sim/polar/results/
.venv/bin/python sim/polar/study.py --scenarios   # nur Szenarien und Stromabschätzung neu, Rest aus results.json
.venv/bin/python sim/polar/study.py --replot      # nur die Diagramme neu zeichnen
```
