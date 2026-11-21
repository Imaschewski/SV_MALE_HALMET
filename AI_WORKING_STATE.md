# HALMET – Arbeitsstand für programmierende Agenten

## Clean Freeze / Hardware-Meilenstein 21.11.2026

- Nutzerbestätigter Gesamtstand; dieser Abschnitt hat Vorrang vor älteren
  widersprechenden Angaben. Git-Ausgangsanker: `33f9442` (Bilgenabnahme);
  die Hardwareabnahme von Quittiertaster und FR120N-Ausgängen vom 20.11.
  sowie die nachfolgende Bestätigung werden mit diesem Freeze gesichert.
- HALMET ↔ DISPLAY: Modbus RTU / RS-485 real bestätigt; DISPLAY
  Master/Client, HALMET Slave/Server Adresse 1, 19200 Baud, 8E1.
  HALMET-Erkennung und getrennte Firmwareanzeigen DISPLAY/HALMET v1.0.0
  sind real bestätigt. Führender Vertrag bleibt
  [DISPLAY_INTERFACE.md](docs/project/DISPLAY_INTERFACE.md).
- Lokaler BME280 an GPIO21/22, I2C `0x77`: Temperatur, Luftfeuchtigkeit
  und Luftdruck real über HALMET → Modbus → DISPLAY. Die lokalen Werte
  sind alleinige Quelle; zusätzliche Ausgabe auf NMEA 2000 bleibt erhalten.
  Dies ist keine pauschale Abnahme weiterer N2K-Quellen oder Funktionen.
- Mehrfachalarmbackend vorhanden. Bilgenalarm, physischer Quittiertaster
  und dessen Beleuchtung GPIO13 / FR120N sowie Summer GPIO14 / FR120N
  sind real hardwareverifiziert. PC817 ACTIVE LOW mit externen Pull-ups
  nach HALMET 3V3: CH1 Rauch GPIO34, CH2 Bilge GPIO35,
  CH3 Quittiertaster GPIO39/VN, CH4 Reserve.
- Aktiver Alarm und Hornquittierung sind getrennte Zustände: ein quittierter
  aktiver Alarm bleibt sichtbar; ACK beendet ihn nicht. Ein neuer Alarm
  nach Quittierung ist wieder unquittiert. Mehrfachalarm bleibt erhalten.
  Rauch und weitere nur simulativ geprüfte Alarmwege bleiben ausdrücklich
  NICHT real hardwareverifiziert.
- DISPLAY: AUTO-Off nach 3 Minuten vollständig AUS, zuvor HOME mit
  eingeklappter linker Leiste; erster Wake-Touch weckt nur, keine UI-Aktion.
  Hardwarebestätigt; WLAN und Bluetooth/BLE werden nicht gestartet.
- DISPLAY-Schwarzbildfehler: **OFFEN / SICHERHEITSKRITISCH /
  NOCH NICHT URSÄCHLICH GEKLÄRT**. Temporäre Diagnose ist keine
  Produktivfunktion und nicht Teil des Freeze. Der temporäre GPIO33-20-Hz-
  Prüfstand in HALMET bleibt ebenfalls uncommittet, kein Produktivmeilenstein.
- Nur Dokumentationsabgleich und getrennte Commits der bestätigten
  Produktivanteile; keine neuen Codeänderungen, Builds, Tests, Uploads,
  Flashvorgänge oder Pushes.

## Hardware-Meilenstein Quittiertaster und FR120N-Ausgänge 20.11.2026

- Nutzerbestätigt: **REAL HARDWARE VERIFIED** für Bilgenkontakt → PC817 CH2 →
  GPIO35 → HALMET → Modbus → DISPLAY; physischen Alarm-Quittiertaster über
  PC817 CH3 → GPIO39/VN; Tasterbeleuchtung über GPIO13 + FR120N und
  Summer über GPIO14 + zweites FR120N.
