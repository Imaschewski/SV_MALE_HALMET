# Aktueller Projektstand

Stand: 18.10.2026 – akzeptierter Software-Meilenstein.
Dokumentationsnachtrag: verbindlicher physischer HALMET↔DISPLAY-Vertrag
vom 25.10.2026; kein neuer Implementierungs- oder Hardwareprüfstand.

**SOFTWARE BUILD-VERIFIZIERT != HARDWARE-VERIFIZIERT.**
Keine reale Hardware- oder NMEA-2000-Verifikation, kein Flashen.

## Basis und Prüfstatus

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

## Implementiert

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

## Abgrenzung und offene reale Integration

- Reale Klemme W: Signalpegel, Eingangsaufbereitung und Kalibrierfaktor prüfen.
- Reale Diesel-/Frischwassergeber, elektrische Eignung und reale vier
  Kalibrierwerte prüfen; neue Tankobjekte noch ohne reale ADC-Anbindung.
  Alte ADS1115-/Signal-K-/OLED-Beispiele sind keine validierte Tankintegration.
- Reale NMEA-2000-Quellen, PGNs, Quellenbindung und Busausgabe prüfen;
  Precision-9-Datenqualität und Eignung von Roll/Pitch/Yaw/Heave offen.
- Direkte Alarmhardware, Polarität/Schutz, Buzzer-Treiber und beleuchteter
  Quittiertaster offen; vorhandene Beispiele sind keine fertige SV-Malé-
  Alarmimplementierung.
- HALMET-DISPLAY-Protokoll und UART-Implementierung fehlen. Verbindlich seit
  25.10.2026: ca. 1 m, direkte bidirektionale 3,3-V-TTL-UART,
  HALMET GPIO17 / TX → DISPLAY UART RX / GPIO44,
  HALMET GPIO16 / RX ← DISPLAY UART TX / GPIO43,
  HALMET GND ↔ DISPLAY GND; TX/RX gekreuzt.
  115200 Baud, 8 Datenbits, keine Parität, 1 Stoppbit, kein Hardware-Flow-Control.
  Kein RS-485 im aktuellen Aufbau, keine zusätzliche galvanische Trennung;
  RS-485 nur Fallback bei realen EMV-/Störproblemen.
  Keine 3,3-V- oder 5-V-Versorgung zwischen den Boards; HALMET versorgt
  DISPLAY nicht. Beide haben eigene Versorgung, DISPLAY über den vorhandenen
  12-V→5-V-Wandler. UART-Signalpegel ausschließlich 3,3 V.
  Reale Verbindung noch nicht getestet. Der konkrete Nachrichten-/Framevertrag
  wird als nächster gemeinsamer Schnittstellenvertrag separat definiert.
  Vollständiger Vertrag: [`DISPLAY_INTERFACE.md`](DISPLAY_INTERFACE.md).
- Sensoren + NMEA 2000 → HALMET → UART → DISPLAY;
  DISPLAY → UART → HALMET für Alarmquittierungsanforderungen,
  Kalibrierbefehle und Kalibrierwerte, später weitere ausdrücklich definierte
  Steuerbefehle. HALMET bleibt Single Source of Truth für Sensorik,
  Kalibrierung, Validität und Alarmzustände. NMEA 2000 bleibt am HALMET;
  DISPLAY wird nicht zusätzlich direkt mit NMEA 2000 verbunden.
- Keine Sea-State-/Wellenberechnung; eigene IMU nur später bei Bedarf.
  Konkrete direkte Umweltsensorik und weitere elektrische I/O-Details offen.
- DISPLAY bleibt getrennt und unverändert; HALMET bleibt autoritativ.

## Historie

`main` wurde direkt auf `upstream/main` aufgebaut. `master` und
`legacy-local-snapshot` sichern unverändert den früheren lokalen Snapshot
`8972d7f13d90d7c50038dd94fcec472a6807e4f7`; der Dokumentationsstash bleibt
erhalten. Kein `origin`, kein Push. Der Meilenstein-Commit dokumentiert
Software, keine Hardwarefreigabe.
