# Systemarchitektur

## Projektgrenze

Das System besteht aus zwei eigenständigen Firmware-Projekten:

- **HALMET:** direkte Sensorik, NMEA 2000, Hardware-I/O, Datenqualität und
  autoritative Kalibrierung.
- **DISPLAY:** Waveshare-Display, HMI, Darstellung, Graphen, Historie,
  Wetterinterpretation und Benutzerinteraktion.

```text
Direkte Sensoren ─┐
                  ├─> HALMET <─ Modbus RTU / RS-485 ─> DISPLAY
NMEA 2000 ────────┘       ^               │
                          └── Befehlsanforderungen ──┘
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
Gemeinsame Verantwortungs- und Schnittstellenentscheidungen sowie der einzige
führende Modbus-Registervertrag werden manuell und kontrolliert in
[`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md) dokumentiert. DISPLAY verweist
auf dieselbe Datei; keine zweite Registertabelle. Es gibt keine automatische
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

## Verbindliche HALMET↔DISPLAY-Schnittstelle – 25.10.2026

- Modbus RTU über 2-Draht-RS-485; DISPLAY Master/Client, HALMET Slave/Server 1,
  19200 Baud, 8 Datenbits, gerade Parität, 1 Stoppbit (8E1).
- Keine Broadcast-Befehle oder eigene Frame-/CRC-/ACK-Struktur; ausschließlich
  Modbus-Standardfunktionen und eine gepflegte Modbus-Bibliothek.
- Bestätigt: integrierter Waveshare-7B-RS-485-Port, GPIO16 TX / GPIO15 RX,
  automatische hardwareseitige Richtung und schaltbare 120-Ohm-Terminierung.
- HALMET benötigt einen externen 3,3-V-RS-485-Transceiver.
  TX GPIO17 / RX GPIO16 / DE/RE GPIO32 sind nur Implementierungsentwurf.
  Vollständige Boardbelegung und Hardwareeignung sind noch nicht freigegeben.
- Die direkte TTL-Verbindung mit DISPLAY GPIO43/GPIO44 und 115200/8N1 ist
  ausdrücklich überholt; RS-485 ist nicht mehr nur Fallback.
- Getrennte Versorgung bleibt erhalten; keine 3,3-V- oder 5-V-Versorgung
  zwischen den Boards, HALMET versorgt DISPLAY nicht.
- NMEA 2000 bleibt am HALMET. DISPLAY erhält nur benötigte normalisierte Daten
  für Anzeige, Speicherung oder Berechnungen, keine rohen N2K-Telegramme.

Einzige führende Vertragsdatei:
[`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md). Die Registermap dort ist
**STATUS: DRAFT – NICHT IMPLEMENTIERUNGSVERBINDLICH**. Uncommittierter
Modbus-Code ist ein Entwurf, keine freigegebene Verbindung. Ohne echtes
Alarmbackend muss ALARM_ACK REJECTED liefern; kein simulierter Erfolg.
Diese Dokumentationsänderung verändert keine Firmware oder Fachlogik.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.**
