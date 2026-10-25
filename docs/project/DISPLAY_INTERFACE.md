# HALMET↔DISPLAY: führender gemeinsamer Modbus-Schnittstellenvertrag

Stand: 25.10.2026. Diese bereits vorhandene Datei ist die **einzige führende
Source of Truth** für die gemeinsame Schnittstelle beider eigenständiger
Repositories. DISPLAY verweist auf genau diese Datei; keine zweite vollständige
Registertabelle oder unabhängig gepflegte Definitionen im DISPLAY.

Verbindliche Transport-/Hardwareentscheidungen und der Registerentwurf sind
unten getrennt. **Registermap: STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH.**
Die Übernahme des vorhandenen HALMET-Codeentwurfs ist keine Registerfreigabe,
Firmwareänderung, Build-/Testbestätigung oder Hardwareabnahme.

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

**HALMET → DISPLAY:** ausschließlich normalisierte Daten und Zustände, die
angezeigt, gespeichert oder für Berechnungen benötigt werden. Keine rohen
N2K-Telegramme. Bekannte
Datenkategorien sind Motorwerte und Alarme, RPM, Tankfüllstände, Druck,
Außentemperatur und Luftfeuchtigkeit sowie – sofern aus dem NMEA-2000-Netz
verfügbar – Position, UTC, Wind, meteorologische und Bewegungsdaten.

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
INVALID, UNAVAILABLE und STALE sowie monotonem Datenalter. Das konkrete
Übertragungsmodell bleibt offen.

## Verbindlicher Transport – 25.10.2026

- Modbus RTU über 2-Draht-RS-485.
- DISPLAY = Modbus-Master/Client.
- HALMET = Modbus-Slave/Server, Adresse 1.
- 19200 Baud, 8 Datenbits, gerade Parität, 1 Stoppbit (8E1).
- Keine Broadcast-Befehle; insbesondere keine Quittierung per Broadcast.
- Ausschließlich Modbus-Standardfunktionen und eine gepflegte Modbus-Bibliothek.
  Keine eigene Frame-, CRC-, ACK- oder Transportstruktur. Befehlsergebnisse in
  Registern sind Anwendungszustände, kein zusätzlicher ACK-Transport.
- HALMET-WIP verwendet Espressif esp-modbus 1.0.18. Das ist eine
  Bestandsangabe, keine neue Bibliotheks- oder Wartbarkeitsfreigabe.

Die frühere direkte TTL-UART-Verbindung, DISPLAY GPIO43/GPIO44,
115200 Baud / 8N1 und RS-485 nur als Fallback sind **ausdrücklich überholt**.

### DISPLAY-Hardware – bestätigt

- Waveshare ESP32-S3-Touch-LCD-7B: integrierten RS-485-Port verwenden.
- ESP32-S3 GPIO16 = RS-485 UART TX.
- ESP32-S3 GPIO15 = RS-485 UART RX.
- Richtungsumschaltung erfolgt hardwareseitig automatisch.
- Vorhandene 120-Ohm-Terminierung ist schaltbar.

Diese Bestätigung ist keine Abnahme einer vollständigen HALMET↔DISPLAY-
Kommunikation und gibt keine ungeprüfte Terminierungseinstellung vor.

### HALMET-Hardware – noch nicht freigegeben

- Externer 3,3-V-RS-485-Transceiver erforderlich.
- UART-TX GPIO17, UART-RX GPIO16 und DE/RE GPIO32 sind derzeit ausschließlich
  Implementierungsentwurf im HALMET-WIP.
- Diese Pins sind weder gegen die vollständige Boardbelegung noch auf Hardware
  freigegeben. Bis zur gezielten Pinprüfung keine verbindliche Freigabe behaupten.
- Transceiverauswahl und endgültiger Anschlussplan sind noch offen.

Beide Boards behalten ihre eigene Versorgung: keine 3,3-V- oder 5-V-
Versorgungsleitung zwischen den Boards; HALMET versorgt DISPLAY nicht.
DISPLAY bleibt am vorhandenen 12-V→5-V-Wandler.

## Registermap

**STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH**

Bestandsaufnahme des vorhandenen HALMET-Entwurfs in
[`display_modbus_state.h`](../../src/display_modbus_state.h) und
[`display_modbus.cpp`](../../src/display_modbus.cpp). Keine unabhängige
Neuentwicklung und keine Freigabe zur Implementierung im DISPLAY.

### Adressierung und Zugriff

- Alle Adressen sind **0-basierte Modbus-Protokolladressen**, keine
  3xxxx-/4xxxx-Referenznummern.
