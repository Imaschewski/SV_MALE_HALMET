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
  automatische hardwareseitige Richtung, J7 Pin 1 A / Pin 2 B,
  ausschließlich A/B; RS485-120-Ohm-Terminierung EIN.
- HALMET Revision 1.0.1: J201 Pin 5 GPIO17 TX → Waveshare RXD,
  J201 Pin 7 GPIO16 RX ← Waveshare TXD, J201 Pin 1 3V3 → VCC,
  J201 Pin 3 GND → TTL-GND. Festgelegt: Waveshare TTL TO RS485 (C),
  galvanisch isoliert, Half-Duplex, automatische Richtungsumschaltung.
  GPIO32 entfällt, keine externe DE/RE-Leitung.
- Modul A+ → DISPLAY A, B- → DISPLAY B; keine dritte Signalader.
  PE → DISPLAY-Signal-GND ist überholt. PE niemals mit HALMET-TTL-GND
  verbinden; separate Herstellerklärung blockiert Firmware nicht.
  Beide Busenden 120 Ohm EIN, keine weiteren RS485-Abschlusswiderstände.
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
- SV-Malé, korrigierter Hardwarestand 13.11.2026: Tatsächlich geliefertes
  HALJIA PC817-4-Kanal-Modul als HY-M154/BUCCK-817-4-Typ identifiziert;
  ersetzt die frühere DFR0913-/PNP-ACTIVE-HIGH-/Pull-down-Festlegung.
  CH1 Rauchmelder: V1 → GPIO34; CH2 Bilge: V2 → GPIO35;
  CH3 Alarm-Quittiertaster: V3 → GPIO39; jeweiliges Ausgangs-G → HALMET-GND.
  CH4 Reserve, nicht beschalten und keine Funktion zuweisen.
  Gelbe Jumper CH1–CH3 für galvanische Trennung entfernt; 12-V-Minus der
  Eingangsseite NICHT mit HALMET-GND verbinden. Eingänge IN1/G bis IN4/G,
  Open-Collector-Ausgänge V1/G bis V4/G. Je externer 10-kOhm-PULL-UP
  zwischen GPIO34/35/39 und HALMET 3V3: inaktiv HIGH, aktiv LOW.
  Bilge: +12 V → Bilgenkontakt → IN2, G neben IN2 → 12-V-Minus;
  Quittiertaster: +12 V → Taster → IN3, G neben IN3 → 12-V-Minus.
  Kontakt offen → HIGH; geschlossen / +12 V am Eingang → LOW.
  Rauchmelder selbst bleibt vorerst unbeschaltet und ungetestet.
  ACTIVE-LOW-Auswertung ist implementiert: LOW = FIRE / BILGE aktiv
  beziehungsweise Quittiertaster gedrückt. Bilge / GPIO35 und
  Quittiertaster / GPIO39/VN sind real hardwareverifiziert;
  Rauch / GPIO34 bleibt NICHT hardwareverifiziert.

## Clean Freeze 21.11.2026 – bestätigter Produktivstand

- Modbus RTU / RS-485, HALMET-Erkennung und getrennte Firmwareanzeigen
  DISPLAY/HALMET v1.0.0 sind real bestätigt; Transportparameter bleiben
  DISPLAY Master/Client, HALMET Slave/Server 1, 19200 Baud, 8E1.
- BME280 lokal an GPIO21/22, I2C `0x77`: Temperatur, Feuchte und Druck
  real über HALMET → Modbus → DISPLAY; zusätzliche Ausgabe auf NMEA 2000.
  Keine konkurrierende N2K-Quelle für die lokalen Umweltwerte.
- Verbindliche Ausgangsstufe: GPIO13 → FR120N → 12-V-Tasterbeleuchtung,
  GPIO14 → FR120N → 12-V-Summer. Real hardwareverifiziert:
  3,3-V-Ansteuerung, HIGH = EIN, LOW = AUS, Low-Side.
  YYNMOS-4 und zweites PC817-Board als Lasttreiber sind verworfen.
- Mehrfachalarmbackend vorhanden. Aktive Alarmzustände bleiben nach
  Hornquittierung bestehen und sichtbar; ACK beendet keinen Alarm.
  Neue Alarme nach ACK sind unquittiert; Mehrfachalarm bleibt erhalten.
  Bilge, physischer Quittiertaster, Beleuchtung und Summer sind real
  bestätigt. Rauch und weitere simulativ geprüfte Alarmwege sind
  ausdrücklich NICHT real hardwareverifiziert.
