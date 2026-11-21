# Aktueller Projektstand

Stand: 21.11.2026 – Clean Freeze des nutzerbestätigten Hardwarestands.

## Clean Freeze 21.11.2026

- Git-Ausgangsanker: `33f9442`; neuere Hardwarebestätigungen haben Vorrang.
- Modbus RTU / RS-485 real bestätigt: DISPLAY Master/Client,
  HALMET Slave/Server Adresse 1, 19200 Baud, 8E1. HALMET-Erkennung
  und getrennte Firmwareanzeigen DISPLAY/HALMET v1.0.0 real bestätigt.
- BME280-Temperatur, -Feuchte und -Luftdruck kommen ausschließlich lokal
  von HALMET und sind über Modbus am DISPLAY real sichtbar.
  Zusätzliche Ausgabe auf NMEA 2000; keine pauschale N2K-Busabnahme.
- Mehrfachalarmbackend vorhanden. Bilgenpfad, physischer Quittiertaster,
  GPIO13 / FR120N-Tasterbeleuchtung und GPIO14 / FR120N-Summer real bestätigt.
  Aktiver Alarm bleibt nach Hornquittierung sichtbar; ACK beendet ihn nicht.
  Neue Alarme sind wieder unquittiert, Mehrfachalarm bleibt erhalten.
  Rauch und weitere simulativ geprüfte Alarmwege sind NICHT real abgenommen.
- DISPLAY AUTO-Off/HOME/Wake real bestätigt: nach 3 Minuten vollständig AUS,
  zuvor HOME mit eingeklappter linker Leiste; Wake-Touch ohne UI-Aktion.
  DISPLAY startet weder WLAN noch Bluetooth/BLE.
- DISPLAY-Schwarzbild: **OFFEN / SICHERHEITSKRITISCH /
  NOCH NICHT URSÄCHLICH GEKLÄRT**. Temporäre DISPLAY-Diagnose und
  HALMET-GPIO33-20-Hz-Prüfstand bleiben außerhalb der Freeze-Commits.
- Dokumentation und Sicherung bereits bestätigter Produktivänderungen,
  keine neuen Codeänderungen, Builds, Tests, Uploads, Flashs oder Pushes.

## REAL HARDWARE VERIFIED – Quittiertaster und FR120N (20.11.2026)

- Physischer Alarm-Quittiertaster: PC817 CH3 → GPIO39 / Aufdruck „VN“;
  gedrückt = LOW.
- Tasterbeleuchtung: HALMET GPIO13 / Aufdruck „13“ → erstes FR120N PWM.
- Summer: HALMET GPIO14 / Aufdruck „14“ → zweites FR120N PWM.
- Je Modul: HALMET-GND → FR120N GND; 12 V+ → Last +;
  Last - → FR120N LOAD; FR120N Last-Minus → Bordnetz-Minus.
- Zwei FR120N-MOSFET-Module sind die verbindliche Ausgangsstufe.
  3,3-V-Ansteuerung real erfolgreich getestet; HIGH = EIN, LOW = AUS;
  Low-Side-Schaltung, statisches EIN/AUS über den PWM-Eingang.
  YYNMOS-4 und zweites PC817-Board als Ausgangstreiber sind verworfen.
- Vollständiger Kabelplan: [Verdrahtungsplan Halmet.txt](<../../Verdrahtungsplan Halmet.txt>).
  Rauch / PC817 CH1 bleibt ausdrücklich **NICHT hardwareverifiziert**.
  Keine zusätzliche Abnahme anderer Sensoren oder Alarme.
- Ausschließlich Dokumentationsabgleich der Nutzerbestätigung;
  keine Firmwareänderung und kein erneuter Flashvorgang.

## REAL HARDWARE VERIFIED – Bilgenalarm (14.11.2026)

- Vom Benutzer am realen Aufbau bestätigt: Bilgenkontakt → PC817 CH2 →
  GPIO35 → HALMET → Modbus RTU / RS-485 → DISPLAY.
- Kontakt offen: kein Bilgenalarm am DISPLAY.
- Kontakt geschlossen: PC817 CH2 aktiv, GPIO35 LOW; DISPLAY zeigt
  „Wasser in der Bilge“.
- Kontakt wieder offen: Bilgenalarm verschwindet wieder.
- GPIO35 wird ACTIVE LOW ausgewertet; die frühere Aussage einer noch
  ausstehenden Korrektur ist für diesen Bilgenpfad überholt.
