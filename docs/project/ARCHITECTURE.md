# Systemarchitektur

## Projektgrenze

Das System besteht aus zwei eigenständigen Firmware-Projekten:

- **HALMET:** direkte Sensorik, NMEA 2000, Hardware-I/O, Datenqualität und
  autoritative Kalibrierung.
- **DISPLAY:** Waveshare-Display, HMI, Darstellung, Graphen, Historie,
  Wetterinterpretation und Benutzerinteraktion.

```text
Direkte Sensoren ─┐
                  ├─> HALMET ──UART──> DISPLAY
NMEA 2000 ────────┘       ^               │
                          └────UART───────┘
                 Alarmquittierungsanforderungen,
                 Kalibrierbefehle und Kalibrierwerte
```

HALMET ist die Single Source of Truth für Sensorik, Kalibrierung, Validität und
Alarmzustände. NMEA 2000 bleibt am HALMET; DISPLAY wird nicht zusätzlich direkt
mit NMEA 2000 verbunden. Das
DISPLAY zeigt HALMET-Daten an und kann Bedienhandlungen bzw. Kalibrierwerte an
HALMET übermitteln; es führt keine konkurrierende fachliche Sensoraufbereitung
oder autoritative Kalibrierung aus. Spätere weitere Steuerbefehle müssen
ausdrücklich definiert werden.

## Projektwissen

HALMET- und DISPLAY-Implementierungsdetails bleiben im jeweiligen Projekt.
Gemeinsame Verantwortungs- und Schnittstellenentscheidungen werden manuell und
kontrolliert in `DISPLAY_INTERFACE.md` dokumentiert. Es gibt keine automatische
Synchronisation und keinen Austausch kompletter Quellcodebestände.

## Implementierter Software-Datenweg

- `Measurement<T>` trägt Wert, VALID/INVALID/UNAVAILABLE/STALE und Zeitpunkt der
  letzten gültigen Aktualisierung. Datenalter beruht auf monotoner Laufzeit,
  nicht auf UTC. Eine echte numerische Null ist gültig möglich.
- Klemme-W-Pfad: `DigitalInputPcntCounter` → `Frequency` → Roh-RPM →
  persistenter Kalibrierfaktor → kalibrierte RPM → Motorlauf/Motorstunden.
  Regulär gemessene Nullimpulse ergeben gültige 0 RPM; Motorstunden pausieren.
- `CalibratedTank` verwendet SensESP `CurveInterpolator` für beide Tanks.
  Diesel und Frischwasser besitzen getrennte Kalibrierung/Persistenz und je
  150 l Vorgabekapazität. Vier streng monotone Rohwerte werden auf
  C, C−40, C−80 und 0 l abgebildet, abschnittsweise interpoliert und außerhalb
  des Bereichs begrenzt. Die reale ADC-Zuordnung ist noch nicht angebunden.
- Ein gemeinsamer 2,5-s-Event-Loop-Callback erzeugt PGN 127505 aus kalibrierten
  Prozent-Measurements: Diesel Instance 0/Fuel/150 l, Frischwasser Instance
  1/Fresh Water/150 l. Nur VALID und endlich, unmittelbar auf 0–100 % begrenzt;
  kein Ersatzwert. Die alte Beispiel-Tank-PGN-Anbindung ist ersetzt.
- Der vorhandene N2K-Message-Handler speist einen schlanken Empfänger für
  Position, UTC/Offset, Wind, Außenumwelt und Attitude/Heave. Empfangene
  Einheiten werden auf Grad, m/s, Pa, °C, %, Meter und UTC-Tagesbezug
  normalisiert. Erste gültige Quelle je Gruppe bleibt bis Neustart gebunden;
  keine automatische Umschaltung. Heave nur bei tatsächlichem Empfang vom
  gebundenen Motion-Sender, keine Seegangsberechnung.

## Verbindliche physische HALMET↔DISPLAY-Schnittstelle – 25.10.2026

- Boardabstand ca. 1 m; direkte bidirektionale 3,3-V-TTL-UART-Verbindung.
- Kein RS-485 im aktuellen Aufbau, keine zusätzliche galvanische Trennung.
  RS-485 nur als Fallback bei realen EMV-/Störproblemen.
- HALMET GPIO17 / TX → DISPLAY UART RX / GPIO44.
- HALMET GPIO16 / RX ← DISPLAY UART TX / GPIO43.
- HALMET GND ↔ DISPLAY GND; TX/RX gekreuzt, gemeinsame Signalmasse.
- Keine 3,3-V- oder 5-V-Versorgung zwischen den Boards; HALMET versorgt
  DISPLAY nicht. DISPLAY besitzt eine eigene Versorgung über den vorhandenen
  12-V→5-V-Wandler; HALMET besitzt eine eigene Versorgung.
  UART-Signalpegel ausschließlich 3,3 V.
- UART: 115200 Baud, 8 Datenbits, keine Parität, 1 Stoppbit (8N1),
  kein Hardware-Flow-Control.

Der konkrete Nachrichten-/Framevertrag wird als nächster gemeinsamer
Schnittstellenvertrag separat definiert. Protokoll und UART-Implementierung
fehlen weiterhin. Der gemeinsame Vertrag steht in
[`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md).

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.**
