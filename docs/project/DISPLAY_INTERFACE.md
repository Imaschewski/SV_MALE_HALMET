# HALMET↔DISPLAY: führender gemeinsamer Modbus-Schnittstellenvertrag

Stand: 07.11.2026; Hardware-/Quellennachtrag 11.11.2026.
Diese bereits vorhandene Datei ist die **einzige führende
Source of Truth** für die gemeinsame Schnittstelle beider eigenständiger
Repositories. DISPLAY verweist auf genau diese Datei; keine zweite vollständige
Registertabelle oder unabhängig gepflegte Definitionen im DISPLAY.

**Status: FINAL / IMPLEMENTIERUNGSVERBINDLICH, Protokollversion 2.0.**
Dieser Gesamtvertrag gibt die unten aufgeführten Register und Abläufe zur
Firmwareimplementierung frei. Nicht aufgeführte Adressen bleiben undefiniert.
Externe Hardwareklärungen sind am Ende ausdrücklich als DRAFT / BLOCKIERT
abgegrenzt; sie werden nicht durch Fake-Daten ersetzt.

Die Vertragsfreigabe allein ist keine Hardwareabnahme. Seit 11.11.2026 ist
BME280 → HALMET → Modbus RTU / RS-485 → DISPLAY für Luftdruck, Temperatur
und relative Luftfeuchtigkeit **REAL HARDWARE VERIFIED**. Ebenso bestätigt:
RS-485 verbunden → HALMET-Symbol grün, getrennt → grau. Dies ist keine
pauschale Abnahme aller V2.0-Funktionen; aktueller Prüfstand:
[`CURRENT_STATE.md`](CURRENT_STATE.md).

## Verantwortung

- HALMET besitzt direkte Sensorik, NMEA-2000-Verarbeitung, Hardware-I/O,
  Datenqualität und fachliche Kalibrierung. HALMET bleibt die autoritative
  Single Source of Truth für Sensorik, Kalibrierung, Validität und Alarmzustände.
- Für Seegang besitzt HALMET außerdem Wellenberechnung, Filterung,
  Plausibilisierung, Trend und Datenalter. DISPLAY stellt die fertigen Werte
  dar; es berechnet weder Ersatzwerte noch Wellenhöhe, Hs, Periode oder Trend.
- DISPLAY besitzt Darstellung, Graphen, Historie, Wetterinterpretation und
  Benutzerinteraktion. Es bedient einen Kalibrierprozess, führt aber keine
  konkurrierende autoritative Kalibrierung aus.
- HALMET-Implementierungsdetails bleiben in HALMET; DISPLAY-Details bleiben im
  DISPLAY-Projekt. Nur gemeinsame Grenzentscheidungen werden hier kontrolliert
  festgehalten.

## Benötigte Informationsrichtungen

**HALMET → DISPLAY:** ausschließlich normalisierte Daten und Zustände, die
angezeigt, gespeichert oder für Berechnungen benötigt werden. Keine rohen
N2K-Telegramme. Bekannte
Datenkategorien sind Motorwerte und Alarme, RPM, Tankfüllstände, Druck,
Außentemperatur und Luftfeuchtigkeit sowie – sofern aus dem NMEA-2000-Netz
verfügbar – Position, UTC, Wind, meteorologische und Bewegungsdaten. Hinzu
kommen die fertig berechneten Seegangswerte und der normalisierte Rollwinkel
gemäß dem unten definierten Seegangs-/Rollblock.

**DISPLAY → HALMET:** Alarmquittierungsanforderungen, Kalibrierbefehle und
Kalibrierwerte; später weitere ausdrücklich definierte Steuerbefehle.
HALMET validiert und verwaltet
fachliche Kalibrierwerte.

Der Datenweg ist Sensoren + NMEA 2000 → HALMET → Modbus RTU / RS-485 → DISPLAY;
die Befehlsrichtung ist DISPLAY → Modbus RTU / RS-485 → HALMET.
Modbus-Anfragen werden ausschließlich vom DISPLAY-Master ausgelöst.
NMEA 2000 bleibt am HALMET.
DISPLAY wird nicht zusätzlich direkt mit NMEA 2000 verbunden.

## Datenqualität

Ein Messwert ist nicht nur eine Zahl. Je nach Datenart muss der spätere
Datenaustausch mindestens unterscheiden können:

- gültig / ungültig
- nicht verfügbar
- veraltet
- Datenalter oder Zeitstempel
- gegebenenfalls Quelle

Ein fehlender RPM-Wert ist insbesondere nicht gleich 0 RPM; fehlender
Tankfüllstand nicht gleich leerer Tank und fehlender Druckwert nicht gleich
Normaldruck. HALMET verwendet intern bereits `Measurement<T>` mit VALID,
INVALID, UNAVAILABLE und STALE sowie monotonem Datenalter. Die gemeinsame
Messwertkonvention ist unten für die definierten Messdatenregister festgelegt.

## Verbindlicher Transport – FINAL / IMPLEMENTIERUNGSVERBINDLICH

- Modbus RTU über 2-Draht-RS-485.
- DISPLAY = Modbus-Master/Client.
- HALMET = Modbus-Slave/Server, Adresse 1.
- 19200 Baud, 8 Datenbits, gerade Parität, 1 Stoppbit (8E1).
- Keine Broadcast-Befehle; insbesondere keine Quittierung per Broadcast.
- Ausschließlich Modbus-Standardfunktionen und eine gepflegte Modbus-Bibliothek.
  Keine eigene Frame-, CRC-, ACK- oder Transportstruktur. Befehlsergebnisse in
  Registern sind Anwendungszustände, kein zusätzlicher ACK-Transport.
- HALMET verwendet Espressif esp-modbus 1.0.18. Das ist eine
  Bestandsangabe, keine neue Bibliotheks- oder Wartbarkeitsfreigabe.

Die frühere direkte TTL-UART-Verbindung, DISPLAY GPIO43/GPIO44,
115200 Baud / 8N1 und RS-485 nur als Fallback sind **ausdrücklich überholt**.

### DISPLAY-Hardware – bestätigt

- Waveshare ESP32-S3-Touch-LCD-7B: integrierten RS-485-Port verwenden.
- ESP32-S3 GPIO16 = RS-485 UART TX.
- ESP32-S3 GPIO15 = RS-485 UART RX.
- Richtungsumschaltung erfolgt hardwareseitig automatisch.
- RS485-Stecker J7: Pin 1 = A / RS485_TX+, Pin 2 = B / RS485_TX-.
  Es werden ausschließlich A/B herausgeführt, kein Signal-GND.
- RS485-120-Ohm-Terminierung EIN (R70 über den RS485-Kanal von SW2).
  Der CAN-Abschluss ist davon unabhängig.

Diese Bestätigung ist keine Abnahme einer vollständigen HALMET↔DISPLAY-
Kommunikation.

### HALMET-Hardware – verbindlicher Anschlussplan

- HALMET Hardware Revision 1.0.1.
- Ausgewählt: Waveshare TTL TO RS485 (C), galvanisch isoliert, Half-Duplex,
  automatische Richtungsumschaltung, Versorgung und TTL-Pegel 3,3–5 V.
- J201 Pin 5 / GPIO17 / UART TX → Modul RXD.
- J201 Pin 7 / GPIO16 / UART RX ← Modul TXD.
- J201 Pin 1 / +3,3 V → Modul VCC; J201 Pin 3 / GND → Modul TTL-GND.
  Dies sind ESP32-seitige Anschlüsse, nicht die isolierte Sensorversorgung.
- GPIO32 entfällt; keine externe DE/RE-Leitung. Der alte WIP mit RTS/DE/RE
  und UART_MODE_RS485_HALF_DUPLEX ist an die automatische Richtung anzupassen.
- Modul A+ → DISPLAY J7 Pin 1 / A; Modul B- → DISPLAY J7 Pin 2 / B.
- Zwischen den Boards nur A/B, keine dritte Signalleitung.
  PE → DISPLAY-Signal-GND ist überholt; diese DISPLAY-Klemme existiert nicht.
- Modulabschluss 120 Ohm EIN über die Lötbrücke; DISPLAY-Abschluss EIN.
  Keine weiteren Abschlusswiderstände in dieser Punkt-zu-Punkt-Verbindung.
- PE bleibt separates Hardware-TODO: Herstellerklärung, ob PE offen bleiben
  darf oder separat geerdet werden soll. PE NICHT mit HALMET TTL-GND verbinden.
  Dieses TODO blockiert die Firmwaredefinition und -implementierung nicht.