- Die Abnahme vom 14.11. betraf ausschließlich diesen Bilgenpfad,
  noch nicht FIRE/Rauch, Horn/Summer, Quittiertaster,
  Tasterbeleuchtung oder Öl-/Temperatur-/Abgasalarme.
- Temporäre ALARM_DIAG-Instrumentierung ohne Änderung der Funktionslogik
  vollständig entfernt. Danach `pio test -e native`: 88/88 bestanden;
  vollständiger `pio run -e halmet_espidf`: SUCCESS.
  Kein erneuter Flashvorgang in dieser Iteration.

## REAL HARDWARE VERIFIED – RS-485/BME280 (11.11.2026)

Vom Benutzer nach erfolgreichem Flashen der aktuellen `halmet_espidf`-Firmware
am realen Aufbau bestätigt:

- Modbus RTU / RS-485 zwischen HALMET und DISPLAY funktioniert.
  HALMET bleibt Slave Adresse 1, 19200 Baud, 8E1, TX GPIO17 / RX GPIO16.
- DISPLAY erkennt HALMET zuverlässig: RS-485 verbunden → HALMET-Symbol grün;
  RS-485 getrennt → HALMET-Symbol grau.
- Der angeschlossene Adafruit BME280 wird auf I2C-Adresse `0x77` erkannt.
  **BME280 → HALMET → Modbus RTU → RS-485 → DISPLAY: REAL HARDWARE VERIFIED**
  für Luftdruck, Temperatur und relative Luftfeuchtigkeit.
- Alleinige Quelle dieser drei Werte ist der lokale BME280. NMEA 2000 darf
  den Umweltblock `0x00B0–0x00BB` weder initial befüllen noch überschreiben;
  kein N2K-Fallback. Register, Skalierung, Qualität und Alter bleiben im
  führenden [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md) definiert.
- Tatsächlich getestete Verdrahtung: VIN → HALMET I2C 3V3,
  GND → HALMET I2C GND, SDI → SDA/GPIO21, SCK → SCL/GPIO22;
  3Vo, SDO und CS unbelegt. Versorgung 3,3 V, niemals 12 V.

## Bewusst lokaler Betrieb

- WLAN-Station und Access Point werden nicht gestartet.
- Bluetooth/BLE wird nicht initialisiert.
- Signal K, mDNS, HTTP/Web-Konfiguration und Netzwerk-OTA werden nicht gestartet;
  keine periodischen Signal-K-Such- oder Verbindungsversuche.
- SensESP-Minimalaufbau erhält lokalen Event-Loop und Dateisystem.
  Modbus RTU, NMEA 2000, lokale Sensoren einschließlich BME280, analoge/digitale
  Eingänge, GPIO-Ausgänge sowie USB/Serial-Diagnose und -Flashen bleiben erhalten.
- NMEA 2000 bleibt grundsätzlich implementiert; dieser Meilenstein behauptet
  keine neue reale N2K-Bus-, Tank-, RPM-, Alarm-, Kalibrier- oder Persistenzabnahme.

## Software- und Flashprüfung dieses Meilensteins

- 11.11.2026: `pio test -e native` – 64/64 Tests bestanden.
- `pio run -e halmet_espidf` – SUCCESS; RAM 18.968 Byte,
  Flash 629.772 Byte, erzeugtes Firmware-Image 630.144 Byte.
- ELF-Prüfung bestanden: keine Initialisierer für WLAN, Bluetooth/BLE,
  Signal K, mDNS oder HTTP; lokale Modbus-/BME280-/N2K-Einstiegspunkte erhalten.
- `pio run -e halmet_espidf -t upload` – SUCCESS, Flash-Daten verifiziert,
  automatischer Neustart; anschließender Hardwaretest durch Benutzer erfolgreich.
- Die Dokumentationsfixierung ändert keine Firmwarefunktion und führt
  keinen erneuten Flashvorgang aus.

## Historische Basis 18.10./25.10.2026

Die folgenden Angaben dokumentieren ausschließlich den damaligen Stand.
Frühere Aussagen „nicht geflasht“, „keine Hardwareverifikation“, „DRAFT“ und
offene BME280-/RS-485-Integration sind für den oben abgegrenzten Meilenstein
überholt. Andere offene Hardwareprüfungen werden dadurch nicht freigegeben.