- FC03 (0x03): Holding Registers lesen.
- FC04 (0x04): Input Registers lesen.
- FC16 (0x10): atomarer Vierregister-Befehl; nur ein vollständiger Schreibzugriff
  ab 0x1000 mit genau vier Registern ist vorgesehen.
- 16-Bit-Register werden in Modbus-Bytefolge übertragen. Bei 32-Bit-Werten
  steht das **High-Word zuerst**, danach das Low-Word.
- Die folgenden Zahlenfelder verwenden im aktuellen Entwurf vorzeichenlose
  16-/32-Bit-Ganzzahlen; Bitmasken und Enumwerte sind entsprechend kodiert.
- Nicht aufgeführte Adressen sind nicht definiert; der aktuelle Entwurf lehnt
  Zugriffe über Bereichslücken und Teil-Schreibzugriffe auf Befehle ab.

### Input Registers – FC04

| Adresse | Wortbreite | Aktueller HALMET-Entwurf / Bedeutung |
|---|---|---|
| 0x0000 | 16 Bit | Festwert 1; endgültige Bedeutung offen |
| 0x0001 | 16 Bit | Festwert 1; endgültige Bedeutung offen |
| 0x0002 | 16 Bit | Statusbitmaske gemäß aktuellem Code, siehe unten; endgültige Bedeutung offen |
| 0x0003 | 16 Bit | Festwert 0; endgültige Bedeutung offen, kein bestätigter Bootzähler |
| 0x0070–0x0071 | 32 Bit | Aktive Alarmmaske, High/Low |
| 0x0072–0x0073 | 32 Bit | Von HALMET quittierte Alarmmaske, High/Low |
| 0x0074 | 16 Bit | Alarmgeneration; Überlauf-/Neustartregel offen |
| 0x0075 | 16 Bit | Alarmstatusbitmaske, siehe unten |
| 0x0090 | 16 Bit | Zuletzt verarbeitete Befehlssequenz |
| 0x0091 | 16 Bit | Befehlsergebnis, siehe unten |
| 0x0092 | 16 Bit | HALMET-Kommunikationszustand, siehe unten; kein DISPLAY-Linkmonitor |
| 0x0093–0x0094 | 32 Bit | Sekunden seit Initialisierung des Modbus-Zustands, High/Low; im Code modulo 2^32, keine UTC |

0x0002 bildet aktuell ab: Bit 0 Zustand initialisiert; Bit 3 Backend vorhanden;
Bit 4 initialisiert und nicht Fault; Bit 15 Fault. Die übrigen Bits werden
aktuell nicht gesetzt. Das ist eine Beschreibung des WIP, **keine endgültige
Semantik oder Capability-Freigabe** für 0x0000–0x0003.

0x0075 bildet aktuell ab: Bit 0 Backend vorhanden; Bit 1 mindestens ein Alarm
aktiv; Bit 2 mindestens ein aktiver Alarm nicht quittiert; Bit 3 Horn aktiv;
Bit 4 Backend meldet Quittierungsunterstützung. Übrige Bits aktuell 0.
Ohne Backend sind Alarmmasken, Generation und Alarmstatus aktuell 0:
**Das behauptet keinen gültigen alarmfreien Zustand.** Backendverfügbarkeit
muss separat berücksichtigt werden.

Kommunikationszustand 0x0092: `INITIALIZING = 0`, `READY = 1`,
`DEGRADED = 2`, `FAULT = 3`. Der Entwurf setzt nach Initialisierung ohne
Backend `DEGRADED`. Diese Zustände ersetzen keine Messwertvalidität und
belegen nicht, dass DISPLAY erreichbar ist.

### Holding Registers – FC03 / FC16

| Adresse | Wortbreite | Aktueller Befehlsblock |
|---|---|---|
| 0x1000 | 16 Bit | Sequenznummer |
| 0x1001 | 16 Bit | command_code |
| 0x1002–0x1003 | 32 Bit | Argument / Alarmmaske, High/Low |

`ALARM_ACK`: **command_code = 1**, Argument = anzufordernde Alarmmaske.
Code 0 mit Argument 0 ergibt im Entwurf IDLE; weitere Befehle sind nicht
gemeinsam definiert. Kalibrierbefehle werden hier nicht erfunden.

### Alarmbits – gemeinsamer Entwurf

Die Zuordnung entspricht der vorhandenen DISPLAY-Alarmreihenfolge; HALMET
begrenzt den Entwurf auf Maske 0x0000001F. Reale Eingangszuordnung ist damit
nicht definiert.

| Bit | Name |
|---|---|
| 0 | FIRE |
| 1 | OIL |
| 2 | EXHAUST |
| 3 | ENGINE_TEMP |
| 4 | BILGE |

