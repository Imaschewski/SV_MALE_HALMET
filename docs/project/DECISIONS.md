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
  [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md) als einzigen führenden
  Modbus-Schnittstellenvertrag übernommen; DISPLAY verweist auf dieselbe Datei,
  ohne zweite Registertabelle. Quellcode wird nicht automatisch
  synchronisiert oder zwischen den Projekten kopiert.
- Vorhandene HALMET-/SensESP-Funktionen werden bevorzugt, sofern sie die
  Anforderungen erfüllen.
- HALMET↔DISPLAY-Transportentscheidung vom 25.10.2026:
  Modbus RTU über 2-Draht-RS-485, DISPLAY Master/Client, HALMET Slave/Server 1,
  19200 Baud, 8 Datenbits, gerade Parität, 1 Stoppbit (8E1).
  Keine Broadcast-Befehle, keine eigene Frame-/CRC-/ACK-Struktur; nur
  Modbus-Standardfunktionen und eine gepflegte Modbus-Bibliothek.
- Bestätigt: Waveshare-7B-RS-485-Port, GPIO16 TX / GPIO15 RX,
  automatische hardwareseitige Richtung, schaltbare 120-Ohm-Terminierung.
- HALMET: externer 3,3-V-RS-485-Transceiver erforderlich.
  TX GPIO17 / RX GPIO16 / DE/RE GPIO32 sind nicht freigegebener
  Implementierungsentwurf; vollständige Boardbelegung und Hardware prüfen.
- Die direkte TTL-Verbindung, DISPLAY GPIO43/GPIO44 und 115200/8N1 sind
  ausdrücklich überholt; RS-485 ist kein bloßer Fallback mehr.
  Getrennte Versorgung bleibt: keine 3,3-V-/5-V-Versorgungsleitung zwischen
  den Boards, HALMET versorgt DISPLAY nicht.
- Sensoren + NMEA 2000 → HALMET → Modbus RTU / RS-485 → DISPLAY;
  DISPLAY → Modbus RTU / RS-485 → HALMET für Alarmquittierungsanforderungen,
  Kalibrierbefehle und Kalibrierwerte, später weitere ausdrücklich definierte
  Steuerbefehle. NMEA 2000 bleibt am HALMET; nur normalisierte Daten für
  Anzeige, Speicherung oder Berechnungen, keine rohen N2K-Telegramme.
  Vollständiger Vertrag: [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md).

## Noch offen / DRAFT

- Registermap ausschließlich im führenden Vertrag:
  **STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH**.
- Endgültige Bedeutung von 0x0000–0x0003, Sequenz-Lebenszyklus und Überlauf,
  Neustartverhalten beider Geräte, Datenalter/Validitätskodierung,
  Pollingintervalle/Timeouts und vollständige Messdatenregister.
- Verhalten der DISPLAY-Alarmanzeige bei Kommunikationsausfall.
- Endgültige Freigabe der HALMET-TX/RX-/DE-RE-Pins.
- Übertragenes Datenmodell einschließlich Zeitbezug und Quellenkennzeichnung.
- Sensor- und I/O-Auswahl, elektrische Signalaufbereitung und konkrete
  SV-Malé-Pinbelegung; HALMET-Schnittstellenpins sind ebenfalls noch Entwurf.
- Konkrete Sensorik für Druck, Außentemperatur und Luftfeuchtigkeit.

Diese offenen Punkte werden nicht durch Annahmen oder Beispielwerte ersetzt.
Ohne echtes HALMET-Alarmbackend darf ALARM_ACK ausschließlich REJECTED liefern;
keine erfolgreiche Quittierung simulieren. Die Dokumentationskonsolidierung
ändert keine Firmware, Bibliothek oder Fachlogik und ist keine Hardwarefreigabe.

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
- Die damalige physische DISPLAY-Festlegung ist durch Modbus RTU / RS-485
  oben ersetzt. Uncommittierte Implementierung ist Entwurf, keine Freigabe;
  eigene Nachrichten-/Frameformate sind nicht vorgesehen.
- **SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Reale Sensoren,
  Kalibrierwerte, N2K/Precision-9, Alarmhardware/Buzzer/Taster und UART
  bleiben ungeprüft; Sea-State/Wellenberechnung bleibt unimplementiert.
