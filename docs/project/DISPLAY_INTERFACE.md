# HALMET↔DISPLAY: gemeinsame Systemgrenze

> Dieses Dokument ist ausdrücklich keine Protokollspezifikation. Es legt weder
> Nachrichtenformat, übertragenes Datenmodell oder Zeitverhalten fest.
> Die physische UART-Verbindung ist seit 25.10.2026 verbindlich festgelegt,
> aber keine bereits implementierte oder hardwareverifizierte Kommunikation.

## Verantwortung

- HALMET besitzt direkte Sensorik, NMEA-2000-Verarbeitung, Hardware-I/O,
  Datenqualität und fachliche Kalibrierung. HALMET bleibt die autoritative
  Single Source of Truth für Sensorik, Kalibrierung, Validität und Alarmzustände.
- DISPLAY besitzt Darstellung, Graphen, Historie, Wetterinterpretation und
  Benutzerinteraktion. Es bedient einen Kalibrierprozess, führt aber keine
  konkurrierende autoritative Kalibrierung aus.
- HALMET-Implementierungsdetails bleiben in HALMET; DISPLAY-Details bleiben im
  DISPLAY-Projekt. Nur gemeinsame Grenzentscheidungen werden hier kontrolliert
  festgehalten.

## Benötigte Informationsrichtungen

**HALMET → DISPLAY:** normalisierte Sensordaten und Zustände. Bekannte
Datenkategorien sind Motorwerte und Alarme, RPM, Tankfüllstände, Druck,
Außentemperatur und Luftfeuchtigkeit sowie – sofern aus dem NMEA-2000-Netz
verfügbar – Position, UTC, Wind, meteorologische und Bewegungsdaten.

**DISPLAY → HALMET:** Alarmquittierungsanforderungen, Kalibrierbefehle und
Kalibrierwerte; später weitere ausdrücklich definierte Steuerbefehle.
HALMET validiert und verwaltet
fachliche Kalibrierwerte.

Der Datenweg ist Sensoren + NMEA 2000 → HALMET → UART → DISPLAY;
die Rückrichtung ist DISPLAY → UART → HALMET. NMEA 2000 bleibt am HALMET.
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
INVALID, UNAVAILABLE und STALE sowie monotonem Datenalter. Das konkrete
Übertragungsmodell bleibt offen.

## Festgelegte physische Verbindung – verbindlich seit 25.10.2026

- Boardabstand ca. 1 m.
- Direkte bidirektionale 3,3-V-TTL-UART-Verbindung.
- Kein RS-485 im aktuellen Aufbau; RS-485 nur als Fallback, falls reale
  EMV-/Störprobleme auftreten.
- Keine zusätzliche galvanische Trennung.

| HALMET | Richtung | DISPLAY |
|--------|----------|---------|
| GPIO17 / TX | → | UART RX / GPIO44 |
| GPIO16 / RX | ← | UART TX / GPIO43 |
| GND | ↔ | GND |

- TX und RX sind gekreuzt; gemeinsame Signalmasse GND ist erforderlich.
- Keine 3,3-V-Versorgung und keine 5-V-Versorgung zwischen den Boards.
  HALMET versorgt DISPLAY nicht.
- DISPLAY besitzt eine eigene Versorgung über den vorhandenen 12-V→5-V-Wandler.
  HALMET besitzt eine eigene Versorgung.
- UART-Signalpegel ausschließlich 3,3 V.
- UART: 115200 Baud, 8 Datenbits, keine Parität, 1 Stoppbit (8N1),
  kein Hardware-Flow-Control.

## Verfügbare HALMET-Softwaregrundlage

RPM mit Faktor-/Referenzkalibrierung, Motorlauf und persistenten Motorstunden;
Diesel/Frischwasser je 150 l mit gemeinsamer Vierpunkt-Kalibrierlogik und
getrennter Persistenz. Normalisierte N2K-Daten umfassen Position, UTC,
optionalen UTC-Offset, Wind, Außenluftdruck/-temperatur/-feuchte, Roll/Pitch/Yaw
und Heave bei tatsächlichem Empfang. N2K-Details und Tank-PGN 127505 bleiben
HALMET-intern. Erste gültige Quelle je Gruppe ist bis Neustart gebunden,
keine automatische Umschaltung. Noch keine Sea-State-/Wellenberechnung.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Tankgeber,
Kalibrierwerte, Klemme W, N2K/Precision-9, direkte Alarmhardware, Buzzer,
beleuchteter Quittiertaster und UART sind noch nicht verifiziert.

## Offen

Die UART-Implementierung fehlt weiterhin. Der konkrete Nachrichten-/Framevertrag
wird als nächster gemeinsamer Schnittstellenvertrag separat definiert.
Nachrichtenformen, Sendefrequenzen, Zeitstempelregeln, Identitäten und
Fehlerbehandlung sind noch nicht festgelegt. Die oben genannten physischen
Parameter einschließlich UART-Einstellungen sind dagegen verbindlich.