- DISPLAY AUTO-Off/HOME/Wake real bestätigt: 3 Minuten, vollständig AUS,
  zuvor HOME mit eingeklappter linker Leiste, Wake-Touch ohne UI-Aktion.
  WLAN und Bluetooth/BLE werden dort nicht gestartet.
- DISPLAY-Schwarzbild bleibt OFFEN / SICHERHEITSKRITISCH /
  NOCH NICHT URSÄCHLICH GEKLÄRT. Temporäre Diagnose ist kein Produktivstand.
  HALMET-GPIO33-20-Hz-Prüfstand bleibt ebenfalls uncommittet.
- Bestehende korrekte Versorgung, A/B-Verbindung, Terminierung und
  PE-Herstellerklärungs-TODO bleiben unverändert. Keine neue Pinbelegung.
  Keine neuen Codeänderungen, Builds, Tests, Uploads, Flashs oder Pushes.

## Hardware-Meilenstein 11.11.2026 – REAL HARDWARE VERIFIED

- Die aktuelle `halmet_espidf`-Firmware wurde erfolgreich geflasht.
  BME280 → HALMET → Modbus RTU / RS-485 → DISPLAY ist für Luftdruck,
  Temperatur und relative Luftfeuchtigkeit real bestätigt.
- Ausschließlich der lokale Adafruit BME280 auf I2C `0x77` speist die
  bestehenden Umweltregister. Kein NMEA-2000-Fallback und kein
  Überschreiben durch N2K; ohne gültigen lokalen Wert UNAVAILABLE gemäß Vertrag.
- DISPLAY-Linkindikator real bestätigt: RS-485 verbunden → HALMET-Symbol grün,
  getrennt → grau.
- HALMET benötigt bewusst keine Netzwerkdienste: WLAN-STA/AP, Bluetooth/BLE,
  Signal K, mDNS und HTTP werden nicht gestartet. Keine periodische
  Signal-K-Suche oder Verbindungsversuche. NMEA 2000, lokale Sensoren/I/O,
  Modbus RTU und USB/Serial bleiben erhalten.
- Keine pauschale Hardwarefreigabe anderer Sensoren, N2K-Quellen, Kalibrierung
  oder Persistenz. Details und Prüfanker: [`CURRENT_STATE.md`](CURRENT_STATE.md).

## Gesamtvertrag 07.11.2026 – FINAL / IMPLEMENTIERUNGSVERBINDLICH

- Einziger Registervertrag weiterhin [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md),
  Version 2.0. Keine zweite Registertabelle in diesem Dokument oder DISPLAY.
- Final: Metadaten/N2K-Aktivität, Position/SOG, UTC/Offset, RPM/Motorlauf,
  Stunden/Abgastemperatur, Diesel/Frischwasser einschließlich Kapazität,
  Alarmsnapshot/ACK, Wind/Böe, Außenumwelt, Tiefe, Diagnose, Seegang/Roll
  und RPM-/Stunden-/Tankkalibrierkommunikation.
- Bestehende Adressen bleiben erhalten; Seegang/Roll 0x00A0–0x00AD
  einschließlich Skalierung, Qualität, Trend, Status, Alter und Vorzeichen
  unverändert. Diagnose-Uptime 0x0093–0x0094 bleibt uint32 Sekunden
  seit Modbus-Zustandsinitialisierung, High/Low, modulo 2^32.
- 0-basierte Adressen, High-Byte zuerst, 32 Bit High-Word zuerst,
  signed Zweierkomplement; uint64 wortweise höchstwertig zuerst.
  Physikalische Ganzzahlen explizit skaliert; native float32 nur für
  RPM-Faktor/Tank-Rohwerte. Never-valid-Muster und Quellenalter im Vertrag.
- Q: VALID/INVALID/UNAVAILABLE/STALE. Zahlenwerte allein sind kein
  Qualitätsnachweis; erfolgreiche Modbus-Antwort repariert keine Sensorqualität.
- FAST 500 ms, MEDIUM 1 s, SLOW 5 s. Der gesamte Seegangs-/Rollblock
  ist wegen Roll FAST; Transporttest/Offline-Probe 1 s.
  Assistenten 500 ms nur bei Bedarf, ausstehendes Resultat 100 ms.
