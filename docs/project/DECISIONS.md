# Entscheidungen und offene Festlegungen

## Festgelegt

- HALMET und DISPLAY sind getrennte Firmware-Projekte mit klarer
  Verantwortungsgrenze.
- HALMET ist die Single Source of Truth für direkte und normalisierte
  Sensordaten sowie fachliche Kalibrierung.
- NMEA-2000-Verarbeitung und PGN-Details bleiben HALMET-intern. Vor
  NMEA-2000-Sendefunktionen wird geprüft, ob andere Geräte bereits
  autoritative Werte senden.
- Gemeinsame Schnittstellenentscheidungen werden kontrolliert in
  `DISPLAY_INTERFACE.md` übernommen; Quellcode wird nicht automatisch
  synchronisiert oder zwischen den Projekten kopiert.
- Vorhandene HALMET-/SensESP-Funktionen werden bevorzugt, sofern sie die
  Anforderungen erfüllen.

## Noch offen

- HALMET↔DISPLAY-Protokoll, Nachrichtenformen und Übertragungsverhalten.
- Übertragenes Datenmodell einschließlich Zeitbezug und Quellenkennzeichnung.
- Sensor- und I/O-Auswahl, elektrische Signalaufbereitung und konkrete
  SV-Malé-Pinbelegung.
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
- DISPLAY-Verbindung: GPIO17 TX → DISPLAY RX, GPIO16 RX ← DISPLAY TX,
  direkte TTL-UART mit gemeinsamer GND. DISPLAY separat über vorhandenen
  12→5-V-Wandler; kein zusätzlicher UART-Isolator. Noch keine Implementierung
  oder Protokollfestlegung.
- **SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Sensoren,
  Kalibrierwerte, N2K/Precision-9, Alarmhardware/Buzzer/Taster und UART
  bleiben ungeprüft; Sea-State/Wellenberechnung bleibt unimplementiert.