- Verbindliche Ausgangsstufe: zwei FR120N-MOSFET-Module, 3,3-V-Ansteuerung
  real erfolgreich getestet, HIGH = EIN, LOW = AUS, Low-Side-Schaltung.
  YYNMOS-4 und ein zweites PC817-Board als Ausgangstreiber sind verworfen.
  Vollständige Anschlussbelegung: [Verdrahtungsplan Halmet.txt](<Verdrahtungsplan Halmet.txt>).
- Rauch / PC817 CH1 bleibt ausdrücklich **NICHT hardwareverifiziert**.
  Keine zusätzliche Abnahme anderer Sensoren oder Alarme; keine
  Firmwareänderung, kein erneuter Flashvorgang durch diesen Dokumentationsschritt.
- Dieser bestätigte Stand ersetzt ältere gegenteilige Aussagen zu
  Quittiertaster, Tasterbeleuchtung und Summer.

## Hardware-Meilenstein Bilgenalarm 14.11.2026

- Nutzerbestätigt: **REAL HARDWARE VERIFIED** ausschließlich für
  Bilgenkontakt → PC817 CH2 → GPIO35 → HALMET → Modbus RTU / RS-485 →
  DISPLAY.
- Kontakt offen: kein Bilgenalarm am DISPLAY. Kontakt geschlossen:
  PC817 CH2 aktiv, GPIO35 LOW, DISPLAY zeigt „Wasser in der Bilge“.
  Kontakt wieder offen: Bilgenalarm verschwindet wieder.
- Die ACTIVE-LOW-Auswertung von GPIO35 ist umgesetzt. Ältere Aussagen,
  diese Korrektur stehe noch aus oder es gebe keinen angebundenen
  Alarmbackend, sind für diesen Bilgenpfad überholt.
- Diese Abnahme vom 14.11. umfasste noch nicht FIRE/Rauch, Horn/Summer,
  Quittiertaster, Tasterbeleuchtung oder Öl-/Temperatur-/Abgasalarme.
- Temporäre ALARM_DIAG-Instrumentierung vollständig entfernt, keine
  Funktionslogik geändert. Danach 88/88 native Tests bestanden und
  vollständiger `halmet_espidf`-Build SUCCESS. Dieser bereinigte Build
  wurde in dieser Iteration nicht erneut geflasht.

## Hardware-Meilenstein / Freeze 12.11.2026

- Nutzerbestätigte Hardwareabnahme: HALMET-Firmware v1.0.0 wird real über
  Modbus RTU / RS-485 auf dem DISPLAY angezeigt; die reale Verbindung funktioniert.
- DISPLAY-Firmware v1.0.0 und HALMET-Firmware v1.0.0 werden getrennt angezeigt.
  Modbus-Protokollversion und HALMET-Boot-ID bleiben eigenständige
  Diagnoseinformationen; führender Metadatenvertrag bleibt
  [DISPLAY_INTERFACE.md](docs/project/DISPLAY_INTERFACE.md).
- DISPLAY hardwarebestätigt: AUTO nach 3 Minuten auf HOME-Vollansicht mit
  eingeklappter linker Leiste, danach Backlight vollständig AUS. Erster
  Wake-Touch stellt nur die Anzeige wieder her, ohne UI-Aktion.
  WLAN/Bluetooth/BLE werden dort nicht gestartet.
- Beide Firmwareversionen bleiben v1.0.0; getrennte Repositories.
  Dieser Freeze dokumentiert die Nutzerabnahme ohne erneute Tests, Builds,
  Flash oder Push und bestätigt keine weiteren Sensor-/Alarmfunktionen.
  Für die hier genannten Punkte hat er Vorrang vor älteren Ständen.

## Aufgaben und Grenze

- **HALMET** verarbeitet direkte Sensoren und NMEA-2000-Daten, übernimmt
  Hardware-I/O, Datenqualität und die fachliche Kalibrierung. HALMET ist die
  Single Source of Truth für Sensorik, Kalibrierung, Validität und Alarmzustände.