- Antwortdeadline 250 ms, höchstens ein Retry nach 50 ms bei transienten
  Fehlern. Drei gescheiterte Polls pro Block → LINK_STALE; ein vollständiger
  Erfolg hebt nur dessen Stale auf. Drei transportweite Fehler ohne gültige
  Antwort/Exception → LINK_DOWN, Offline-Probe statt normalem Pollplan.
  Wiederverbindung verlangt neue Versions-/Bootprüfung und Block-Recovery.
- Bei Linkverlust/ungültigem Alarmstatus zuletzt bekannte aktive Alarme
  erhalten und als nicht aktuell kennzeichnen. Keine Nullmasken-Entwarnung,
  keine lokale Quittierung; nur frischer VALIDer HALMET-Snapshot ersetzt sie.
- FC03 liest Holding Registers, FC04 Input Registers. FC16 genau neun
  Register ab 0x1000: bestehende Sequenz/Code/Argument-Adressen plus
  Boot-ID, Sitzung und erwartete Alarmgeneration. Alte Vierregisterzugriffe
  sind inkompatibel; dies wird mit Major-Version 2 sichtbar gemacht.
- Persistente eindeutige Boot-ID, monotone Client-Sitzungen, Sequenzen
  1–65535 ohne Wrap; identischer letzter Befehl wird nicht erneut ausgeführt,
  geänderte/alte Schlüssel werden abgelehnt. Terminales Ergebnis vollständig
  zuordnen; FC16-Echo ist nur Annahme. Neustart hebt keine unklare
  persistierende Aktion nachträglich als erfolgreich aus.
- ALARM_ACK ohne echtes Backend/Unterstützung REJECTED, fachliche
  Alarmargumentprüfung erst danach. Aktueller VALIDer Snapshot und gleiche
  Alarmgeneration erforderlich; resultierende Teilmaske ausdrücklich melden.
- RPM-Faktor/Referenz und Motorstunden setzen benutzen HALMET-Fachlogik/
  Persistenz. Diesel und Wasser: BEGIN, echtes neues Sample für nächsten
  Punkt, letzten Punkt wiederholen, Gesamtsatz COMMIT, ABORT. Ziele
  C/C-40/C-80/0, C > 80, vier endliche streng monotone Rohpunkte.
  HALMET-CurveInterpolator wiederverwenden, keine zweite DISPLAY-Kurve.
- Keine Fake-Rohwerte, kein DISPLAY-Rohpunkt-Upload. Fehlende reale Provider
  liefern UNAVAILABLE beziehungsweise explizite Ablehnung.
- Numerischer Öldruck/Motortemperatur werden nicht erfunden: der aktuelle
  DISPLAY-Bedarf ist OIL/ENGINE_TEMP-Alarmstatus. Heave, Wetterdiagnosen
  und ungenutzte Modellfelder werden nicht zusätzlich übertragen.

## Externe Hardwarefragen – DRAFT / BLOCKIERT

- PE offen lassen oder separat erden: Herstellerklärung, nicht firmwareblockierend.
- Reale W-/D2-/D3-/D4-Pegel/Polaritäten und Last-/Alarmhardware prüfen.
- VOTRONIC-Unterlage, Dieselgeber-Widerstand und reale vier Rohpunkte prüfen.
- Tatsächliche N2K-Wind-/Tiefenquellen und numerischen
  Abgastemperaturprovider bestätigen. Ohne Quelle keine gültige Messung.

Diese offenen Punkte werden nicht durch Annahmen oder Beispielwerte ersetzt.
Ohne echtes HALMET-Alarmbackend darf ALARM_ACK ausschließlich REJECTED liefern;
keine erfolgreiche Quittierung simulieren. Die Dokumentationskonsolidierung
ändert keine Firmware, Bibliothek oder Fachlogik und ist keine Hardwareabnahme.
Die Register-/Softwaredefinitionen sind final; der aktuelle Implementierungs-
und begrenzte Hardwareabnahmestand steht in [`CURRENT_STATE.md`](CURRENT_STATE.md).

## Historischer Software-Meilenstein 18.10.2026

Die folgenden Angaben dokumentieren den damaligen Softwarestand.
Für Schnittstellenfreigaben und Seegang gilt der aktuelle Gesamtvertrag;
historische Aussagen „keine Seegangsberechnung“ sind keine aktuelle Entscheidung.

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
