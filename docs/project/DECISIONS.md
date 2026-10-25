# Entscheidungen und offene Festlegungen

## Festgelegt

- HALMET und DISPLAY sind getrennte Firmware-Projekte mit klarer
  Verantwortungsgrenze.
- HALMET ist die Single Source of Truth für direkte und normalisierte
  Sensorik, Kalibrierung, Validität und Alarmzustände.
- NMEA-2000-Verarbeitung und PGN-Details bleiben HALMET-intern. Vor
  NMEA-2000-Sendefunktionen wird geprüft, ob andere Geräte bereits
  autoritative Werte senden.
- Gemeinsame Schnittstellenentscheidungen werden kontrolliert in
  `DISPLAY_INTERFACE.md` übernommen; Quellcode wird nicht automatisch
  synchronisiert oder zwischen den Projekten kopiert.
- Vorhandene HALMET-/SensESP-Funktionen werden bevorzugt, sofern sie die
  Anforderungen erfüllen.
- Physischer HALMET↔DISPLAY-Vertrag vom 25.10.2026:
  ca. 1 m, direkte bidirektionale 3,3-V-TTL-UART-Verbindung,
  115200 Baud / 8N1, kein Hardware-Flow-Control.
  HALMET GPIO17 / TX → DISPLAY UART RX / GPIO44,
  HALMET GPIO16 / RX ← DISPLAY UART TX / GPIO43,
  HALMET GND ↔ DISPLAY GND; TX/RX gekreuzt.
  Kein RS-485 im aktuellen Aufbau, keine zusätzliche galvanische Trennung;
  RS-485 nur Fallback bei realen EMV-/Störproblemen.
  Keine 3,3-V- oder 5-V-Versorgung zwischen den Boards; HALMET versorgt
  DISPLAY nicht. Beide haben eigene Versorgung, DISPLAY über den vorhandenen
  12-V→5-V-Wandler. UART-Signalpegel ausschließlich 3,3 V.
- Sensoren + NMEA 2000 → HALMET → UART → DISPLAY;
  DISPLAY → UART → HALMET für Alarmquittierungsanforderungen,
  Kalibrierbefehle und Kalibrierwerte, später weitere ausdrücklich definierte
  Steuerbefehle. NMEA 2000 bleibt am HALMET; keine zusätzliche direkte
  NMEA-2000-Verbindung zum DISPLAY.
  Vollständiger Vertrag: [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md).

## Noch offen

- Konkreter HALMET↔DISPLAY-Nachrichten-/Framevertrag als nächster separat zu
  definierender gemeinsamer Schnittstellenvertrag; Nachrichtenformen und
  Übertragungsverhalten oberhalb der festgelegten UART-Parameter.
- Übertragenes Datenmodell einschließlich Zeitbezug und Quellenkennzeichnung.
- Sensor- und I/O-Auswahl, elektrische Signalaufbereitung und konkrete
  SV-Malé-Pinbelegung außerhalb der festgelegten HALMET↔DISPLAY-Verbindung.
- Konkrete Sensorik für Druck, Außentemperatur und Luftfeuchtigkeit.

Diese offenen Punkte werden nicht durch Annahmen oder Beispielwerte ersetzt.

## Software-Meilenstein 18.10.2026

- `Measurement<T>` mit VALID/INVALID/UNAVAILABLE/STALE und monotonem Datenalter;
  echte Nullwerte gültig, fehlende Werte nicht durch Null ersetzen.
- PCNT/Frequency bleibt RPM-Basis; reguläre Nullimpulse sind gültige 0 RPM.
  Persistenter direkter Faktor oder Referenz-RPM-Kalibrierung; Motorlauf bei
  gültigen RPM > 0. Motorstunden nur bei gültig erkanntem Lauf, Sicherung
  regelmäßig alle 60 s über bestehende SensESP-Persistenz.
- Beide Tanks haben 150 l Vorgabekapazität und nutzen dieselbe minimale
  Vierpunkt-Kalibrierlogik: C/C−40/C−80/0, streng monotone Rohwerte in beiden
  Richtungen. CurveInterpolator plus Begrenzung, getrennte Persistenz.
- HALMET ist für die direkten Tanks autoritative N2K-Quelle:
  PGN 127505 Diesel Instance 0/Fuel/150 l, Frischwasser Instance 1/Fresh Water/
  150 l. Nur kalibrierte, VALID/endliche Werte senden, einschließlich 0 %.
- Empfang für Position, UTC/optionalen Offset, Wind, passende Außenumwelt,
  Roll/Pitch/Yaw; Heave nur bei tatsächlichem Empfang. Erste gültige Quelle
  je Gruppe bis Neustart fest; keine automatische Quellenumschaltung,
  keine konkurrierenden Motion-Sender, keine Seegangsberechnung.
- Die damalige physische DISPLAY-Festlegung ist durch den verbindlichen
  Vertrag vom 25.10.2026 oben präzisiert. Weiterhin keine Implementierung
  oder Nachrichten-/Framefestlegung.
- **SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Sensoren,
  Kalibrierwerte, N2K/Precision-9, Alarmhardware/Buzzer/Taster und UART
  bleiben ungeprüft; Sea-State/Wellenberechnung bleibt unimplementiert.