Stand: 18.10.2026 – akzeptierter Software-Meilenstein.
Dokumentationsnachtrag 25.10.2026: Modbus RTU / RS-485 ersetzt die direkte
TTL-Verbindung. Vorhandener uncommittierter Modbus-Code bleibt Entwurf;
kein neuer Build-, Test- oder Hardwareprüfstand.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.**
Keine reale Hardware- oder NMEA-2000-Verifikation, kein Flashen.

### Basis und Prüfstatus

- Eigenständiges SV-Malé-Repository auf offiziellem
  `hatlabs/HALMET-example-firmware`, Upstream-Basis
  `20d2a944cf4df9d7ca3ad97036b644037d31db67`, Branch `main`, Remote `upstream`.
- PlatformIO/ESP32/SensESP; `halmet_espidf` ist der vollständige offizielle
  Arduino+ESP-IDF-Build, `halmet` der schnelle Arduino-Compilecheck.
  CLI lokal: `C:\Users\Privat\.platformio\penv\Scripts\pio.exe`.
- Schneller Build zuletzt erfolgreich. Vollständiger offizieller Build
  `pio run -e halmet_espidf` am 18.10.2026 SUCCESS (19 min 27 s);
  RAM 44.756 Byte, Flash 1.685.224 Byte. Nicht geflasht.
- Gezielte Compiletests vorhanden: Measurement, RPM/Motorstunden, Tanks,
  N2K-Empfang und Tank-PGN. Statische Assertions wurden beim Kompilieren
  geprüft; Laufzeit-Assertions der Integrations-/Pakettests nicht ausgeführt.
- `dependencies.lock` enthält die normale offizielle Dependency-Auflösung,
  insbesondere `espressif/mdns` 1.14.0 statt 1.12.0, keine manuelle
  Bibliotheksänderung.

### Implementiert

- `Measurement<T>`: VALID, INVALID, UNAVAILABLE, STALE; monotone Zeit seit
  letzter gültiger Aktualisierung, keine implizite gültige Initialnull.
- RPM über `DigitalInputPcntCounter`/`Frequency`; Roh-RPM, persistenter Faktor
  und kalibrierte RPM getrennt. Direkter Faktor und Referenzkalibrierung
  (`reference_rpm / raw_rpm`) bei gültigem Rohwert > 0; ungültige Anforderungen
  überschreiben den bestehenden Faktor nicht.
- 0 Impulse im regulären Messintervall = VALID 0 RPM, Motor steht,
  Motorstunden pausieren. Keine behauptete Leitungsdiagnose.
- Motor läuft bei gültigen kalibrierten RPM > 0 (zentraler Schwellenwert).
  Persistente Motorstunden mit setzbarem Ausgangswert und regelmäßiger
  Sicherung alle 60 s; dadurch begrenzter regulärer Laufzeitverlust, aber keine
  zugesicherte atomare Stromausfall-Persistenz.
- Gemeinsame Tankfachlogik für Diesel/Frischwasser, jeweils Default 150 l,
  persistente Kapazitätssetter. Vier reale Rohwerte für VOLL/C, C−40, C−80,
  LEER/0; streng monoton in beiden Richtungen, keine Mindestdifferenz.
- SensESP `CurveInterpolator`: abschnittsweise linear; Eingangs-/Ausgangs-
  begrenzung statt Extrapolation. Liter und Prozent als Measurements;
  leer = VALID 0, ohne Kalibrierung UNAVAILABLE, INVALID/STALE bleiben erhalten.
- Getrennte Persistenz unter `/Tanks/Diesel/Calibration` und
  `/Tanks/Freshwater/Calibration`; nur vollständig validierte Kalibrierung,
  ungültige Neukalibrierung zerstört den vorhandenen Zustand nicht.
- Produktiver PGN-127505-Sendepfad alle 2,5 s:
  Diesel Instance 0/Fuel/150 l, Frischwasser Instance 1/Fresh Water/150 l.
  Versand nur mit abgeschlossener gültiger Kalibrierung, VALID und endlichem
  Prozentwert; Begrenzung auf 0–100 %, gültige 0 % wird gesendet.
  Ohne reale gültige Tankmessungen bleibt dieser Pfad inaktiv.
- N2K-Empfang: Position (129025/129029), UTC (126992/129029/129033),
  UTC-Offset nur bei 129033, Wind (130306), Außenluftdruck/-temperatur/-feuchte
  aus passenden Quellen (130310–130314/130316), Roll/Pitch/Yaw (127257).
  Heave (127252) nur bei tatsächlichem Empfang vom gebundenen Motion-Sender.
