# HALMET – Arbeitsstand für programmierende Agenten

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

## Verbindlicher HALMET↔DISPLAY-Vertrag – 25.10.2026

- Einzige führende Source of Truth:
  [docs/project/DISPLAY_INTERFACE.md](docs/project/DISPLAY_INTERFACE.md).
  Keine parallel gepflegten Registerdefinitionen im DISPLAY.
- Modbus RTU über 2-Draht-RS-485; DISPLAY = Master/Client,
  HALMET = Slave/Server, Adresse 1; 19200 Baud, 8 Datenbits, gerade Parität,
  1 Stoppbit (8E1). Keine Broadcast-Befehle.
- Keine eigene Frame-, CRC- oder ACK-Struktur. Nur Modbus-Standardfunktionen
  und eine gepflegte Modbus-Bibliothek verwenden.
- Bestätigt: integrierter Waveshare-7B-RS-485-Port, GPIO16 TX / GPIO15 RX,
  hardwareseitig automatische Richtung, schaltbare 120-Ohm-Terminierung.
- HALMET benötigt einen externen 3,3-V-RS-485-Transceiver. TX GPIO17,
  RX GPIO16 und DE/RE GPIO32 sind nur Implementierungsentwurf, nicht gegen
  die vollständige Boardbelegung oder auf Hardware freigegeben.
- Frühere direkte TTL-Verbindung, DISPLAY GPIO43/GPIO44, 115200/8N1 und
  RS-485 nur als Fallback sind ausdrücklich überholt.
- Beide Boards behalten ihre eigene Versorgung; HALMET versorgt DISPLAY nicht.
  Keine 3,3-V- oder 5-V-Versorgungsleitung zwischen den Boards.
- NMEA 2000 bleibt am HALMET. DISPLAY erhält nur normalisierte Daten für
  Anzeige, Speicherung oder Berechnungen, keine rohen N2K-Telegramme.
- Registermap im führenden Vertrag:
  **STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH**.
  Ohne echtes HALMET-Alarmbackend darf ALARM_ACK nur REJECTED liefern,
  niemals simulierten Erfolg.
- Uncommittierter Modbus-Entwurf vorhanden; diese Konsolidierung ändert nur
  Dokumentation, keine Firmware. Kein Build/Test und keine Hardwareabnahme.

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

## Software-Meilenstein 18.10.2026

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
Reale Klemme W, Tankgeber/Kalibrierwerte, N2K-Quellen/Precision-9, Alarmhardware,
Buzzer, beleuchteter Quittiertaster und DISPLAY-UART sind noch nicht verifiziert.
Details und offene Arbeiten stehen in `docs/project/CURRENT_STATE.md`.