Nachweise: [HALMET-v1.0.1-Schaltplan, PDF-Seite 3 / ESP32](https://docs.hatlabs.fi/halmet/revisions/HALMET-v1.0.1-schema.pdf),
[Waveshare-Modul mit Anschlussbild](https://www.waveshare.com/wiki/TTL_TO_RS485_(C))
und [DISPLAY-Schaltplan, Seite 1](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7B/ESP32-S3-Touch-LCD-7B-Schematic.pdf).

Beide Boards behalten ihre eigene Versorgung: keine 3,3-V- oder 5-V-
Versorgungsleitung zwischen den Boards; HALMET versorgt DISPLAY nicht.
DISPLAY bleibt am vorhandenen 12-V→5-V-Wandler.

## Registermap

**STATUS: FINAL / IMPLEMENTIERUNGSVERBINDLICH**

Vorhandene Adressen aus
[`display_modbus_state.h`](../../src/display_modbus_state.h) und
[`display_modbus.cpp`](../../src/display_modbus.cpp) bleiben erhalten.
Neue Register ergänzen den tatsächlichen DISPLAY-Bedarf. Die Definitionen
hier sind maßgeblich, nicht davon abweichendes WIP-Verhalten.

Alle Input-Register: FC04, HALMET → DISPLAY, nur lesbar. Alle Holding-Register:
FC03 lesbar und ausschließlich als vollständiger Befehlsblock per FC16
DISPLAY → HALMET schreibbar. Ein FC04 liefert einen konsistenten Snapshot
des angefragten Blocks: Zahl, Qualität, Alter und Status gehören zusammen.
Die Snapshoterstellung darf weder sensorische Zeitstempel auffrischen noch
auf Sensorerfassung oder Flash-Schreibzugriffe warten.

### Adressierung und Zugriff

- Alle Adressen sind **0-basierte Modbus-Protokolladressen**, keine
  3xxxx-/4xxxx-Referenznummern.
- FC03 (0x03): Holding Registers lesen.
- FC04 (0x04): Input Registers lesen.
- FC16 (0x10): vollständige Befehlsblöcke schreiben. Für Version 2 genau
  neun Register ab 0x1000; Teilzugriffe und alte Vierregister-Zugriffe sind
  unzulässig. Die Annahme des Blocks ist atomar, die Ausführung kann asynchron
  sein; eine Schreibantwort ist keine fachliche Erfolgsbestätigung.
- Im Register **High-Byte vor Low-Byte**. Bei 32 Bit steht das **High-Word an
  der niedrigeren Adresse**, danach das Low-Word. Bei uint64 entsprechend
  die vier Wörter vom höchstwertigen zum niedrigstwertigen.
- int16 und int32 werden als Zweierkomplement dekodiert, danach skaliert.
- Die bestehenden Metadaten-, Alarm- und Befehlsregister verwenden im aktuellen
  Entwurf vorzeichenlose 16-/32-Bit-Ganzzahlen; Bitmasken und Enumwerte sind
  entsprechend kodiert. Der neue Seegangs-/Rollblock verwendet skalierte
  uint16-Messwerte und für Roll einen vorzeichenbehafteten int16-Wert.
- Nicht aufgeführte Adressen sind nicht definiert; der aktuelle Entwurf lehnt
  Zugriffe über Bereichslücken und Teil-Schreibzugriffe auf Befehle ab.

### Gemeinsame Kodierung aller neuen Messdaten

- Physikalischer Wert = Ganzzahl × Auflösung. Rundung auf die nächste Stufe,
  bei halben Stufen vom Nullpunkt weg. Zyklische Windwinkel werden vor der
  Kodierung auf [0,360) normalisiert; eine gerundete 360,0° wird 0,0°.
- uint16: 0–65534, Never-valid = 0xFFFF; int16: -32767–32767,
  Never-valid = 0x8000. Unverändert zum bestehenden Seegangsblock.
- uint32-Messzahl: 0–0xFFFFFFFE, Never-valid = 0xFFFFFFFF.
  int32-Messzahl: -2147483647–2147483647, Never-valid = 0x80000000.
  uint64-Messzahl: 0–0xFFFFFFFFFFFFFFFE, Never-valid = 0xFFFFFFFFFFFFFFFF.
- Die zwei ausdrücklich als float32 bezeichneten Anwendungen sind
  RPM-Faktor und Tank-Rohwerte: IEEE-754 binary32, Bitmuster als zwei
  High/Low-Wörter, Skalierung 1 in der angegebenen Einheit.
  1,0 entspricht 0x3F80 / 0x0000. Never-valid = 0x7FC00000.
  NaN/Infinity sind niemals gültige Messungen oder zulässige Befehlsargumente.
  Der native float-Faktor erhält den vorhandenen Wertebereich ohne eine
  künstliche feste Dezimalskalierungsgrenze.
- Keine Überläufe oder Sättigung zu gültigen Messzahlen: nicht darstellbare
  oder nicht endliche Ergebnisse sind INVALID. Qualität entscheidet über
  Aktualität; 0 ist bei VALID eine gültige Zahl. Reservierte Muster mit
  behaupteter Qualität VALID sind ein protokollierter Datenfehler, keine
  gültige Zahl. Bei Nicht-VALID darf die letzte gültige Zahl erhalten bleiben.
- Q = uint16: VALID=0, INVALID=1, UNAVAILABLE=2, STALE=3. Unbekannte Codes
  werden als nicht auswertbar behandelt, nie blind auf DISPLAY-Enums gecastet.
- AGE = uint32 Sekunden seit der letzten gültigen Quellaktualisierung,
  High/Low, abgerundet aus HALMET-Millisekunden; keine UTC.
  Nie gültiger Zeitbezug = 0xFFFFFFFF; bekanntes Alter sättigt bei
  0xFFFFFFFE. INVALID/STALE setzt bekanntes Alter nicht zurück.
- Konfigurationswerte und unveränderliche Kalibrierpunkte sind keine
  Live-Sensoren: ihr Alter bezieht sich auf bestätigtes Laden/Speichern
  beziehungsweise Aufnehmen, nicht auf ein neues physisches Sample.
  Sie werden nicht allein durch zunehmendes Alter STALE.
- Kontrollwerte wie Bitmasken, Bootkennung, Sitzung, Revision und Sequenz
  verwenden den jeweiligen vollständigen Integerbereich und die unten
  definierten Kontrollregeln, nicht die Never-valid-Messzahlenkonvention.

### Metadaten und N2K-Aktivität – 0x0000–0x000B

FC04 / HALMET → DISPLAY / SLOW. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0000 | CONTRACT_MAJOR | uint16 | 2 |
| 0x0001 | CONTRACT_MINOR | uint16 | 0 |
| 0x0002 | HALMET-Statusbitmaske | uint16 | Bits unten |
| 0x0003 | Reservierter Bestandsplatz | uint16 | Fest 0, ausdrücklich kein Bootzähler |
| 0x0004–0x0005 | BOOT_ID | uint32 | High/Low; Neustartkennung |
| 0x0006–0x0007 | PROVIDER_CAPABILITIES | uint32 | High/Low; Bitmaske |
| 0x0008 | N2K_ACTIVITY | uint16 | 0 unbekannt, 1 gültiges Telegramm in letzten 5 s, 2 keine solche aktuelle Aktivität |
| 0x0009 | Qualität des N2K-Aktivitätsmonitors | uint16 | Q, nicht Qualität aller N2K-Sensoren |
| 0x000A–0x000B | Alter des letzten gültigen empfangenen N2K-Telegramms | uint32 | AGE, High/Low |

0x0002: Bit 0 Modbus-Zustand initialisiert; Bit 3 echtes Alarmbackend vorhanden;
Bit 4 initialisiert und nicht Fault; Bit 15 Fault. Übrige Bits 0.
Ein gültiger Aktivitätsmonitor darf fehlenden N2K-Empfang melden; sein
Telegrammalter bleibt ohne jemals gültiges Telegramm unbekannt.
DISPLAY-N2K-online gilt nur bei N2K_ACTIVITY=1, Q=VALID und frischem Link.

PROVIDER_CAPABILITIES-Bits: 0 RPM, 1 Motorstunden, 2 Diesel, 3 Frischwasser,
4 Position, 5 UTC/Offset, 6 SOG, 7 TWS, 8 TWA, 9 TWD, 10 Böe, 11 Außenumwelt,
12 Tiefe, 13 Seegang, 14 Roll, 15 Alarme, 16 RPM-Kalibrierung,
17 Motorstunden setzen, 18 Dieselkalibrierung, 19 Frischwasserkalibrierung.
Übrige Bits 0. Ein gesetztes Bit bedeutet angebundener Provider, nicht
gültige Messungen; alle definierten Register bleiben auch ohne Provider
lesbar und liefern dann UNAVAILABLE beziehungsweise den beschriebenen
abgelehnten Befehl. Keine erfolgreichen Hardwareaktionen simulieren.

BOOT_ID ist ein vor Freigabe von Schreibbefehlen persistent erhöhter
uint32-Zähler, 1–0xFFFFFFFF; innerhalb eines Boots unverändert.
Fehlgeschlagene Persistenz oder erschöpfter Zähler: BOOT_ID=0, Fault,
keine Schreibbefehle. Kein stiller Rücksprung oder Wiederverwenden einer ID.
Sie ist keine UTC und kein Sensoralter. Der Client prüft Version und Boot-ID
beim Start, nach Wiederverbindung und vor Eröffnen einer Befehlsitzung.
Andere Major-Versionen sind inkompatibel; keine alten FC16-Zugriffe versuchen.

### Navigation und SOG – 0x0010–0x001A

FC04 / HALMET → DISPLAY / MEDIUM. FINAL / IMPLEMENTIERUNGSVERBINDLICH.
Position nur als gemeinsam gültiges Latitude-/Longitude-Paar verwenden.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0010–0x0011 | Latitude / position.latitude_degrees | int32 | 0,0000001°, -90 bis +90 | 0x0014 / 0x0015–0x0016 |
| 0x0012–0x0013 | Longitude / position.longitude_degrees | int32 | 0,0000001°, -180 bis +180 | 0x0014 / 0x0015–0x0016 |
| 0x0014 | Position-Qualität | uint16 | Q | Paarqualität |
| 0x0015–0x0016 | Position-Alter | uint32 | AGE | Letztes gültiges Paar |
| 0x0017 | Fahrt über Grund / sog_knots | uint16 | 0,01 kn | 0x0018 / 0x0019–0x001A |
| 0x0018 | SOG-Qualität | uint16 | Q | Nur SOG |
| 0x0019–0x001A | SOG-Alter | uint32 | AGE | Nur SOG |

Ein ungültiger Teil macht das Paar INVALID; fehlender Teil UNAVAILABLE,
sonst ein veralteter Teil STALE. Kein Ersetzen durch 0°/0 kn.
SOG wird nur aus tatsächlicher HALMET-Datenquelle geliefert, nicht im
DISPLAY aus Positionsdifferenzen rekonstruiert.

### UTC und Lokaloffset – 0x0020–0x002A

FC04 / HALMET → DISPLAY / SLOW. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0020–0x0023 | utc_timestamp_ms | uint64 | 1 ms seit 1970-01-01 00:00:00 UTC | 0x0024 / 0x0025–0x0026 |
| 0x0024 | UTC-Qualität | uint16 | Q | UTC-Quelle |
| 0x0025–0x0026 | UTC-Quellalter | uint32 | AGE | Seit gültigem UTC-Empfang |
| 0x0027 | local_utc_offset_minutes | int16 | 1 min, -1440 bis +1440 | 0x0028 / 0x0029–0x002A |
| 0x0028 | Offset-Qualität | uint16 | Q | Offset unabhängig von UTC |
| 0x0029–0x002A | Offset-Alter | uint32 | AGE | Seit gültigem Offset |

HALMET extrapoliert eine noch VALIDe UTC-Basis mit seiner monotonen Zeit
bis zum Snapshot; Alter bleibt das der echten UTC-Quelle. DISPLAY addiert
danach nur Zeit seit Empfang dieses Snapshots, nicht nochmals UTC-Quellalter.
DISPLAY-Bereich 0–253402300799999 ms beachten; außerhalb INVALID anzeigen.
Ohne gültigen Offset keine erfundene Lokalzeit/Zeitzone. Sonne und Mond
bleiben DISPLAY-Berechnungen aus Position und Zeit, keine eigenen Register.

### RPM und Motorlauf – 0x0030–0x0038

FC04 / HALMET → DISPLAY / FAST. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0030–0x0031 | Kalibrierte engine_rpm | uint32 | 0,1 U/min | 0x0032 / 0x0033–0x0034 |
| 0x0032 | RPM-Qualität | uint16 | Q | Kalibrierte RPM |
| 0x0033–0x0034 | RPM-Alter | uint32 | AGE | Echte Messung, nicht Kalibrierzeit |
| 0x0035 | Motor läuft | uint16 | 0 nein, 1 ja | 0x0036 / 0x0037–0x0038 |
| 0x0036 | Motorlauf-Qualität | uint16 | Q | Aus RPM-Qualität |
| 0x0037–0x0038 | Motorlauf-Alter | uint32 | AGE | Zugehörige RPM-Messung |

Quelle: RpmController / EngineRpm. Regulär gemessene Nullimpulse sind
VALID 0 RPM; keine behauptete Leitungsdiagnose. Motorlauf gilt bei gültigen
kalibrierten RPM über dem HALMET-Schwellenwert. DISPLAY wendet keinen
zweiten RPM-Faktor an und zählt keine konkurrierenden Motorstunden.

### Motorstunden und Abgastemperatur – 0x0040–0x0048

FC04 / HALMET → DISPLAY / SLOW. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0040–0x0041 | engine_hours | uint32 | 0,01 h | 0x0042 / 0x0043–0x0044 |
| 0x0042 | Stunden-Qualität | uint16 | Q | Initialisierter autoritativer Zähler |
| 0x0043–0x0044 | Stunden-Alter | uint32 | AGE | Letzte gültige Zähleraktualisierung |
| 0x0045 | engine_exhaust_temperature_celsius | int16 | 0,1 °C | 0x0046 / 0x0047–0x0048 |
| 0x0046 | Abgastemperatur-Qualität | uint16 | Q | Tatsächlicher Temperaturprovider |
| 0x0047–0x0048 | Abgastemperatur-Alter | uint32 | AGE | Nur numerische Temperatur |

Motorstunden stammen aus EngineRpm, laufen nur bei gültigem Motorlauf und
werden regulär alle 60 s gesichert. Bei fehlenden RPM pausiert der Zähler;
das macht einen korrekt initialisierten Stundenstand nicht automatisch
ungültig. Lade-/Persistenzfehler explizit melden, keine gültige Initialnull
anstelle eines nicht lesbaren gespeicherten Standes.
Ein Abgas-Schaltkontakt liefert nur das Alarmbit EXHAUST, keine Temperatur.
Ohne numerischen Temperaturprovider ist 0x0045 UNAVAILABLE.

### Tanks – Diesel 0x0050–0x005E, Frischwasser 0x0060–0x006E

FC04 / HALMET → DISPLAY / SLOW. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0050–0x0051 | diesel_liters | uint32 | 0,01 l | 0x0052 / 0x0053–0x0054 |
| 0x0052 | Diesel-Literqualität | uint16 | Q | Liter |
| 0x0053–0x0054 | Diesel-Literalter | uint32 | AGE | Quellmessung |
| 0x0055 | diesel_percent | uint16 | 0,01 %, 0–100 % | 0x0056 / 0x0057–0x0058 |
| 0x0056 | Diesel-Prozentqualität | uint16 | Q | Prozent |
| 0x0057–0x0058 | Diesel-Prozentalter | uint32 | AGE | Quellmessung |
| 0x0059–0x005A | Diesel-Kapazität | uint32 | 0,01 l | 0x005B / 0x005C–0x005D |
| 0x005B | Diesel-Kapazitätsqualität | uint16 | Q | Bestätigte Konfiguration |
| 0x005C–0x005D | Diesel-Kapazitätsalter | uint32 | AGE | Laden/Speichern |
| 0x005E | Diesel-Konfigurationsflags | uint16 | Bits unten | Gilt nur bei gültiger Konfiguration |
| 0x0060–0x0061 | freshwater_liters | uint32 | 0,01 l | 0x0062 / 0x0063–0x0064 |
| 0x0062 | Wasser-Literqualität | uint16 | Q | Liter |
| 0x0063–0x0064 | Wasser-Literalter | uint32 | AGE | Quellmessung |
| 0x0065 | freshwater_percent | uint16 | 0,01 %, 0–100 % | 0x0066 / 0x0067–0x0068 |
| 0x0066 | Wasser-Prozentqualität | uint16 | Q | Prozent |
| 0x0067–0x0068 | Wasser-Prozentalter | uint32 | AGE | Quellmessung |
| 0x0069–0x006A | Wasser-Kapazität | uint32 | 0,01 l | 0x006B / 0x006C–0x006D |
| 0x006B | Wasser-Kapazitätsqualität | uint16 | Q | Bestätigte Konfiguration |
| 0x006C–0x006D | Wasser-Kapazitätsalter | uint32 | AGE | Laden/Speichern |
| 0x006E | Wasser-Konfigurationsflags | uint16 | Bits unten | Gilt nur bei gültiger Konfiguration |

Quelle: DieselTank/FreshwaterTank/CalibratedTank, getrennte Persistenz und
HALMET-CurveInterpolator. Liter/Prozent behalten Qualität und Alter der
echten Rohmessung; ohne Kalibrierung UNAVAILABLE. Gültige 0 bedeutet leer.
Kapazität ist Konfiguration, keine Messung; vorhandener HALMET-Default 150 l
ist als Default kenntlich zu halten, kein Nachweis einer vermessenen Kapazität.
Konfigurationsflags: Bit 0 bestätigte Vierpunktkalibrierung vorhanden;
Bit 1 Kapazität stammt aus Default statt expliziter Konfiguration; andere 0.
HALMET bewahrt diese Herkunft bei Laden/Speichern; ein erfolgreicher
Tank-COMMIT setzt Bit 0 und löscht Bit 1. DISPLAY leitet Default nicht
allein aus dem Zahlenwert 150 l oder der Konfigurationsrevision ab.
DISPLAY verwendet HALMET-Liter und -Kapazität, nicht die bisherige feste
150-l-UI-Rechnung oder eine zweite Kalibrierkurve.

### Lesender Alarmvertrag – 0x0070–0x007A

FC04 / HALMET → DISPLAY / FAST. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0070–0x0071 | Aktive Alarmmaske | uint32 | High/Low, Bits unten |
| 0x0072–0x0073 | Von HALMET quittierte aktive Alarmmaske | uint32 | High/Low, Teilmenge aktiver Maske |
| 0x0074 | Alarmgeneration | uint16 | Modulo 65536, innerhalb BOOT_ID |
| 0x0075 | Alarmstatusbitmaske | uint16 | Bits unten |
| 0x0076 | Alarm-Snapshot-Qualität | uint16 | Q |
| 0x0077–0x0078 | Alarm-Snapshot-Alter | uint32 | AGE seit echter Backendaktualisierung |
| 0x0079–0x007A | Quittierbare aktive Alarmmaske | uint32 | High/Low, Teilmenge aktiver Maske |

Alarmbits unverändert: 0 FIRE, 1 OIL, 2 EXHAUST, 3 ENGINE_TEMP, 4 BILGE;
Maske 0x0000001F. Andere Bits sind unzulässig, kein lokales Umdeuten.
0x0075: Bit 0 echtes Backend vorhanden; Bit 1 mindestens ein Alarm aktiv;
Bit 2 mindestens ein aktiver Alarm unquittiert; Bit 3 Horn aktiv;
Bit 4 Backend unterstützt Quittierung. Übrige Bits 0.

Ein Snapshot ist nur VALID, wenn das echte Backend alle fünf relevanten
Alarmzustände zuverlässig bestimmt. Fehlende oder fehlerhafte Teilquellen
dürfen nicht als alarmfrei gelten. Ohne Backend UNAVAILABLE und Bit 0=0;
anfängliche Nullmasken sind dann keine gültige Entwarnung. Erhaltene
Masken mit Nicht-VALID sind nicht aktuell.
Generation erhöht sich bei Änderung von aktiv/quittiert/quittierbar/Horn
oder Snapshot-Qualität; Neustart ist zusätzlich an BOOT_ID erkennbar.
Sie dient als Gleichheits-/Episodenschutz, nicht als absoluter Zähler.
Nach Ende eines Alarms entfällt sein Quittierungsbit; erneute Aktivierung
ist neu unquittiert. Ein ACK beendet niemals den aktiven Alarm selbst.
HALMET-Hardwaretaster und DISPLAY-Anforderung benutzen dasselbe Backend.

Bei Nicht-VALID oder LINK_STALE bewahrt DISPLAY die zuletzt bekannten
aktiven Alarme und kennzeichnet sie als nicht aktuell; niemals automatisch
Masken auf 0 setzen, Overlay schließen oder Entwarnung ausgeben.
Dieser Cache stammt ausschließlich aus gültigen HALMET-REALDATA-Snapshots;
synthetische TESTDATEN sind keine zuletzt bekannten realen Alarme.
Quittierungsbedienung ist ohne aktuellen VALIDen Alarm-Snapshot gesperrt.
Ohne jemals gültigen Snapshot: Alarmstatus unbekannt, nicht „keine Alarme“.
Nur ein neuer vollständiger VALIDer Snapshot mit frischem Link darf die
Anzeige ersetzen oder einen nicht mehr aktiven Alarm entfernen.

### Wind und Böe – 0x0080–0x008F

FC04 / HALMET → DISPLAY / MEDIUM. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x0080 | wind_speed_knots / TWS | uint16 | 0,01 kn | 0x0081 / 0x0082–0x0083 |
| 0x0081 | TWS-Qualität | uint16 | Q | TWS |
| 0x0082–0x0083 | TWS-Alter | uint32 | AGE | TWS |
| 0x0084 | true_wind_angle_degrees / TWA | uint16 | 0,1°, [0,360), rechtsherum ab Bug | 0x0085 / 0x0086–0x0087 |
| 0x0085 | TWA-Qualität | uint16 | Q | TWA |
| 0x0086–0x0087 | TWA-Alter | uint32 | AGE | TWA |
| 0x0088 | true_wind_direction_degrees / TWD | uint16 | 0,1°, [0,360), rechtsherum ab geografisch Nord | 0x0089 / 0x008A–0x008B |
| 0x0089 | TWD-Qualität | uint16 | Q | TWD |
| 0x008A–0x008B | TWD-Alter | uint32 | AGE | TWD |
| 0x008C | wind_gust_knots / Böe | uint16 | 0,01 kn, 3-s-Mittel unten | 0x008D / 0x008E–0x008F |
| 0x008D | Böenqualität | uint16 | Q | Böe |
| 0x008E–0x008F | Böenalter | uint32 | AGE | Letzter gültiger Mittelabschluss |

HALMET liefert echte, semantisch passende Windwerte: scheinbarer Wind ist
nicht TWS; magnetische Richtung ist nicht TWD. Keine automatische Umdeutung
der bisher einzigen gebundenen N2K-Windreferenz zu mehreren Referenzen.
Fehlende Referenzen bleiben UNAVAILABLE; etwaige Umrechnung gehört HALMET
und benötigt tatsächlich gültige Eingangswerte. m/s → kn mit 3600/1852.

Böe ist das gleitende zeitgewichtete 3-s-Mittel aus gültigem wahrem Wind,
kein DWD-qualifiziertes Ereignis und kein 10-min-Maximum. Ein vollständiges
3-s-Fenster ohne Sampleabstand über 1 s ist erforderlich; zwischen gültigen
Samples zeitgewichtet interpolieren, nicht eine Datenlücke als Messung halten.
Ohne Fensterdeckung UNAVAILABLE, fehlerhafte Eingänge INVALID, bei
veraltetem Wind STALE; nach Unterbrechung vollständiges Fenster neu aufbauen.
DISPLAY speichert weiterhin das Maximum der gelieferten gültigen Böenwerte
je Minute in der bestehenden Historie, berechnet die Böe nicht selbst.

### Diagnose und Transporttest – 0x0090–0x0094

FC04 / HALMET → DISPLAY / SLOW; isolierter Transporttest MEDIUM.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0090 | Zuletzt terminal abgeschlossene Befehlssequenz | uint16 | Nur zusammen mit vollständigem Ergebnisblock auswerten |
| 0x0091 | Zugehöriges terminales Befehlsergebnis | uint16 | Resultatcodes unten |
| 0x0092 | HALMET-Kommunikationszustand | uint16 | INITIALIZING=0, READY=1, DEGRADED=2, FAULT=3 |
| 0x0093–0x0094 | Sekunden seit Initialisierung des HALMET-Modbus-Zustands | uint32 | 1 s, High/Low, monoton modulo 2^32 |

0x0093–0x0094 ist weder UTC noch Sensoralter. Im Testmodus genau diese
beiden Wörter zusammen alle 1 s lesen. Im Normalbetrieb enthält der
5-s-Diagnosepoll denselben unveränderten Wert; kein zweiter Dauerpoll nötig.
READY bedeutet initialisierte RTU-/Backendfunktion; fehlende oder gestörte
Provider können DEGRADED ergeben, interne fatale Fehler FAULT. Diese
Zustände ersetzen weder einzelne Messwertqualitäten noch DISPLAY-Linkstatus.

### Seegang und Roll – 0x00A0–0x00AD

FC04 / HALMET → DISPLAY / FAST, vollständiger Block wegen dynamischem Roll.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

Gemeinsam freigegebene Festlegung vom 07.11.2026. Der
zusammenhängende Bereich **0x00A0–0x00AD** folgt der bisherigen Blockgliederung
nach 0x0090–0x0094. Bestehende Adressen werden weder verschoben noch umgedeutet;
0x0095–0x009F bleiben undefiniert. Die bestehende Messwertsemantik,
Kodierung und Registertabelle werden unverändert übernommen.
Die Implementierungsfreigabe behauptet nicht, dass die Register bereits
in der vorhandenen Firmware auslesbar sind.

| Adresse | Name / Bedeutung | Einheit / Auflösung | Datentyp |
|---|---|---|---|
| 0x00A0 | WAVE_HEIGHT: Höhe der letzten vollständig erkannten gültigen Einzelwelle | m / 0,01 m | uint16 |
| 0x00A1 | SIGNIFICANT_WAVE_HEIGHT: Hs, Mittelwert des höchsten Drittels der vollständigen gültigen Einzelwellen im HALMET-Fenster | m / 0,01 m | uint16 |
| 0x00A2 | WAVE_PERIOD: robuste, von HALMET bestimmte repräsentative Periode der vollständigen gültigen Wellenzyklen | s / 0,1 s | uint16 |
| 0x00A3 | SEA_STATE_TREND | Enum gemäß untenstehender Tabelle | uint16 |
| 0x00A4 | SEA_STATE_STATUS | Enum gemäß untenstehender Tabelle | uint16 |
| 0x00A5–0x00A6 | SEA_STATE_AGE: Alter des letzten gültig abgeschlossenen Seegangsergebnisses, Zeitbezug des letzten gültigen Einzelwellenabschlusses | ganze Sekunden / 1 s | uint32, High/Low |
| 0x00A7 | ROLL: normalisierter Rollwinkel für die Bootsgrafik, eigener Bewegungswert | Grad / 0,1° | int16, Zweierkomplement |
| 0x00A8 | WAVE_HEIGHT_QUALITY | gemeinsame Messwertqualität | uint16 |
| 0x00A9 | SIGNIFICANT_WAVE_HEIGHT_QUALITY | gemeinsame Messwertqualität | uint16 |
| 0x00AA | WAVE_PERIOD_QUALITY | gemeinsame Messwertqualität | uint16 |
| 0x00AB | ROLL_QUALITY | gemeinsame Messwertqualität | uint16 |
| 0x00AC–0x00AD | ROLL_AGE: Alter des letzten gültigen Rollwertes | ganze Sekunden / 1 s | uint32, High/Low |

Die vier Qualitätsregister gelten jeweils ausschließlich für den zugeordneten
Messwert. SEA_STATE_STATUS ersetzt sie nicht. Insbesondere kann eine
Einzelwellenhöhe bereits gültig sein, während Hs und Periode noch nicht genügend
vollständige gültige Wellen besitzen. Roll hat eine eigene Qualität und ein
eigenes Datenalter; sein Zeitbezug ist nicht der Abschluss einer Welle.

Hs verwendet die höchsten `ceil(N / 3)` vollständigen gültigen Einzelwellen
des HALMET-Fensters. Die vorhandene repräsentative Periode ist der Median der
gültigen vollständigen Wellenperioden. DISPLAY führt diese Berechnungen nicht
aus und benötigt weder N noch die einzelnen Wellen. Hs und Periode werden erst
mit mindestens neun vollständigen gültigen Wellen gültig.

Roll verwendet das unveränderte Vorzeichen des vorhandenen HALMET-Motion-
Datenpfades: **positiv = Steuerbordseite abgesenkt**, **negativ = Backbordseite
abgesenkt**, 0° = keine Krängung. Keine Vorzeichenumkehr im DISPLAY.
Roll ist kein Eingang einer Wellenhöhenformel.

#### Gemeinsame Messwertkonvention

Diese Konvention wird hier erstmals gemeinsam festgelegt; zuvor waren
Messwertskalierung, übertragene Messwertqualität und Datenalter offen. Sie
gilt für den oben definierten Block und ist bei späteren Messdatenregistern
wiederzuverwenden, statt eine zweite unabhängige Konvention einzuführen.

- Die vorhandene Modbus-Bytefolge und High-Word/Low-Word-Reihenfolge gelten
  unverändert: im Register High-Byte vor Low-Byte, bei uint32 High-Word vor
  Low-Word. uint16 und int16 belegen je ein Register, uint32 zwei Register.
- Physikalischer Wert = kodierte Ganzzahl × angegebene Auflösung.
  HALMET rundet auf die nächste darstellbare Stufe; bei genau halben Stufen
  vom Nullpunkt weg. Für Roll erfolgt die Dekodierung vor der Skalierung
  als int16 im Zweierkomplement.
- uint16-Messwerte haben den nutzbaren Zahlenbereich 0–65534.
  0xFFFF ist für einen noch nie gültig belegten Messwert reserviert.
  int16-Messwerte haben den nutzbaren Zahlenbereich -32767–32767;
  das Bitmuster 0x8000 ist entsprechend reserviert.
- Nicht endliche oder nach Rundung nicht darstellbare Messwerte dürfen nicht
  durch Überlauf oder Begrenzung als gültig erscheinen. HALMET liefert für
  die betreffende Messgröße INVALID und keinen künstlichen gültigen Nullwert.
- Ein Zahlenregister ist nur bei zugehöriger Qualität VALID als aktueller
  Messwert verwendbar. Bei INVALID, UNAVAILABLE oder STALE darf der letzte
  gültig kodierte Zahlenwert erhalten bleiben, ist aber nicht aktuell.
  Ohne jemals gültig belegten Zahlenwert steht das reservierte Bitmuster im
  Register. Im Initialzustand vor Datenempfang ist die Qualität UNAVAILABLE;
  ein erkannter Fehler bleibt auch vor dem ersten gültigen Wert INVALID.
  Zahlenwert 0 ist kein Ungültigkeitskennzeichen.

| Messwertqualität | Numerischer Wert | Bedeutung |
|---|---|---|
| VALID | 0 | Zugeordneter Zahlenwert ist gültig und aktuell |
| INVALID | 1 | Zugeordneter Messwert ist ungültig |
| UNAVAILABLE | 2 | Kein aktuell verfügbares gültiges Ergebnis |
| STALE | 3 | Zugeordnetes letztes gültiges Ergebnis ist veraltet |

- Datenalter = monotone HALMET-Zeit seit dem zugehörigen letzten gültigen
  Abschluss beziehungsweise Roll-Update, in Millisekunden intern ermittelt
  und für die Übertragung auf ganze Sekunden abgerundet. Keine UTC und kein
  absoluter Zeitstempel.
- Ein noch nie vorhandener gültiger Zeitbezug wird als 0xFFFFFFFF übertragen.
  Bekannte Alter sättigen bei 0xFFFFFFFE Sekunden; kein modulo-Überlauf.
  Ungültigkeit oder STALE setzt ein bekanntes Alter nicht auf 0 zurück.
- SEA_STATE_AGE bezieht sich auf den letzten gültigen Einzelwellenabschluss,
  auch wenn Hs noch nicht gültig ist. Es ist nicht das Alter eines Heave-
  Telegramms und kein Ersatz für die einzelnen Qualitätsregister.
  ROLL_AGE bezieht sich ausschließlich auf den letzten gültigen Rollwert.
- Die bestehenden Metadaten-/Uptime-Register bleiben unverändert. Insbesondere
  bleibt 0x0093–0x0094 ein eigener Sekunden-Uptime-Wert modulo 2^32, kein
  Messwertalter.

#### Seegangstrend und Seegangsstatus

| SEA_STATE_TREND | Numerischer Wert |
|---|---|
| UNKNOWN | 0 |
| INCREASING | 1 |
| STABLE | 2 |
| DECREASING | 3 |

| SEA_STATE_STATUS | Numerischer Wert | Bedeutung |
|---|---|---|
| NOT_ENOUGH_DATA | 0 | Nicht genügend aktuell gültige Berechnungsdaten |
| VALID | 1 | HALMET besitzt aktuell gültige Seegangsstatistik |
| INPUT_STALE | 2 | Berechnungseingang veraltet; kein aktueller Seegangszustand |
| INVALID_INPUT | 3 | HALMET hat ungültige Berechnungseingänge erkannt |
| REBUILDING | 4 | Neuaufbau nach einer Unterbrechung, noch keine gültige Seegangsstatistik |

Andere Enumwerte sind nicht definiert. DISPLAY muss unbekannte Werte als
unbekannten beziehungsweise nicht auswertbaren Zustand anzeigen, niemals als
VALID oder als einen erfundenen Trend.

#### Aktualisierung, Alter und Anzeige

- HALMET aktualisiert Wellenhöhe, Hs und Periode ausschließlich aus
  vollständigen gültigen Wellenberechnungen. Trend entsteht ausschließlich
  aus gültigen HALMET-Hs-Zuständen. Roll wird unabhängig davon aus dem
  vorhandenen Motion-Datenpfad aktualisiert.
- Status, Qualität und Alter werden auch ohne neuen Wellenabschluss aktuell
  gehalten. Eine erfolgreich beantwortete Modbus-Abfrage macht einen
  veralteten Sensorwert nicht wieder gültig.
- INPUT_STALE und Messwertqualität STALE sind verschieden: Der erste Zustand
  betrifft den Berechnungseingang, der zweite das Alter des Ergebnisses.
  Bei INPUT_STALE oder INVALID_INPUT gibt es keine aktuellen Seegangswerte;
  erhaltene Zahlen dürfen nicht als aktuell angezeigt werden.
- Bei REBUILDING oder NOT_ENOUGH_DATA zeigt DISPLAY diesen Zustand und die
  einzelnen Qualitäten an. Eine bereits gültige Einzelwellenhöhe darf als
  solche erscheinen; fehlende Hs-/Periodenwerte werden nicht ersetzt.
  Bei nicht auswertbarem Trend liefert HALMET UNKNOWN.
- DISPLAY beachtet zusätzlich den unten definierten Polling-/Link-Vertrag.
  HALMET-Messwertqualität und DISPLAY-Linkzustand bleiben getrennt.
  Lokale alte UART-/Sensor-Timeoutkonstanten sind kein Ersatz für diesen
  Kommunikationsvertrag.
- DISPLAY berechnet keine Ersatzwerte, keine Wellenhöhe, kein Hs, keine
  Periode und keinen Trend. Die Sensorquelle darf später wechseln, ohne
  eine Änderung dieses Datenmodells im DISPLAY zu erfordern.

Nicht übertragen werden rohe NMEA-2000-Telegramme, PGN 127252, PGN 127257,
rohes Heave, interne Filterzustände, einzelne Wellenzyklen, das interne
30-Wellen-Fenster, interne Spitzen-/Nulldurchgänge, Trend-Referenzwerte,
Precision-9-Quelladresse oder sonstige sensorspezifische Details.

### Außenumwelt – 0x00B0–0x00BB

FC04 / HALMET → DISPLAY / MEDIUM. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x00B0 | pressure_hectopascals, atmosphärischer Luftdruck | uint16 | 0,1 hPa | 0x00B1 / 0x00B2–0x00B3 |
| 0x00B1 | Luftdruckqualität | uint16 | Q | Luftdruck |
| 0x00B2–0x00B3 | Luftdruckalter | uint32 | AGE | Luftdruck |
| 0x00B4 | outside_temperature_celsius | int16 | 0,1 °C | 0x00B5 / 0x00B6–0x00B7 |
| 0x00B5 | Außenlufttemperatur-Qualität | uint16 | Q | Temperatur |
| 0x00B6–0x00B7 | Temperatur-Alter | uint32 | AGE | Temperatur |
| 0x00B8 | humidity_percent, Außenluftfeuchte | uint16 | 0,01 %, 0–100 % | 0x00B9 / 0x00BA–0x00BB |
| 0x00B9 | Feuchtequalität | uint16 | Q | Feuchte |
| 0x00BA–0x00BB | Feuchtealter | uint32 | AGE | Feuchte |

Alleinige Quelle: tatsächlich angeschlossener lokaler Adafruit BME280 auf
I2C-Adresse `0x77`. Kein NMEA-2000-Fallback; N2K darf diesen Registerblock weder
initial befüllen noch später überschreiben. Fehlt der Sensor oder ist kein
gültiger lokaler Messwert verfügbar, ist die Qualität UNAVAILABLE. Letzter
gültiger Wert und dessen Alter bleiben gemäß den allgemeinen Wert-/AGE-Regeln
erhalten; nie gültig bleibt Never-valid. Keine Ersatzwerte.

**REAL HARDWARE VERIFIED – 11.11.2026:** Die drei realen BME280-Werte werden
über HALMET → Modbus RTU → RS-485 → DISPLAY übertragen und dort angezeigt.
Luftdruck ist nicht Motoröldruck; Meerestemperatur ist nicht Außenlufttemperatur.
Wetterdiagnosen, Trends, Sonne/Mond und Historie werden nicht übertragen.

### Tiefe – 0x00C0–0x00C4

FC04 / HALMET → DISPLAY / MEDIUM. FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung / DISPLAY-Feld | Datentyp | Skalierung / Einheit | Qualität / Alter |
|---|---|---|---|---|
| 0x00C0–0x00C1 | depth_meters, Tiefe unter Geber | uint32 | 0,01 m, nicht negativ | 0x00C2 / 0x00C3–0x00C4 |
| 0x00C2 | Tiefenqualität | uint16 | Q | Tiefe |
| 0x00C3–0x00C4 | Tiefenalter | uint32 | AGE | Tiefe |

Referenz ist ausdrücklich unter dem Schwinger, nicht Wasseroberfläche
oder Kiel. Keine heimliche Offsetkorrektur. HALMET benötigt eine passende
reale Tiefenquelle; bis dahin UNAVAILABLE. Ein Montage-/Kieloffset ist
kein derzeit benötigter DISPLAY-Wert und wird nicht erfunden.

### Optionale HALMET-Firmwaremetadaten – 0x00D0–0x00D5

FC04 / HALMET → DISPLAY / SLOW (5 s), ein zusammenhängender Read mit 6 Wörtern.
Kompatible optionale Ergänzung; bestehender FINAL-Metadatenblock
0x0000–0x000B, reserviertes Wort 0x0003, Capability-Bits und
Protokollversion 2.0 bleiben unverändert.

| Adresse | Bedeutung | Datentyp | Kodierung |
|---|---|---|---|
| 0x00D0 | HALMET-Firmware MAJOR | uint16 | 0–65535 |
| 0x00D1 | HALMET-Firmware MINOR | uint16 | 0–65535 |
| 0x00D2 | HALMET-Firmware PATCH | uint16 | 0–65535 |
| 0x00D3–0x00D4 | Eigener HALMET-Git-Präfix | uint32 | High/Low; erste 7 Hex-Zeichen als 28-Bit-Zahl |
| 0x00D5 | Buildflags | uint16 | Bit 0: Git-Präfix bekannt; Bit 1: Arbeitsbaum dirty; übrige Bits null |

Der Präfix wird mit führenden Nullen als genau sieben kleine Hex-Zeichen
dargestellt, bei Bit 1 mit `-dirty`. Ohne Git sind Präfix und Flags null;
die Buildkennung lautet `unknown`. Ein bekannter Präfix `0000000` bleibt durch
Bit 0 von `unknown` unterscheidbar. Bit 1 ohne Bit 0 ist ungültig.
Werte über 0x0FFFFFFF, unbekannte Flags oder ein von null verschiedener
Präfix ohne Bit 0 sind ungültig; keine teilweise gültige Anzeige.

Quelle ist ausschließlich der aktuelle HALMET-Build aus dessen eigener
VERSION-Datei und Git-Repository. SemVer, Buildkennung, Protokollversion
(0x0000/0x0001) und persistente BOOT_ID (0x0004/0x0005) sind unabhängig.
Keine neue Boot-/Protokollsemantik und keine Änderung bestehender Messwerte.

Ältere DISPLAY-Clients ignorieren diesen Zusatzblock. Antwortet ein älteres
HALMET darauf mit Exception 0x02, markiert DISPLAY ausschließlich die optionale
Firmwareinformation als nicht verfügbar; das ist kein Linkausfall und kein
Grund, normale Reads/Befehle zu sperren. Erneute Erkennung nach Reconnect oder
Bootwechsel. Nicht unterstützte Blöcke werden bis dahin nicht weiter abgefragt.
Bei Linkausfall, Bootwechsel, fehlgeschlagenem Versions-/Metadatenread oder
ungültigem Versionsblock werden keine gespeicherten HALMET-Versionen als
aktuell ausgegeben. Ein neuer Versionsread mit gültigen aktuellen
Protokollmetadaten stellt die Verfügbarkeit wieder her. SIMULATION darf keine
HALMET-Firmware erfinden.

### Vollständiges Befehlsresultat – 0x0100–0x010D

FC04 / HALMET → DISPLAY / bedarfsweise 100 ms.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0100–0x0101 | BOOT_ID des angenommenen Befehls | uint32 | High/Low |
| 0x0102–0x0103 | CLIENT_SESSION_ID | uint32 | High/Low |
| 0x0104 | Befehlssequenz | uint16 | Kontrollsequenz |
| 0x0105 | Befehlscode | uint16 | Codes unten |
| 0x0106–0x0107 | Unverändertes Befehlsargument | uint32 | High/Low, Bitmuster bei float32 |
| 0x0108 | Ausführungsphase | uint16 | 0 IDLE, 1 RUNNING, 2 TERMINAL |
| 0x0109 | Fachliches Resultat | uint16 | Resultatcodes unten; bei RUNNING IDLE |
| 0x010A | Detail | uint16 | 0 keines; 1 Parameter; 2 Quelle; 3 Kalibrierpunkte; 4 Persistenz; 5 Alarmgeneration; 6 Transaktion |
| 0x010B–0x010C | RESULT_VALUE | uint32 | High/Low; befehlsspezifisch unten, sonst 0 |
| 0x010D | Erwartete Alarmgeneration aus dem Befehlsblock | uint16 | Unveränderter Echo-Wert |

IDLE bedeutet kein angenommenes Resultat, nicht Erfolg. Bei RUNNING darf
RESULT_VALUE nicht als Endergebnis verwendet werden. DISPLAY prüft den
vollständigen Schlüssel Boot/Sitzung/Sequenz/Code/Argument/Alarmgeneration;
0x0090/0x0091 allein reichen nicht zur Zuordnung.

### Tank-Kalibrierassistent – 0x0200–0x021B

FC04 / HALMET → DISPLAY / FAST nur bei aktivem Assistenten.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0200 | Aktuelles Tankziel | uint16 | 0 keines, 3 Diesel, 4 Frischwasser |
| 0x0201 | Assistentenzustand | uint16 | Zustände unten |
| 0x0202 | Nächster Punkt | uint16 | 0 VOLL, 1 C-40, 2 C-80, 3 LEER, 4 vollständig |
| 0x0203 | Aufgenommene Punkte | uint16 | Bits 0–3; andere 0 |
| 0x0204–0x0205 | CALIBRATION_ID | uint32 | High/Low; 0 ohne Staging, sonst nicht 0 |
| 0x0206–0x0207 | Besitzer CLIENT_SESSION_ID | uint32 | High/Low |
| 0x0208–0x0209 | Vorgemerkte Kapazität C | uint32 | 0,01 l |
| 0x020A–0x020B | Tatsächlicher aktueller Tank-Rohwert | float32 | Einheit 0x020F, Skalierung 1 |
| 0x020C | Rohwertqualität | uint16 | Q |
| 0x020D–0x020E | Rohwertalter | uint32 | AGE |
| 0x020F | Rohwerteinheit | uint16 | 0 unbekannt, 1 Ohm, 2 V |
| 0x0210–0x0211 | Aufgenommener Rohpunkt VOLL | float32 | Gleiche Rohwerteinheit |
| 0x0212–0x0213 | Aufgenommener Rohpunkt C-40 | float32 | Gleiche Rohwerteinheit |
| 0x0214–0x0215 | Aufgenommener Rohpunkt C-80 | float32 | Gleiche Rohwerteinheit |
| 0x0216–0x0217 | Aufgenommener Rohpunkt LEER | float32 | Gleiche Rohwerteinheit |
| 0x0218–0x0219 | Bestätigte Tank-Konfigurationsrevision | uint32 | High/Low |
| 0x021A | Letztes Assistentenresultat | uint16 | Resultatcodes |
| 0x021B | Assistentenflags | uint16 | Bit 0 gültige bestehende Kalibrierung; Bit 1 realer Rohprovider vorhanden; andere 0 |

Zustände: IDLE=0, COLLECTING=1, READY_TO_COMMIT=2, COMMITTING=3,
COMMITTED=4, ERROR=5, ABORTED=6. Ohne aktives Ziel IDLE, ID=0,
Punktmaske=0, Kapazität Never-valid, Rohwertqualität UNAVAILABLE,
Rohwerteinheit unbekannt. Ziel/ID/Zustand bestimmen die Verwendbarkeit
der Stagingfelder; eine Kapazität ohne gültiges Staging ist keine Messung.
Fehlende Punkte enthalten Never-valid; nur gesetzte Maskenbits bedeuten
erfolgreich und real aufgenommene Punkte. Aufgenommene Punkte sind
unveränderliche Kalibrierdaten, nicht zunehmend veraltende Livewerte.
Diesel-Ohm und Frischwasser-Volt sind der vorhandene Modulplan, müssen aber
vom tatsächlich angebundenen HALMET-Provider bestätigt werden. Einheiten
dürfen innerhalb einer Kalibrierung nicht wechseln.

### RPM-Kalibriermetadaten – 0x0230–0x023B

FC04 / HALMET → DISPLAY / FAST nur bei geöffnetem RPM-Assistenten.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x0230–0x0231 | Autoritativer RPM-Faktor | float32 | Dimensionslos, Skalierung 1, endlich > 0 |
| 0x0232 | Faktorqualität | uint16 | Q, Konfiguration |
| 0x0233–0x0234 | Faktoralter | uint32 | AGE seit bestätigtem Laden/Speichern |
| 0x0235–0x0236 | Echte unkalibrierte Roh-RPM | uint32 | 0,1 U/min |
| 0x0237 | Roh-RPM-Qualität | uint16 | Q |
| 0x0238–0x0239 | Roh-RPM-Alter | uint32 | AGE |
| 0x023A–0x023B | RPM-Konfigurationsrevision | uint32 | High/Low |

Roh-RPM dienen nur dem Assistenten. Normale RPM kommen bereits kalibriert
aus 0x0030–0x0031. Gültig geladene beziehungsweise bestätigte Defaults
sind Konfiguration; Ladefehler sind nicht durch gültigen Faktor 1 zu verbergen.
Konfigurationsrevisionen beginnen bei 0 für den bestätigten Ausgangsstand,
erhöhen sich persistent pro erfolgreicher Änderung und werden nicht als
Sensoralter interpretiert. Bei uint32-Erschöpfung keine weitere Änderung
stillschweigend unter derselben Revision speichern.

### Holding-Befehlsblock – 0x1000–0x1008

FC03 / HALMET → DISPLAY: angenommener Block ohne Seiteneffekt lesbar.
FC16 / DISPLAY → HALMET: ausschließlich neun Wörter ab 0x1000.
FINAL / IMPLEMENTIERUNGSVERBINDLICH.

| Adresse | Bedeutung | Datentyp | Kodierung / Einheit |
|---|---|---|---|
| 0x1000 | Sequenznummer | uint16 | 0 nur SESSION_OPEN, sonst 1–65535 |
| 0x1001 | command_code | uint16 | Codes unten |
| 0x1002–0x1003 | Argument / Alarmmaske | uint32 | High/Low; bestehende Adressen unverändert |
| 0x1004–0x1005 | Erwartete BOOT_ID | uint32 | High/Low |
| 0x1006–0x1007 | CLIENT_SESSION_ID | uint32 | High/Low, nicht 0 |
| 0x1008 | Erwartete Alarmgeneration | uint16 | Bei ALARM_ACK aktueller 0x0074-Wert, sonst 0 |

Die Erweiterung ist nötig, um alte Befehle nach Neustart und Quittierungen
für eine inzwischen andere Alarmepisode nicht unbemerkt auszuführen.
Die vorhandenen ersten vier Adressen bleiben erhalten; ein alter
Vierregister-Client ist trotzdem inkompatibel und wird abgelehnt.

| Code | Befehl | Argument | RESULT_VALUE bei OK |
|---|---|---|---|
| 0x0000 | NOP / IDLE | 0 | 0, Resultat IDLE statt OK |
| 0x0001 | ALARM_ACK | uint32 angeforderte Alarmmaske | Tatsächlich neu quittierte Teilmaske |
| 0x0002 | SESSION_OPEN | 0, Sequenz 0 | Neue CLIENT_SESSION_ID |
| 0x0003 | SESSION_CLOSE | 0 | 0 |
| 0x0101 | RPM_SET_FACTOR | float32-Bitmuster, endlich > 0 | Bestätigter float32-Faktor als Bitmuster |
| 0x0102 | RPM_CALIBRATE_REFERENCE | uint32, 0,1 U/min, > 0 | Bestätigter float32-Faktor als Bitmuster |
| 0x0103 | ENGINE_HOURS_SET | uint32, 0,01 h | Bestätigter kodierter Stundenstand |
| 0x0201 | DIESEL_CAL_BEGIN | uint32 Kapazität, 0,01 l | CALIBRATION_ID |
| 0x0202 | DIESEL_CAL_CAPTURE_NEXT | CALIBRATION_ID | Aufgenommener Punktindex 0–3 |
| 0x0203 | DIESEL_CAL_REPEAT_LAST | CALIBRATION_ID | Wieder freigegebener Punktindex 0–3 |
| 0x0204 | DIESEL_CAL_COMMIT | CALIBRATION_ID | Neue Konfigurationsrevision |
| 0x0205 | DIESEL_CAL_ABORT | CALIBRATION_ID | 0 |
| 0x0301 | FRESHWATER_CAL_BEGIN | uint32 Kapazität, 0,01 l | CALIBRATION_ID |
| 0x0302 | FRESHWATER_CAL_CAPTURE_NEXT | CALIBRATION_ID | Aufgenommener Punktindex 0–3 |
| 0x0303 | FRESHWATER_CAL_REPEAT_LAST | CALIBRATION_ID | Wieder freigegebener Punktindex 0–3 |
| 0x0304 | FRESHWATER_CAL_COMMIT | CALIBRATION_ID | Neue Konfigurationsrevision |
| 0x0305 | FRESHWATER_CAL_ABORT | CALIBRATION_ID | 0 |

Integer-Messargumente verwenden ihren nutzbaren Messbereich, keine
Never-valid-Muster. Rohpunkt-Upload aus DISPLAY ist nicht vorgesehen.
Resultatcodes: IDLE=0, OK=1, INVALID_COMMAND=2, INVALID_ARGUMENT=3,
NOT_ACTIVE=4, REJECTED=5, INTERNAL_ERROR=6, INVALID_STATE=7,
DATA_UNAVAILABLE=8, DATA_STALE=9, INVALID_MEASUREMENT=10,
CALIBRATION_INVALID=11, PERSISTENCE_ERROR=12, CONFLICT=13.
Bestehende Codes 0–6 bleiben unverändert. Neue Codes sind keine
Modbus-Exceptions und kein zusätzlicher ACK-Transport.

### Sitzung, Sequenz und Resultat – FINAL / IMPLEMENTIERUNGSVERBINDLICH

1. DISPLAY liest Version/BOOT_ID und die zuletzt bekannte Sitzung.
   Es wählt eine nicht-null CLIENT_SESSION_ID, numerisch größer als die
   letzte HALMET-Sitzung und sein eigener persistierter Sitzungszähler.
   Den neuen Zähler vor Senden persistent speichern; niemals uint32
   stillschweigend umbrechen. Erschöpfung ist ein expliziter Fehler.
2. SESSION_OPEN enthält aktuelle BOOT_ID, neue Sitzung, Sequenz 0,
   Argument 0 und Alarmgeneration 0. HALMET akzeptiert keine frühere oder
   wiederverwendete Sitzung innerhalb dieses Boots. Ein neuer Boot startet
   mit keiner Sitzung. Ein neuer Sitzungsbesitzer verwirft nur ungespeicherte
   Tank-Stagingdaten, niemals die bestehende Kalibrierung.
3. Pro Sitzung genau ein ausstehender Befehl. Sequenzen 1–65535 lückenlos
   aufsteigend; nach 65535 eine neue Sitzung eröffnen, kein Sequenz-Wrap.
   Auch ein fachlich abgelehnter, aber angenommener Befehl verbraucht seine
   Sequenz. SESSION_CLOSE beendet die Sitzung und verwirft RAM-Staging.
4. HALMET behält den letzten angenommenen Block und sein RUNNING/TERMINAL-
   Resultat bis zum nächsten angenommenen Befehl. Eine identische Wiederholung
   desselben letzten Schlüssels liefert denselben Zustand, ohne neue Aktion.
   Gleiche Sequenz mit anderem Inhalt, ältere Sequenz, Sequenzlücke,
   falscher Boot oder falsche Sitzung: Exception 0x03, keine Aktion,
   kein Überschreiben des ursprünglichen Resultats. Ein verspätetes
   SESSION_OPEN nach späteren Befehlen darf keine aktive Sitzung zurücksetzen.
5. Während RUNNING wird ein anderer Befehl oder Sitzungswechsel mit
   Exception 0x06 (busy) abgelehnt. Annahme/Resultat-Snapshot bleiben
   kurz; Sensorerfassung und Persistenz laufen außerhalb des RTU-Callbacks.
6. Nur eine vollständig passende FC16-Antwort bestätigt Annahme.
   DISPLAY liest dann den ganzen Resultatblock bis zum passenden TERMINAL-
   Zustand. Erfolg erfordert OK beziehungsweise beim NOP das erwartete IDLE.
   Die Diagnosewörter allein und ein FC16-Echo genügen nicht.
7. Transportfehler bei FC16 bedeuten unbekannte Annahme, nicht fachliche
   Ablehnung. Zuerst Resultat abfragen; ein Retry darf ausschließlich den
   exakt identischen Block senden, niemals neue Sequenz/Argumente.
   Nach 10 s ohne terminales Resultat „Ergebnis unbekannt“ melden,
   keine weitere Änderung senden; Abfragen bis Klärung fortsetzen.
8. Nach HALMET-Neustart sind RAM-Resultat und Staging weg. Alte Boot-ID
   wird abgelehnt; keine automatische Wiederholung einer unklaren
   persistierenden Aktion unter neuer Sitzung. Erst autoritative Werte,
   Revision und Alarmzustand lesen; nötigenfalls neue Benutzerbestätigung.
   Kein Exactly-once-Versprechen über einen Stromausfall hinweg.
9. Vor dem Wiederverwenden des Resultats immer den kompletten Schlüssel
   prüfen. Das alte 65536-Einträge-WIP-Caching, das geänderte Inhalte unter
   gleicher Sequenz ignoriert, ist kein Version-2-Verhalten.

Form-/Bereichsfehler: Exception 0x02 für ungültige Adresse/Bereich,
0x03 für falsche Wortzahl oder Kontrollschlüssel, 0x01 für nicht
unterstützte Function Codes. BOOT_ID=0/Fault verhindert Annahme mit 0x04.
Fachliche Argument-, Quellen- und Persistenzfehler nach gültiger Annahme
erscheinen ausschließlich im zugeordneten terminalen Resultat.

### ALARM_ACK – FINAL / IMPLEMENTIERUNGSVERBINDLICH

- Ohne echtes Backend oder Quittierungsunterstützung immer REJECTED,
  auch bei einem sonst ungültigen Alarmargument. Damit ist die frühere
  REJECTED/INVALID_ARGUMENT-Abgrenzung ausdrücklich abgeschlossen.
  Form-/Boot-/Sitzungsfehler sind vorgelagerte Modbus-Exceptions.
- Mit Backend: Maske muss nicht-null sein und nur Bits 0–4 enthalten;
  sonst INVALID_ARGUMENT. Snapshot muss aktuell VALID sein, sonst
  DATA_UNAVAILABLE, DATA_STALE oder INVALID_MEASUREMENT.
- Erwartete Alarmgeneration muss unmittelbar vor der Backendaktion
  zur aktuellen Generation passen, sonst CONFLICT und keine Aktion.
  DISPLAY aktualisiert dann den Snapshot; keine automatische Quittierung
  einer inzwischen neu aufgetretenen Episode.
- Kein angeforderter Alarm aktiv: NOT_ACTIVE. Sonst neu quittierbare
  Teilmenge = angefordert & aktiv & quittierbar & nicht-quittiert.
  Bereits quittierte angeforderte aktive Alarme benötigen keine neue Aktion.
  Keine neu quittierbare Teilmenge und nicht ausschließlich bereits
  quittierte aktive Anforderung: REJECTED.
- Backendaktion nur für diese Teilmenge; OK erst nach bestätigter Wirkung.
  RESULT_VALUE enthält die tatsächlich neu quittierte Teilmaske.
  Nicht aktive/nicht quittierbare Teile werden nicht als quittiert behauptet.
  Ausschließlich bereits quittierte aktive Anforderung: OK mit Teilmaske 0.
- DISPLAY ändert Alarmmasken nicht lokal und wartet für die Anzeige auf
  den neuen HALMET-Snapshot. Physische Backendänderungen während einer
  Aktion müssen ohne Quittierung einer neuen Episode abgeglichen werden.

### Kalibrierabläufe – FINAL / IMPLEMENTIERUNGSVERBINDLICH

RPM_SET_FACTOR verwendet RpmController::set_factor(), endlich > 0;
HALMET prüft auch die Darstellbarkeit daraus berechneter RPM.
RPM_CALIBRATE_REFERENCE verwendet eine aktuell VALIDe echte Roh-RPM > 0
und RpmController::calibrate_reference(); Faktor = Referenz/Roh-RPM.
Fehlende, veraltete, ungültige oder gültige Null-RPM sind unterscheidbare
Ablehnungen: DATA_UNAVAILABLE, DATA_STALE, INVALID_MEASUREMENT
beziehungsweise INVALID_STATE. Ungültiges Referenzargument ist
INVALID_ARGUMENT; kein DISPLAY-Ersatzrohwert. Beide Aktionen persistieren den
resultierenden Faktor und erhöhen die RPM-Konfigurationsrevision nur bei
Erfolg. Die Referenz ist kein konkurrierender dauerhaft aktiver Modus.

ENGINE_HOURS_SET verwendet RpmController::set_total_hours(), nicht negativ,
kodierbar, nach Benutzerbestätigung. HALMET rechnet vorher bis zum
Änderungszeitpunkt ab, setzt/persistiert die Basis und zählt danach nur
echten Motorlauf. Erfolgreiches administratives Stundensetzen erhöht
ebenfalls die RPM-Konfigurationsrevision; reguläres Zählen und periodische
Checkpoints erhöhen diese administrative Revision nicht.
Kein DISPLAY-NVS-Zähler und keine Doppelzählung.

Für beide Tanks gilt derselbe Ablauf:

1. BEGIN prüft realen passenden Rohprovider, Kapazität C > 80 l und
   darstellbare, unterschiedliche Ziele C, C-40, C-80, 0. Fehlender Provider:
   DATA_UNAVAILABLE; ungültige Kapazität: INVALID_ARGUMENT. Ein bestehendes
   COLLECTING/READY_TO_COMMIT/ERROR-Staging zuerst abbrechen, sonst
   INVALID_STATE, auch bei gleicher Tankart. Nach COMMITTED/ABORTED darf
   BEGIN ein neues Staging erzeugen. HALMET merkt die aktuelle bestätigte
   Tankrevision als Basisrevision vor und erzeugt eine innerhalb des Boots
   einmalige CALIBRATION_ID, startet COLLECTING mit leerer Punktmaske
   und hält den bestehenden gespeicherten Satz weiter produktiv.
2. DISPLAY führt den Benutzer durch VOLL, exakt 40 l entnehmen,
   weitere exakt 40 l entnehmen, LEER. CAPTURE_NEXT mit passender
   Tankart, Sitzungsbesitzer und CALIBRATION_ID fordert den nächsten
   noch fehlenden Punkt an. Nur COLLECTING mit nächstem Punkt 0–3 ist
   zulässig, sonst INVALID_STATE. HALMET verwendet das erste echte VALIDe
   Quellsample mit Zeitstempel nach Befehlsannahme, innerhalb von 5 s.
   Keine alte Vorschau als neue Messung ausgeben, keine Fake-Rohwerte,
   keine zusätzliche DISPLAY-Kurve. Ohne solches Sample terminaler
   Quellenfehler, Punkt/Schritt unverändert; bereits vorhandene Punkte
   bleiben nutzbar. Erfolgreiche Aufnahme speichert Wert und Einheit
   im HALMET-RAM, setzt das Bit und rückt genau einen Schritt weiter.
   Quellenfehler entsprechen Q: UNAVAILABLE → DATA_UNAVAILABLE,
   STALE → DATA_STALE, INVALID → INVALID_MEASUREMENT. Ohne neues Sample
   trotz bisher VALIDer Vorschau: DATA_STALE. Einheitenwechsel:
   INVALID_MEASUREMENT. Nach weniger als vier Punkten COLLECTING.
3. REPEAT_LAST entfernt nur den zuletzt aufgenommenen Punkt und
   setzt den nächsten Schritt entsprechend zurück. Mindestens ein
   Punkt muss vorhanden sein; zulässig in COLLECTING/READY_TO_COMMIT/ERROR,
   sonst INVALID_STATE. Zustand danach COLLECTING.
   Folgeaufnahme benötigt neue Sequenz
   und echtes neues Sample. Eine Transportwiederholung desselben
   CAPTURE darf niemals den nächsten Punkt zusätzlich aufnehmen.
4. Nach vier Punkten prüft HALMET endliche, in beiden möglichen
   Richtungen streng monotone Rohpunkte. Keine künstliche Mindestdifferenz.
   Gültig: READY_TO_COMMIT. Ungültig: ERROR/CALIBRATION_INVALID;
   die Punkte bleiben für Wiederholung erhalten.
5. COMMIT prüft ID/Besitzer, vollständige gültige Punkte und Basisrevision.
   Eine zwischenzeitliche konkurrierende Konfigurationsänderung ergibt
   CONFLICT. HALMET speichert Kapazität und vier Punkte als einen
   validierten Gesamtsatz für den betreffenden Tank, prüft Persistenz
   durch Rücklesen und veröffentlicht erst danach Kurve/Revision.
   OK/COMMITTED ausschließlich nach bestätigtem Speichern.
   Speicherfehler: ERROR/PERSISTENCE_ERROR bei unveränderten Punkten
   und alter bestätigter Revision. Ein neuer COMMIT darf nach erneutem
   Prüfen dieser vollständigen gültigen Punkte wieder versucht werden.
   COMMIT ohne vollständige Punkte: INVALID_STATE; ungültige Punkte:
   CALIBRATION_INVALID. Nach COMMITTED kein weiterer COMMIT desselben
   Stagings mit neuer Sequenz: INVALID_STATE, kein zweites Speichern.
6. SensESP-CurveInterpolator des vorhandenen CalibratedTank verwenden:
   Ziele C, C-40, C-80, 0, abschnittsweise linear, bestehende Quell-
   und Ergebnisbegrenzung, keine Extrapolation und keine zweite DISPLAY-
   Kalibrierlogik. Konfigurationsänderung ist kein neues Sensorsample;
   Liter/Prozent bleiben bis zu echter neuer Messung UNAVAILABLE.
7. ABORT verwirft ausschließlich RAM-Staging. Erfolgreicher COMMIT
   bleibt gespeichert, ein danach gesendetes ABORT ist INVALID_STATE.
   Bereits ABORTED mit passender Tankart/ID darf erneut OK liefern.
   ABORT behält dafür nur Ziel/ID/Besitzer und Zustand ABORTED; Punktmaske
   wird 0, Kapazität und Punkte Never-valid. SESSION_CLOSE, neue Sitzung
   oder Neustart entfernen auch diese Kennung und setzen IDLE/ID=0.
   Bei Fehlern bleiben alte bestätigte Daten und Revision maßgeblich;
   kein halber neuer Satz darf produktiv werden. Nach Neustart kein
   automatisches Wiederaufnehmen der RAM-Sitzung.

Pro Sitzung ein Tank-Stagingobjekt; laufende RPM-/Stundenänderungen
verändern es nicht. Neue IDs/revisionierte Daten nie stillschweigend
umbrechen. Persistierende Backendaktionen müssen den alten gültigen
Datensatz bis zur bestätigten neuen Version erhalten; die vorhandenen
separaten Kapazitäts-/Punktsetter allein sind kein atomarer Tank-COMMIT.
Dieser Vertrag verlangt kein bestimmtes neues Speicherframework, aber
eine überprüfte Gesamtsatztransaktion und explizite PERSISTENCE_ERROR-
Rückmeldung. Stromausfall während Speicherung kann ein ungeklärtes
Befehlsresultat hinterlassen; nach Neustart nur gültigen alten oder neuen
Gesamtsatz laden, niemals daraus einen Erfolg im DISPLAY erfinden.

### Polling und Linkausfall – FINAL / IMPLEMENTIERUNGSVERBINDLICH

| Klasse / Modus | Intervall | Vollständige FC04-Blöcke |
|---|---|---|
| FAST | 500 ms | 0x0030–0x0038 RPM/Motorlauf; 0x0070–0x007A Alarme; 0x00A0–0x00AD Seegang/Roll |
| MEDIUM | 1 s | 0x0010–0x001A Navigation/SOG; 0x0080–0x008F Wind; 0x00B0–0x00BB Umwelt; 0x00C0–0x00C4 Tiefe |
| SLOW | 5 s | 0x0000–0x000B Metadaten; 0x0020–0x002A UTC/Offset; 0x0040–0x0048 Stunden/Temperatur; 0x0050–0x005E Diesel; 0x0060–0x006E Wasser; 0x0090–0x0094 Diagnose; optional 0x00D0–0x00D5 HALMET-Firmware |
| Transporttest / Offline-Probe | 1 s | 0x0093–0x0094 als ein FC04 |
| Tank-/RPM-Assistent geöffnet | 500 ms | 0x0200–0x021B beziehungsweise 0x0230–0x023B, nur bei Bedarf |
| Befehlsresultat ausstehend | 100 ms | 0x0100–0x010D, bis Ergebnis geklärt |

Seegang/Roll wird wegen Roll als gemeinsamer FAST-Block gelesen; keine
zweite Rollmap, kein separater Sensorfilter, keine zweite Historie.
Jeder Tabellenblock wird in einer zusammenhängenden Anfrage gelesen,
keine Einzelwertpolls und keine Zugriffe über undefinierte Lücken.
Fällige Polls werden fair ohne Überlappung und ohne Nachholbursts
serialisiert; Safety-Polls dürfen nicht durch einen Assistenten verhungern.
Nicht angebundene Provider sind über Capabilities erkennbar; nach einer
initialen UNAVAILABLE-Lesung muss deren Block nicht dauernd gepollt werden.
Metadaten prüfen weiter auf geänderte Provider. Unterstützte Provider
mit vorübergehend fehlenden Samples bleiben normal im Polling.

Bei 19200/8E1 umfasst ein Zeichen 11 Bit. Normalbetrieb mit allen Blöcken
belegt einschließlich zweier 3,5-Zeichen-Pausen je Transaktion etwa
27 % der Leitung; aktiver Tankassistent plus 100-ms-Resultatmonitor etwa
63 %, ohne Retries und zusätzliche Verarbeitungszeit. Größter Block:
28 Register / 61 Antwortbytes, etwa 35 ms Übertragungszeit.
Die Bibliothek übernimmt sämtliche RTU-Framing-/CRC-/Pausenregeln.

- Vollständige Antwort spätestens 250 ms nach Ende der Anfrage.
  Timeout betrifft die gesamte korrekte Antwort, nicht nur das erste Byte.
- Pro Poll höchstens ein Retry nach 50 ms bei transientem Timeout,
  CRC-/Framefehler oder Exception 0x06. Keine Endlosschleife.
  Exceptions 0x01/0x02/0x03/0x04: kein Retry desselben Polls, explizit
  protokollieren und als Blockfehler behandeln.
- Erfolgreicher Poll: passende Slave-Adresse, FC, Wort-/Bytezahl und
  gültiger vollständiger Standard-Modbus-Frame. Keine Teilveröffentlichung.
  Nach maximal zwei erfolglosen Versuchen genau ein fehlgeschlagener Poll.
  Unbekannte Enum-/Qualitätscodes oder ungültige Messzahlen beeinflussen
  die betroffenen Daten, nicht die CRC-korrekte Linkantwort; Fehler melden.
- Jeder Block besitzt einen eigenen Fehlerzähler. Drei aufeinanderfolgende
  fehlgeschlagene Polls → LINK_STALE. Ein vollständig erfolgreicher Poll
  setzt den Zähler zurück und hebt LINK_STALE nur für diesen Block auf.
- Drei transportweit aufeinanderfolgende fehlgeschlagene Polls ohne
  gültige Antwort/Exception → LINK_DOWN. Dann alle Datenpfade LINK_STALE,
  keine neuen Schreibbefehle und statt des normalen Pollplans nur eine
  Offline-Probe alle 1 s. Eine gültige Modbus-Exception belegt erreichbare
  Gegenstelle, nicht einen erfolgreichen Blockpoll.
- Eine erfolgreiche Probe hebt LINK_DOWN auf; vor neuen Befehlen
  Version/BOOT_ID neu prüfen. Die übrigen Blöcke bleiben LINK_STALE,
  bis jeweils ihre eigene vollständige erfolgreiche Antwort vorliegt.
  Beim Start vor dem ersten gültigen Poll sind Daten UNAVAILABLE.
- Eine beantwortete Abfrage macht HALMET-INVALID/UNAVAILABLE/STALE nicht
  VALID. Effektiv aktuelle Zahlen benötigen frischen Link und HALMET-Q=VALID.
  Bei LINK_STALE keine aktuellen Zahlen/Historienpunkte aus dem Cache
  erzeugen. Ausnahme sind ausdrücklich als nicht aktuell markierte
  zuletzt bekannte aktive Alarme; keine Entwarnung durch Linkausfall.
- Empfangszeit gehört zur monotonen DISPLAY-Uhr; HALMET-AGE separat
  übernehmen, nicht von DISPLAY-millis() abziehen oder mit UTC verwechseln.
  Angezeigtes Alter darf seit Empfang weiterlaufen und sättigen, ohne
  sensorische Timeoutregeln oder HALMET-Qualität neu zu erfinden.
- Bedarfsweise Resultatpolls benutzen denselben Link-/Retrymechanismus.
  Nach Linkrückkehr nur identisch zugeordnetes Resultat übernehmen;
  Schreib-Retry nie als neuen fachlichen Befehl senden.

### Tatsächlicher Bedarf und Implementierungsgrenze

Grundlage: DISPLAY `include/app_types.h`, Adapter `src/main.cpp`, MOTOR/
TANKS/HOME/Graphen/Wetter und Kalibrierseiten in `src/ui.cpp`;
HALMET Measurement, RpmController/EngineRpm, DieselTank/FreshwaterTank/
CalibratedTank, N2kReceiver, SeaStateCalculator und AlarmBackend.

Keine numerischen Öldruck-/Motortemperaturregister: aktueller DISPLAY-
Bedarf dafür sind OIL/ENGINE_TEMP-Alarmzustände, nicht Messzahlen.
Der vorhandene atmosphärische Druck darf sie nicht ersetzen.
Abgastemperatur ist als AppModel/Model-Datenfeld definiert, benötigt
aber einen echten numerischen HALMET-Provider. SOG und Lokaloffset sind
tatsächlich benötigte zusätzliche Felder. `heave_m`, `water`, Pitch/Yaw
und `halmet_fw` ohne aktuelle Verbraucher rechtfertigen keine Register.

Historische Integrationsliste des Vertragsstands 07.11.2026; keine aktuelle
Behauptung, dass alle folgenden Implementierungen noch fehlen. Der aktuelle
Stand einschließlich real bestätigtem BME280-Pfad steht in
[`CURRENT_STATE.md`](CURRENT_STATE.md).

- RpmController und Tankobjekte referenzieren; echte ADC-Rohmeasurements
  statt der alten Signal-K-/OLED-Demorechnung anbinden.
- Fehlende SOG-/Tiefenempfänger, passende getrennte Windreferenzen,
  3-s-Böenprovider und numerischen Abgastemperaturprovider auf HALMET
  implementieren, soweit reale Quellen vorhanden sind. Ohne Quelle
  Capabilities korrekt und Messwerte UNAVAILABLE, keine simulierten Realdaten.
- Echtes Alarmbackend einschließlich Qualitäts-/Episoden-/Quittierungs-
  snapshot anbinden; vorhandenes Alarmbeispiel ist kein Produktivbackend.
- Version-2-Befehlsannahme, Boot-/Sitzungsschutz, Ergebniszustand und
  Gesamtsatzpersistenz ergänzen; alte WIP-Vierregister-/GPIO32-Logik nicht
  als fertig deklarieren.
- DISPLAY-Master in REALDATA anschließen; Modbus-Quelle explizit benennen,
  vorhandene AppValue-Qualitäten semantisch übernehmen und getrennte
  Quellalter/Block-Linkzustände erhalten. Alte UART-Timeouts ersetzen,
  nicht als gemeinsamen Vertrag übernehmen.
- In späterer DISPLAY-Integration lokale RPM-Faktor-/Motorstunden- und
  Tank-Kapazitäts-/Kalibrierautorität durch HALMET-Readback ersetzen,
  Alarmcache bei Linkverlust erhalten und FAST-Empfang nicht durch den
  bisherigen ausschließlich sekündlichen Modellpfad verlieren.
  Akzeptierte UI-Geometrie, Farben, Alarm-Wake und visuelle Rollanimation
  erhalten. In dieser Dokumentationsiteration keine dieser Codeänderungen.

Der Vertrag ist vollständig genug für HALMET-Server und DISPLAY-Master.
Dies bedeutet nicht, dass jede physische Datenquelle bereits existiert
oder im selben Schritt hardwarebestätigt werden kann.

## Verfügbare HALMET-Softwaregrundlage

RPM mit Faktor-/Referenzkalibrierung, Motorlauf und persistenten Motorstunden;
Diesel/Frischwasser je 150 l mit gemeinsamer Vierpunkt-Kalibrierlogik und
getrennter Persistenz. Normalisierte N2K-Daten umfassen Position, UTC,
optionalen UTC-Offset, Wind, Außenluftdruck/-temperatur/-feuchte, Roll/Pitch/Yaw
und Heave bei tatsächlichem Empfang. N2K-Details und Tank-PGN 127505 bleiben
HALMET-intern. Erste gültige Quelle je Gruppe ist bis Neustart gebunden,
keine automatische Umschaltung.

Seegang – bestätigter Softwarestand vom 07.11.2026:

- Empfang von PGN 127252 (Heave) und PGN 127257 (Attitude/Roll) ist im realen
  HALMET-NMEA-2000-Empfang implementiert.
- Sensorunabhängiger Seegangskern mit aktueller Einzelwellenhöhe, Hs,
  repräsentativer Periode, Trend, Validität und Datenalter vorhanden.
- 30/30 native Tests bestanden, einschließlich des deterministischen
  20-Minuten-Härtetests und des getrennten deutlichen Abnahmetests.
  Dies sind bereits vorliegende Testergebnisse; dieser Dokumentationsschritt
  führt keine Tests erneut aus.
- Seegangs-/Roll-Modbus-Register im HALMET-Code und der entsprechende
  Modbus-Empfang im DISPLAY sind noch nicht implementiert.
- Reale Precision-9-Daten, Empfangsrate und Hardwarefunktion sind noch nicht
  bestätigt. Ein erfolgreicher Firmware-Build der Seegangsintegration ist
  weiterhin nicht nachgewiesen.

Der derzeit vorgesehene HALMET-interne Datenweg ist B&G Precision-9 →
NMEA 2000 → HALMET-N2K-Empfang → HALMET-Seegangsberechnung →
Modbus RTU → DISPLAY. Das ist keine Sensorabhängigkeit des gemeinsamen
Datenmodells: DISPLAY benötigt weder die Sensoridentität noch PGN-Kenntnisse.

Diese Softwaregrundlage ist noch nicht an vollständige Modbus-Messdatenregister
angebunden. Das vorhandene Alarmbeispiel ist kein echtes, angebundenes
SV-Malé-Alarmbackend.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Tankgeber,
Kalibrierwerte, Klemme W, N2K/Precision-9, direkte Alarmhardware, Buzzer,
beleuchteter Quittiertaster und die RS-485-/Modbus-Verbindung sind noch nicht
verifiziert. Dieser Dokumentationsschritt führt keine Builds oder Tests aus.

## Externe Hardware-TODOs – DRAFT / BLOCKIERT

- PE-Erdung/offen lassen durch Waveshare für die konkrete Installation
  klären. Kein Signal-GND zum DISPLAY, keine TTL-GND-Brücke.
  Separates Hardware-TODO, kein Firmwareblocker.
- Reale W-Pegel/Jumper, D2/D3/D4-Polaritäten und Alarm-Lastverdrahtung
  prüfen; ohne zuverlässige reale Eingänge keine gültige Alarmfreiheit.
- Konkrete VOTRONIC-Farb-/Spannungsdaten, Diesel-Widerstandsbereich und
  reale Kalibrierpunkte bestätigen. Ohne reale Rohprovider keine Aufnahme.
- Tatsächliche N2K-Quellen, Windreferenzen, Tiefengeber und numerischen
  Abgastemperaturgeber feststellen; eine fehlende Quelle ist UNAVAILABLE,
  keine Erlaubnis zur Erfindung eines Sensorwertes.

Diese externen Fragen blockieren nur die jeweiligen realen Messungen/
Hardwareaktionen, nicht die finalen Registerkodierungen und Softwareabläufe.
Es bleiben keine ungeklärten Software-/Sequenz-/Pollingentscheidungen
als DRAFT übrig. Neue Funktionen außerhalb des hier belegten Bedarfs sind
nicht vergeben; Reservelücken sind keine spekulative zweite Registermap.
Beide Repositories behalten getrennte Builds, Tests, Projektstände und
Commits; keine automatische Synchronisation. Keine Firmwareänderung,
kein Build/Test, Commit oder Push durch diesen Vertragsmeilenstein.