- Erste gültige N2K-Quelle je Datengruppe bis Neustart gebunden; Windreferenz
  und Umweltkanal werden berücksichtigt. Keine automatische Quellenumschaltung
  oder Geräteidentifikation als Precision-9. Winkel zyklisch normalisiert.
- Stale-Timeouts zentral: Navigation/Wind 5 s, Umwelt/Offset 60 s, Motion 2 s.
  Noch nie empfangen = UNAVAILABLE; bekannte ungültige Daten = INVALID.

### Abgrenzung und offene reale Integration

- Reale Klemme W: Signalpegel, Eingangsaufbereitung und Kalibrierfaktor prüfen.
- Reale Diesel-/Frischwassergeber, elektrische Eignung und reale vier
  Kalibrierwerte prüfen; neue Tankobjekte noch ohne reale ADC-Anbindung.
  Alte ADS1115-/Signal-K-/OLED-Beispiele sind keine validierte Tankintegration.
- Reale NMEA-2000-Quellen, PGNs, Quellenbindung und Busausgabe prüfen;
  Precision-9-Datenqualität und Eignung von Roll/Pitch/Yaw/Heave offen.
- Direkte Alarmhardware, Polarität/Schutz, Buzzer-Treiber und beleuchteter
  Quittiertaster offen; vorhandene Beispiele sind keine fertige SV-Malé-
  Alarmimplementierung.
- Einziger führender Schnittstellenvertrag:
  [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md). Modbus RTU über
  2-Draht-RS-485, DISPLAY Master/Client, HALMET Slave/Server 1, 19200/8E1.
  Keine Broadcast-Befehle oder eigene Frame-/CRC-/ACK-Struktur.
- Bestätigte DISPLAY-Hardware: integrierter Waveshare-7B-RS-485-Port,
  GPIO16 TX / GPIO15 RX, automatische hardwareseitige Richtung,
  schaltbare 120-Ohm-Terminierung. Direkte TTL-Verbindung mit DISPLAY
  GPIO43/GPIO44, 115200/8N1 und RS-485 nur als Fallback sind überholt.
- HALMET benötigt einen externen 3,3-V-RS-485-Transceiver.
  TX GPIO17 / RX GPIO16 / DE/RE GPIO32 sind nur Implementierungsentwurf;
  vollständige Pinprüfung und Hardwarefreigabe fehlen.
  Beide Boards behalten eigene Versorgung; keine 3,3-V-/5-V-Versorgungsleitung
  zwischen den Boards, HALMET versorgt DISPLAY nicht.
- Uncommittierter RTU-Slave-Entwurf mit esp-modbus 1.0.18 vorhanden.
  Registermap: **STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH**.
  Kein angebundenes Alarmbackend und keine vollständigen Messdatenregister.
  Ohne echtes Alarmbackend darf ALARM_ACK nur REJECTED liefern, keinen Erfolg.
  Offene Lifecycle-, Neustart-, Qualitäts-, Polling-/Timeout- und
  Kommunikationsausfallregeln stehen im führenden Vertrag.
  Keine Hardwareverifikation oder neue Softwareprüfung durch diesen Nachtrag.
- Sensoren + NMEA 2000 → HALMET → Modbus RTU / RS-485 → DISPLAY;
  DISPLAY → Modbus RTU / RS-485 → HALMET für Alarmquittierungsanforderungen,
  Kalibrierbefehle und Kalibrierwerte, später weitere ausdrücklich definierte
  Steuerbefehle. HALMET bleibt Single Source of Truth für Sensorik,
  Kalibrierung, Validität und Alarmzustände. NMEA 2000 bleibt am HALMET;
  DISPLAY erhält nur normalisierte Daten für Anzeige, Speicherung oder
  Berechnungen, keine rohen N2K-Telegramme und keine direkte N2K-Verbindung.
- Keine Sea-State-/Wellenberechnung; eigene IMU nur später bei Bedarf.
  Konkrete direkte Umweltsensorik und weitere elektrische I/O-Details offen.
- DISPLAY bleibt getrennt und unverändert; HALMET bleibt autoritativ.

### Historie

`main` wurde direkt auf `upstream/main` aufgebaut. `master` und
`legacy-local-snapshot` sichern unverändert den früheren lokalen Snapshot
`8972d7f13d90d7c50038dd94fcec472a6807e4f7`; der Dokumentationsstash bleibt
erhalten. Kein `origin`, kein Push. Der Meilenstein-Commit dokumentiert
Software, keine Hardwarefreigabe.
