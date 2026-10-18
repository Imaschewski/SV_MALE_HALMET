# Aktueller Projektstand

Stand: 18.10.2026 – akzeptierter Software-Meilenstein.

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
- HALMET-DISPLAY-Protokoll und UART-Implementierung fehlen. Festgelegt sind
  GPIO17 TX → DISPLAY RX, GPIO16 RX ← DISPLAY TX, direkte TTL-UART mit
  gemeinsamer GND, separate DISPLAY-Versorgung über vorhandenen 12→5-V-Wandler,
  kein zusätzlicher UART-Isolator. Reale Verbindung noch nicht getestet.
- Keine Sea-State-/Wellenberechnung; eigene IMU nur später bei Bedarf.
  Konkrete direkte Umweltsensorik und weitere elektrische I/O-Details offen.
- DISPLAY bleibt getrennt und unverändert; HALMET bleibt autoritativ.

## Historie

`main` wurde direkt auf `upstream/main` aufgebaut. `master` und
`legacy-local-snapshot` sichern unverändert den früheren lokalen Snapshot
`8972d7f13d90d7c50038dd94fcec472a6807e4f7`; der Dokumentationsstash bleibt
erhalten. Kein `origin`, kein Push. Der Meilenstein-Commit dokumentiert
Software, keine Hardwarefreigabe.