- **DISPLAY** übernimmt Waveshare-HMI, Darstellung, Graphen, Historie,
  Wetterinterpretation und Benutzerinteraktion.
- Daten gehen von direkten Sensoren und NMEA 2000 über HALMET zum DISPLAY.
  Befehle wie Alarmquittierung und Kalibrierung gehen vom DISPLAY an HALMET.
- Die Projekte bleiben getrennt: Implementierungsdetails und Quellcode werden
  nicht zwischen ihnen kopiert. Gemeinsame Schnittstellenentscheidungen werden
  nachvollziehbar in `docs/project/DISPLAY_INTERFACE.md` festgehalten.

## Verbindlicher HALMET↔DISPLAY-Gesamtvertrag – 07.11.2026

- Einzige führende Source of Truth:
  [docs/project/DISPLAY_INTERFACE.md](docs/project/DISPLAY_INTERFACE.md).
  Keine parallel gepflegten Registerdefinitionen im DISPLAY.
- Modbus RTU über 2-Draht-RS-485; DISPLAY = Master/Client,
  HALMET = Slave/Server, Adresse 1; 19200 Baud, 8 Datenbits, gerade Parität,
  1 Stoppbit (8E1). Keine Broadcast-Befehle.
- Keine eigene Frame-, CRC- oder ACK-Struktur. Nur Modbus-Standardfunktionen
  und eine gepflegte Modbus-Bibliothek verwenden.
- Bestätigt: integrierter Waveshare-7B-RS-485-Port, GPIO16 TX / GPIO15 RX,
  hardwareseitig automatische Richtung, J7 Pin 1 A / Pin 2 B, nur A/B,
  RS485-120-Ohm-Terminierung EIN.
- Eingesetzt: Waveshare TTL TO RS485 (C), galvanisch isolierter
  Half-Duplex-Konverter mit automatischer Richtungsumschaltung.
  HALMET Hardware Revision 1.0.1: J201 Pin 5 / GPIO17 TX → Modul RXD,
  J201 Pin 7 / GPIO16 RX ← Modul TXD; J201 Pin 1 / 3V3 → VCC,
  J201 Pin 3 / GND → TTL-GND. TX/RX sind gegenüber dem alten Plan gekreuzt.
  Busseite: A+ → DISPLAY J7 Pin 1 A, B- → DISPLAY J7 Pin 2 B, keine dritte
  Signalleitung. PE → DISPLAY-Signal-GND ist überholt.
  Beide Busenden 120 Ohm EIN, keine weiteren RS485-Abschlüsse.
  GPIO32 entfällt; keine externe DE/RE-Leitung.
- PE separat als Hardware-TODO: Herstellerklärung, ob offen lassen oder
  separat erden. PE NICHT mit HALMET TTL-GND verbinden. Dieses TODO
  blockiert Firmwaredefinition/-implementierung nicht.
- Frühere direkte TTL-Verbindung, DISPLAY GPIO43/GPIO44, 115200/8N1 und
  RS-485 nur als Fallback sind ausdrücklich überholt.
- Beide Boards behalten ihre eigene Versorgung; HALMET versorgt DISPLAY nicht.
  Keine 3,3-V- oder 5-V-Versorgungsleitung zwischen den Boards.
- NMEA 2000 bleibt am HALMET. DISPLAY erhält nur normalisierte Daten für
  Anzeige, Speicherung oder Berechnungen, keine rohen N2K-Telegramme.
- Führender Vertrag Version 2.0:
  **FINAL / IMPLEMENTIERUNGSVERBINDLICH** für den gesamten belegten Bedarf:
  Metadaten/N2K, Position/SOG, UTC/Offset, RPM/Motorlauf, Stunden/Abgas,
  Tanks/Kapazitäten, Alarme/ACK, Wind/Böe, Außenumwelt, Tiefe, Diagnose,
  Seegang/Roll und Kalibrierkommunikation. Keine zweite Registermap hier.