Befehlsergebnisse 0x0091 im vorhandenen Entwurf:
`IDLE = 0`, `OK = 1`, `INVALID_COMMAND = 2`, `INVALID_ARGUMENT = 3`,
`NOT_ACTIVE = 4`, `REJECTED = 5`, `INTERNAL_ERROR = 6`.

**Sicherheitsanforderung: Ohne echtes HALMET-Alarmbackend darf ALARM_ACK
ausschließlich REJECTED liefern. Keine erfolgreiche Quittierung simulieren.**
Eine Modbus-Schreibantwort bestätigt nicht die fachlich erfolgreiche
Quittierung. DISPLAY darf Alarmmasken nicht lokal ändern oder aus einem
erfolgreichen FC16 automatisch eine Quittierung ableiten.

Der aktuelle Code prüft Befehl und Argument vor dem Backendzugriff; ungültige
Argumente können daher INVALID_ARGUMENT liefern. Für gültige ALARM_ACK-
Anforderungen ohne Backend liefert er REJECTED. Die Abgrenzung von
Validierungsfehlern zur obigen ausschließlichen REJECTED-Anforderung ist vor
Registerfreigabe gemeinsam zu klären; hier wird keine Firmware angepasst.

### Sequenzen – aktueller Entwurf, nicht freigegeben

Der Code merkt sich je 16-Bit-Sequenz ein Ergebnis bis zum HALMET-Neustart.
Wiederholte Sequenzen liefern dieses Ergebnis auch bei anderem Befehlsinhalt,
ohne erneute Backendaktion. Wiederverwendung nach 65.536 Sequenzen,
DISPLAY-Neustart und HALMET-Neustart sind nicht gemeinsam geregelt.
Dieses Verhalten wird dokumentiert, nicht als endgültiger Vertrag freigegeben.

## Verfügbare HALMET-Softwaregrundlage

RPM mit Faktor-/Referenzkalibrierung, Motorlauf und persistenten Motorstunden;
Diesel/Frischwasser je 150 l mit gemeinsamer Vierpunkt-Kalibrierlogik und
getrennter Persistenz. Normalisierte N2K-Daten umfassen Position, UTC,
optionalen UTC-Offset, Wind, Außenluftdruck/-temperatur/-feuchte, Roll/Pitch/Yaw
und Heave bei tatsächlichem Empfang. N2K-Details und Tank-PGN 127505 bleiben
HALMET-intern. Erste gültige Quelle je Gruppe ist bis Neustart gebunden,
keine automatische Umschaltung. Noch keine Sea-State-/Wellenberechnung.

Diese Softwaregrundlage ist noch nicht an vollständige Modbus-Messdatenregister
angebunden. Das vorhandene Alarmbeispiel ist kein echtes, angebundenes
SV-Malé-Alarmbackend.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Tankgeber,
Kalibrierwerte, Klemme W, N2K/Precision-9, direkte Alarmhardware, Buzzer,
beleuchteter Quittiertaster und die RS-485-/Modbus-Verbindung sind noch nicht
verifiziert. Dieser Dokumentationsschritt führt keine Builds oder Tests aus.

## Offen

- Endgültige Bedeutung von 0x0000–0x0003.
- Sequenznummern-Lebenszyklus, Wiederverwendung und Überlauf.
- Neustartverhalten beider Geräte und eindeutige Ergebniszuordnung.
- Datenalter, Zeitbasis, Quellenbezug und Validitätskodierung.
- Pollingintervalle und Timeouts; keine Werte aus bestehenden lokalen
  Timeoutkonstanten als gemeinsamen Vertrag übernehmen.
- Vollständige Messdatenregister mit Datentypen, Einheiten, Skalierungen,
  Vorzeichen und Zuordnung zu DISPLAY-Modellfeldern.
- Verhalten der DISPLAY-Alarmanzeige bei Kommunikationsausfall: Dokumente
  verlangen Erhalt angezeigter Alarme, der bestehende Adapter setzt bei
  ungültigem/veraltetem Alarmstatus die UI-Masken auf 0. Keine stillschweigende
  Auflösung oder Firmwareänderung in dieser Dokumentationsiteration.
- Endgültige Freigabe der HALMET-Pins nach vollständiger Board-Pinprüfung.
- Abgrenzung von ALARM_ACK-Validierungsfehlern und REJECTED ohne Backend.

Bis zur gemeinsamen Freigabe bleiben diese Punkte offen und die gesamte
Registermap DRAFT. Beide Repositories behalten getrennte Builds, Tests,
Projektstände und Commits; keine automatische Synchronisation.
