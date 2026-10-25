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

- Boardabstand ca. 1 m; direkte bidirektionale 3,3-V-TTL-UART-Verbindung.
  Kein RS-485 im aktuellen Aufbau und keine zusätzliche galvanische Trennung.
  RS-485 ist nur Fallback bei realen EMV-/Störproblemen.
- HALMET GPIO17 / TX → DISPLAY UART RX / GPIO44.
- HALMET GPIO16 / RX ← DISPLAY UART TX / GPIO43.
- HALMET GND ↔ DISPLAY GND: TX/RX gekreuzt, gemeinsame Signalmasse.
- Keine 3,3-V- oder 5-V-Versorgung zwischen den Boards. HALMET versorgt
  DISPLAY nicht. DISPLAY besitzt eine eigene Versorgung über den vorhandenen
  12-V→5-V-Wandler; HALMET besitzt eine eigene Versorgung.
  UART-Signalpegel ausschließlich 3,3 V.
- UART: 115200 Baud, 8 Datenbits, keine Parität, 1 Stoppbit (8N1),
  kein Hardware-Flow-Control.
- Datenweg: Sensoren + NMEA 2000 → HALMET → UART → DISPLAY.
  Rückrichtung: DISPLAY → UART → HALMET, insbesondere für
  Alarmquittierungsanforderungen, Kalibrierbefehle und Kalibrierwerte;
  später weitere ausdrücklich definierte Steuerbefehle.
- NMEA 2000 bleibt am HALMET; DISPLAY erhält keine zusätzliche direkte
  NMEA-2000-Verbindung.
- Der konkrete Nachrichten-/Framevertrag wird als nächster gemeinsamer
  Schnittstellenvertrag separat definiert. Die physische Festlegung ist
  verbindlich, UART-Anbindung und Hardwareverifikation stehen weiterhin aus.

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
- UART war elektrisch vorgesehen; die verbindliche Präzisierung vom
  25.10.2026 steht oben. Noch kein Protokoll und keine UART-Anbindung.
- Keine automatische Quellenumschaltung und keine Sea-State-/Wellenberechnung.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.** Gezielte
Compile-Prüfungen und der schnelle Build waren erfolgreich; Laufzeit-Assertions
der Paket-/Integrationstests wurden nicht ausgeführt. Der vollständige
`pio run -e halmet_espidf`-Build war am 18.10.2026 erfolgreich.
Reale Klemme W, Tankgeber/Kalibrierwerte, N2K-Quellen/Precision-9, Alarmhardware,
Buzzer, beleuchteter Quittiertaster und DISPLAY-UART sind noch nicht verifiziert.
Details und offene Arbeiten stehen in `docs/project/CURRENT_STATE.md`.