- Seegang/Roll 0x00A0–0x00AD mit bestehender Kodierung unverändert;
  Uptime 0x0093–0x0094 bleibt uint32 Sekunden, High/Low, modulo 2^32,
  keine UTC und kein Sensoralter. Alle Qualitäts-/Altersregeln im Vertrag.
- FC03/FC04/FC16, 0-basierte Adressen, High-Byte/High-Word zuerst,
  Zweierkomplement und explizite Einheiten. HALMET-Qualitätscodes
  semantisch zuordnen, keine Blindcasts und keine impliziten gültigen Nullen.
- FAST 500 ms, MEDIUM 1 s, SLOW 5 s. Seegang/Roll als vollständiger
  FAST-Block; Transporttest/Offline-Probe 1 s. Assistenten nur bei Bedarf.
  Antwortdeadline 250 ms, ein Retry nach 50 ms bei transientem Fehler.
  Drei Fehler pro Block → LINK_STALE; ein vollständiger Erfolg heilt nur
  diesen Link. Drei transportweite Fehler → LINK_DOWN und Offline-Probe.
  Messwertqualität bleibt unabhängig von erfolgreicher Kommunikation.
- Version-2-Befehlsblock erweitert die bestehenden ersten vier Register
  auf neun Wörter ab 0x1000 (Boot/Sitzung/Alarmgeneration). Kein alter
  Vierregister-Client. Persistente Bootkennung, eindeutige Sitzungen und
  Sequenzordnung verhindern stille Doppelaktionen; FC16 bestätigt nur
  Annahme, das passende terminale Resultat bestätigt fachliche Wirkung.
- Ohne echtes Alarmbackend ALARM_ACK REJECTED, niemals simulierten Erfolg.
  Alarmgeneration schützt vor Quittierung einer neuen Episode.
  Bei Linkausfall bleiben zuletzt bekannte aktive Alarme sichtbar und
  als nicht aktuell gekennzeichnet; keine automatische Nullmasken-Entwarnung.
- RPM-Faktor/Referenz und Motorstunden bleiben HALMET-autoritative
  Persistenz. Tankassistent nimmt vier echte neue HALMET-Rohsamples auf,
  C/C-40/C-80/0, C > 80, streng monoton; Gesamtsatz speichern/prüfen,
  alten Satz bis Erfolg erhalten. Bestehenden CurveInterpolator verwenden.
  Keine Fake-Rohwerte und keine zweite Kurve/Kalibrierautorität im DISPLAY.
- Die Vertragsfreigabe vom 07.11.2026 war ein Dokumentationsschritt ohne
  Hardwareabnahme. Damalige Aussagen zum inkompatiblen Modbus-WIP und zur
  noch ausstehenden Anbindung sind durch den folgenden aktuellen Software-
  und begrenzten Hardwarestand überholt.

## Aktueller Softwarestand gegenüber dem Gesamtvertrag

- Hardware-Meilenstein 11.11.2026: **REAL HARDWARE VERIFIED** für
  BME280 → HALMET → Modbus RTU / RS-485 → DISPLAY: Luftdruck, Temperatur
  und relative Luftfeuchtigkeit werden real angezeigt. Die aktuelle
  `halmet_espidf`-Firmware wurde erfolgreich per USB/Serial geflasht.
- DISPLAY erkennt den realen Linkzustand zuverlässig: RS-485 verbunden →
  HALMET-Symbol grün; RS-485 getrennt → HALMET-Symbol grau.
- Ausschließlich der lokale Adafruit BME280 auf I2C `0x77` speist den
  FC04-Umweltblock `0x00B0–0x00BB`. Kein NMEA-2000-Fallback und kein
  Überschreiben durch N2K. Ohne gültigen lokalen Messwert UNAVAILABLE;
  letzter gültiger Wert und dessen Alter bleiben gemäß Vertrag erhalten.
