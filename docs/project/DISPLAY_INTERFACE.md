# HALMET↔DISPLAY: gemeinsame Systemgrenze

> Dieses Dokument ist ausdrücklich keine Protokollspezifikation. Es legt weder
> Nachrichtenformat, übertragenes Datenmodell oder Zeitverhalten fest.
> Die unten genannte elektrische UART-Verbindung ist eine Festlegung für später,
> keine bereits implementierte Kommunikation.

## Verantwortung

- HALMET besitzt direkte Sensorik, NMEA-2000-Verarbeitung, Hardware-I/O,
  Datenqualität und fachliche Kalibrierung. HALMET bleibt die autoritative
  Quelle für Sensor- und Kalibrierdaten.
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

**DISPLAY → HALMET:** Alarmquittierung, Bedienung eines Kalibrierprozesses und
Übermittlung von Kalibrierwerten; später gegebenenfalls weitere ausdrücklich
definierte Steuer- oder Konfigurationsbefehle. HALMET validiert und verwaltet
fachliche Kalibrierwerte.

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

## Festgelegte physische Verbindung

- HALMET GPIO17 TX → DISPLAY RX.
- HALMET GPIO16 RX ← DISPLAY TX.
- Direkte TTL-UART-Verbindung mit gemeinsamer GND.
- DISPLAY separat über den vorhandenen 12→5-V-Wandler versorgt.
- Kein zusätzlicher UART-Isolator vorgesehen.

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

UART-Implementierung, Protokoll, Nachrichtenformen,
Frequenzen, Zeitstempelregeln, Identitäten und Fehlerbehandlung sind nicht
festgelegt. Vor einer Festlegung sind vorhandene Hardware und Anforderungen
beider Projekte zu prüfen.