- Bewusst lokaler Betrieb mit `SensESPMinimalAppBuilder`: WLAN-STA/AP,
  Bluetooth/BLE, Signal K, mDNS und HTTP werden nicht gestartet.
  Keine periodische Signal-K-Suche oder Verbindungsversuche.
  NMEA 2000, lokale Sensoren/I/O, Modbus RTU und USB/Serial bleiben erhalten.
- Letzte Softwareprüfung 11.11.2026: 64/64 native Tests bestanden,
  vollständiger `halmet_espidf`-Build SUCCESS. ELF-Prüfung: keine
  Netzwerk-/Funk-Initialisierer, lokale Einstiegspunkte erhalten.
- Diese reale Abnahme gilt nur für den genannten RS-485-/BME280-Datenweg
  und den beschriebenen Linkindikator, nicht pauschal für alle V2.0-Funktionen.
- Software-Freeze V2.0 vom 2026-11-08: Modbus-Server, reale Provider,
  Befehls-/Kalibrierpfade und verlustfreie NVS-Persistenz implementiert.
  Ältere Aussagen zum inkompatiblen WIP oder zur reinen Dokumentationsiteration
  sind für diesen aktuellen Softwarestand überholt.
- Historischer Software-Freeze: HALMET 60/60 native Tests bestanden;
  `halmet_espidf` Build SUCCESS.
  DISPLAY: 38/38 Modbus-Tests und 15/15 Regressionstests bestanden;
  REALDATA `waveshare_7b` und `waveshare_7b_simulation` Build SUCCESS.
  Projektübergreifender V2.0-Vertragsabgleich bestanden.
- Ausgangsanker: HALMET `4a91dd8`; DISPLAY `0647158` bleibt der
  hardwarebestätigte UI-/Backlight-Anker mit TESTDATEN, nicht für REALDATA.
- V2.0 ist softwarevalidiert; RS-485-Linkanzeige und BME280-Umweltwerte
  sind seit 11.11.2026 real hardwarebestätigt. Weitere Neustart-,
  Kalibrier-/Persistenz- und Sensorprüfungen stehen weiterhin aus.
- Fehlende reale Quellen bleiben UNAVAILABLE: SOG, Tiefe, numerische
  Abgastemperatur und fehlende Windreferenzen. Das Mehrfachalarmbackend
  ist vorhanden; seine reale Abnahme ist oben ausdrücklich abgegrenzt.
  Kein simuliertes erfolgreiches ALARM_ACK ohne echten Alarmbackend.
- Hardware-TODOs bleiben offen, insbesondere PE-Herstellerklärung,
  Sensorpegel/Polarität, reale Tankgeber und N2K-Quellen.
  PE NICHT mit HALMET TTL-GND verbinden; keine neue Hardwarefreigabe.

## Verbindlicher SV-Malé-Hardwarestand

Diese Zuordnungen sind verbindlicher Hardwarestand. Reale Abnahme nur für
den oben beschriebenen RS-485-/BME280-Datenweg, Bilgenpfad, physischen
Quittiertaster sowie Tasterbeleuchtung und Summer über je ein FR120N-Modul.

- D1 Drehzahl: Lichtmaschine W → D1, Motormasse → D1-; Leitungssicherung nahe
  Lichtmaschine. OFFEN: W-Pegel/Frequenz, Sicherungswert und LP-Jumper am Boot.
- D2 Öldruck: Schalter-Signalleitung → D2, D2- → Motorblock-Masse; original
  Volvo-Warnlampe bleibt parallel. Der einpolige Schalter schaltet gegen
  Motorblock-Masse. OFFEN: D2-Pegel messen und Jumper danach festlegen.
- D3 Motortemperatur-Alarm: Schalter-Signalleitung → D3, D3- →
  Motorblock-Masse. OFFEN: Pull-up/Pull-down-Jumper per Pegelmessung am Boot.
- D4 Abgastemperatur: Schaltkontakt → galvanisch getrennter D4. OFFEN:
  Kontaktanschlüsse, Massebezug, Schaltzustand und möglicher Leckstrom prüfen.
- Optokoppler-Hardwarestand 13.11.2026: Tatsächlich geliefertes HALJIA
  PC817-4-Kanal-Modul als HY-M154/BUCCK-817-4-Typ identifiziert.
  Eingänge IN1/G bis IN4/G auf der 12-V-Signalseite, Ausgänge V1/G bis
  V4/G als Open Collector. Gelbe Jumper CH1–CH3 für galvanische Trennung
  entfernt; 12-V-Minus der Eingangsseite NICHT mit HALMET-GND verbinden.
  CH1 Rauchmelder: V1 → GPIO34; CH2 Bilge: V2 → GPIO35;
  CH3 Alarm-Quittiertaster: V3 → GPIO39; jeweiliges Ausgangs-G → HALMET-GND.
  Je externer 10-kOhm-PULL-UP von GPIO34/35/39 nach HALMET 3V3.
  CH4 Reserve, nicht beschalten und keine Funktion zuweisen.
  Bilge: +12 V → Bilgenkontakt → IN2, G neben IN2 → 12-V-Minus.
  Quittiertaster: +12 V → Taster → IN3, G neben IN3 → 12-V-Minus.
  Eingang inaktiv / Kontakt offen → GPIO HIGH; Eingang aktiv / Kontakt
  geschlossen → GPIO LOW. Aktive Hardwarelogik ist damit ACTIVE LOW.
  Rauchmelder selbst bleibt vorerst unbeschaltet und ungetestet.
  Die frühere DFR0913-/PNP-ACTIVE-HIGH- und 10-kOhm-Pull-down-Festlegung
  ist verworfen. GPIO35 LOW = BILGE aktiv und GPIO39/VN LOW =
  Quittiertaster gedrückt sind real bestätigt. Rauch / GPIO34 LOW =
  FIRE aktiv bleibt NICHT hardwareverifiziert.
  Diese Iteration ändert ausschließlich Dokumentation.
- Diesel: 150 l, zweipoliger massefreier Widerstandsgeber zwischen A1 und A1-,
  CCS EIN mit interner 10-mA-Konstantstromquelle. OFFEN: tatsächlichen
  Geberwiderstand bis maximal ca. 300 Ohm bestätigen und kalibrieren.
- Frischwasser: 150 l, VOTRONIC-Geber direkt an A2; weiß → abgesicherte 12 V,
  braun → A2-, grün → A2; CCS AUS. Angegebene Elektrodendaten: weiß 7–32 V,
  braun Versorgung-Minus, grün analog 0–2,2 V, 4–7 mA, Dauerbetrieb;
  VOTRONIC-Anzeige nicht erforderlich. OFFEN: Farbbelegung und Signalspannung
  für das konkrete Modell anhand der offiziellen Unterlage verifizieren.
- Umgebung: Adafruit BME280, Product ID 2652, Temperatur/Feuchte/Luftdruck;
  **REAL HARDWARE VERIFIED** auf I2C `0x77`. VIN → HALMET I2C 3V3,
  GND → HALMET I2C GND, SDI (= SDA) → GPIO21, SCK (= SCL) → GPIO22
  am vorhandenen I2C-Bus. 3Vo, SDO und CS unbelegt; keine 12-V-Versorgung.
- NMEA 2000 bleibt am vorhandenen HALMET-Bus; kein eigenes N2K-Kabel zum
  DISPLAY. OFFEN: tatsächliche Bus-Topologie und Terminierung prüfen; keine
  zusätzlichen Abschlusswiderstände ohne diese Prüfung.
- Ausgänge: zwei FR120N-MOSFET-Module, **REAL HARDWARE VERIFIED**.
  GPIO13 / Aufdruck „13“ → erstes FR120N PWM → Tasterbeleuchtung;
  GPIO14 / Aufdruck „14“ → zweites FR120N PWM → Summer.
  Je HALMET-GND → FR120N GND, 12 V+ → Last +, Last - → FR120N LOAD,
  FR120N Last-Minus → Bordnetz-Minus. 3,3-V-Ansteuerung real getestet,
  HIGH = EIN, LOW = AUS; Low-Side, statisches EIN/AUS, kein PWM-Betrieb.
  YYNMOS-4 und zweites PC817-Board als Ausgangstreiber verworfen.
  OFFEN: konkrete Beleuchtung/Strom und Sicherungswerte.

## Verbindliche Arbeitsregeln

- Simulation darf niemals Fachlogik oder Produktverhalten bestimmen. Funktionen
  grundsätzlich für reale Daten entwickeln; keine Fake-Rohwerte in die
  Produktivlogik einbauen.
- Keine konkurrierende Sensoraufbereitung oder autoritative Kalibrierung im
  DISPLAY. Das DISPLAY bedient den Kalibrierprozess; HALMET entscheidet und
  speichert fachliche Kalibrierwerte.
- NMEA-2000-PGNs und deren Interpretation bleiben HALMET-intern. Das DISPLAY
  soll normalisierte Daten erhalten und keine PGNs kennen müssen.
- Vorhandene HALMET- und SensESP-Funktionen bevorzugen und vor Neuentwicklung
  prüfen.
- Keine Schnittstellenprotokolle, Pinbelegungen oder Hardwareannahmen erfinden.
  Offene Punkte zunächst dokumentieren.
- Keine Änderungen am DISPLAY-Projekt und keine Änderungen außerhalb des
  jeweils konkret beauftragten Scopes. Keine ungefragten Features,
  Refactorings oder Architekturänderungen.

## Historischer Software-Meilenstein 18.10.2026

Die folgenden Angaben sind der damalige Stand. Aktuelle Schnittstellen-/
Hardwareplanungsentscheidungen und Seegang stehen oben beziehungsweise
im führenden Gesamtvertrag; historische Negativaussagen haben keinen Vorrang.

- `Measurement<T>` unterscheidet VALID, INVALID, UNAVAILABLE und STALE mit
  monotonem Datenalter. Initiale Zahlen sind keine gültigen Messungen.
- PCNT/Frequency-RPM mit gültiger Null bei regulär gemessenen Nullimpulsen,
  persistenter Faktor-/Referenzkalibrierung, Motorlauf und Motorstunden.
- Gemeinsame Vierpunkt-Tankkalibrierung für Diesel und Frischwasser, jeweils
  150 l Vorgabekapazität, getrennte Persistenz; reale ADC-Anbindung noch offen.
- PGN 127505 ist produktiv angebunden: Diesel Instance 0/Fuel/150 l und
  Frischwasser Instance 1/Fresh Water/150 l, nur kalibriert und VALID/endlicher
  Prozentwert. Ohne reale gültige Werte bleibt der Versand inaktiv.
- Normalisierter N2K-Empfang für Position, UTC/Offset, Wind, Außenumwelt und
  Motion; erste gültige Quelle je Datengruppe bis Neustart gebunden.
- Historisch war UART elektrisch vorgesehen; maßgeblich ist jetzt Modbus
  RTU / RS-485 wie oben. Der uncommittierte Entwurf ist kein freigegebener
  Registervertrag und keine hardwareverifizierte Verbindung.
- Keine automatische Quellenumschaltung und keine Sea-State-/Wellenberechnung.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Gezielte
Compile-Prüfungen und der schnelle Build waren erfolgreich; Laufzeit-Assertions
der Paket-/Integrationstests wurden nicht ausgeführt. Der vollständige
`pio run -e halmet_espidf`-Build war am 18.10.2026 erfolgreich.
Die dokumentierten Hardwarezuordnungen sind nicht physisch verifiziert.
Reale Klemme W, Tankgeber/Kalibrierwerte, N2K-Quellen/Precision-9,
Alarm-/Treiberverdrahtung, Lasten und RS-485-Verbindung bleiben ungeprüft.
Details und offene Arbeiten stehen in `docs/project/CURRENT_STATE.md`.
