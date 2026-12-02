# xiaoBreezeGSflat

FANET-/FLARM-/ADS-L-Bodenstation fuer **Seeed XIAO ESP32S3 mit Wio-SX1262-Kit**
und **Waveshare 7.5inch e-Paper HAT V2**, schwarz/weiss, 800 x 480 Pixel
(RPI-EINK75, EAN 5904422338558).

Die native ESP-IDF-Firmware basiert auf **BreezedudeGS V0.7.4**
(`9e2ab9ba8a34e1f5aa7be83f7d4a61e6ceca29c0`). Dessen Weboberflaeche,
Passwortschutz, Netzwerkfunktionen, Funkprotokolle, Statistiken, Repeater und
Sensor-OTA-Gateway bleiben erhalten. Hinzu kommen Displayeinstellungen und
Wettervorhersage. **Die urspruenglichen Bodenstations-Firmwareupdates sind
gesperrt**, damit keine Heltec-Firmware das XIAO ueberschreibt.

**Status:** Software-Build und Tests ersetzen keinen Versuch am echten Board.
Verdrahtung, Displayrevision, Funkempfang und Stromversorgung muessen am
angeschlossenen Geraet kontrolliert werden. Kein Kollisionswarner und keine
Flugwetterberatung.

## USB flashen

Die GitHub Action **XIAO ESP-IDF firmware** erzeugt das ZIP-Artefakt
**xiao-flat-USB-firmware**. Daraus nur die Datei
**`xiao-flat-all-in-one.bin`** als Komplettimage verwenden:

1. Board ueber ein USB-Datenkabel anschliessen. Falls noetig BOOT halten,
   RESET kurz druecken und BOOT wieder loslassen.
2. Einen ESP-Web-Flasher in Chrome oder Edge oeffnen, zum Beispiel
   https://espressif.github.io/esptool-js/ .
3. Verbinden, **`xiao-flat-all-in-one.bin` bei Adresse `0x0`** auswaehlen und
   flashen; anschliessend neu starten.

Die Datei ist 8 MiB gross und enthaelt Bootloader, Partitionstabelle,
Boot-Auswahl, Anwendung und Web-Dateisystem. **`0x0` gilt ausschliesslich fuer
dieses Komplettimage, nicht fuer eine einzelne Anwendungsdatei.**
`SHA256SUMS` dient zur Pruefung der heruntergeladenen Datei.

Die Umstellung von Arduino auf ESP-IDF aendert die Flash-Aufteilung.
**Vorher Einstellungen exportieren; beim ersten Umstieg den gesamten Flash
loeschen und danach neu einrichten.** Ein kompletter Flash-Reset loescht
WLAN-Zugang, Passwortschutz, Displayfavoriten und Sensor-Firmwarecache.
Ein vorhandener Arduino-Sketch ist keine aktuelle Firmware mehr; der alte
Stand bleibt in der Git-Historie erhalten.

Nach einer Neueinrichtung: WLAN **`BD-Groundstation`**, Standardpasswort
**`configureme`**, Weboberflaeche normalerweise **http://192.168.4.1/**.
WLAN-Zugang, Stationsname, Hoehe sowie exakte Laengen-/Breitenkoordinaten
eintragen. Danach AP- und Zugriffs-Passwoerter aendern.
BOOT beim Start setzt die Stations- und Displayeinstellungen zurueck.

## Anschliessen

Nur **3,3 V**, gemeinsame Masse und kurze Leitungen verwenden.
Der Raspberry-Pi-HAT wird ueber Leitungen verbunden, nicht auf den XIAO gesteckt.

| E-Paper Driver HAT | XIAO-Anschluss | GPIO |
|---|---|---|
| VCC | 3V3 | - |
| GND | GND | - |
| CLK | D0 | 1 |
| DIN / MOSI | D1 | 2 |
| CS | D3 | 4 |
| DC | D4 | 5 |
| RST | D5 | 6 |
| BUSY | D7 / RX | 44 |

Der Funk bleibt auf SPI2: SCK 7, MISO 8, MOSI 9, CS 41, RESET 42, DIO1 39,
BUSY 40, RXEN 38; TCXO ueber DIO3 mit **1,8 V**, RF-Schalter ueber DIO2.
Das Display besitzt einen eigenen SPI3-Bus. USB ist die serielle Schnittstelle:
UART0 darf GPIO44 nicht als RX beanspruchen. GPIO43 ist wegen des ROM-UART-TX
**kein geeigneter Ersatz fuer BUSY**.

Die LED auf GPIO21 ist aktiv LOW. Eine Heltec-Batteriespannungsmessung gibt
es auf diesem Board nicht; deren Bedienelemente sind deaktiviert.

## Display

- Nordorientiertes Radar mit automatischem Reichweitenwechsel, benannten
  Gleitschirmen und Flugzeugsymbolen; rechts adaptive Pilotenliste mit Seitenwechsel.
- **Gleitschirme am Boden werden bei FANET und FLARM als Fussgaenger dargestellt.**
  Explizites FANET-Walking funktioniert auch ohne zuvor empfangenen Flugzeugtyp.
  FANET-Bodenpakete enthalten keinen Flugzeugtyp; ein zuvor erkannter Typ bleibt
  deshalb erhalten. Ein unbekanntes Bodenobjekt wird nicht als Flugzeug erfunden.
- Flugspuren zeigen ausschliesslich die **letzten drei Minuten** gemessener
  Positionen, mit ungefaehr zehn Sekunden Abstand zwischen gespeicherten Punkten.
  Empfangsluecken innerhalb dieses Fensters werden geradlinig verbunden;
  diese Verbindung ist keine Messung des tatsaechlichen Flugwegs.
  Aeltere Punkte und Luecken ueber drei Minuten werden nie verbunden.
  Beim Landen endet die Flugspur.
- **Drei Minuten ohne neue Positionsmeldung:** Ziel verschwindet aus Radar
  und Pilotenliste, auch als Favorit. Ein neuer Empfang bringt es zurueck.
  Die sichtbare Umsetzung erfolgt beim naechsten Display-Refresh.
- Wetterstationen stehen bei Pilotenempfang kompakt links oben. Ohne Piloten
  werden sie gross angezeigt, eine einzelne Station nutzt die ganze Flaeche.
  Mehrere Stationen erhalten angepasste Kacheln und gegebenenfalls Seiten.
  Messwerte werden nach 15 Minuten ohne Empfang entfernt.
- Ohne Piloten wechseln Wetterstationen und Vorhersage etwa alle 30 Sekunden.
  Ohne Piloten und Wetterstationen erscheint nur die Vorhersage.
- Aktualisierung etwa alle zehn Sekunden; regelmaessiger Vollrefresh gegen
  Geisterbilder. Eine Bildschirmaktualisierung dauert mehrere Sekunden.
  Fehlendes BUSY-Signal fuehrt zu einem begrenzten Fehler statt einer Endlosschleife.

Unter **Settings / E-Paper / Radar** kann das Display abgeschaltet werden
(das letzte E-Paper-Bild bleibt physikalisch sichtbar). Dort sind sechs
geordnete Favoriten moeglich: `FANET:ABC123`, `FLARM:ABC123`, `ADSL:ABC123`,
sechsstellige Hex-Adresse oder exakter empfangener Name, plus optionaler Alias.
Nur empfangene, aktuelle Favoriten werden oben festgehalten. Danach folgen
die uebrigen Ziele. Die Einstellungen werden getrennt in NVS gespeichert,
sind im Konfigurationsexport enthalten und benutzen den originalen Passwortschutz.

## Dreitagesvorhersage

Standort sind die gespeicherten GPS-Koordinaten der Bodenstation, nicht der
Browserstandort. Die Station benoetigt Internet und eine gueltige NTP-Uhrzeit.
HTTPS prueft das Serverzertifikat ueber das ESP-IDF-Zertifikatsbuendel.

**ICON-D2 reicht nur bis 48 Stunden.** Pro Stunde wird ein vollstaendiger
ICON-D2-Datensatz bevorzugt, fehlende Stunden kommen aus **ICON-EU**.
Jeder Tag zeigt eindeutig `ICON-D2`, `ICON-EU` oder `ICON-D2 + ICON-EU`.
Die drei lokalen Kalendertage zeigen Minimum/Maximum der Temperatur,
Niederschlagssumme, Wind-/Boeen-Maxima und ein gezeichnetes Wettersymbol.
Unvollstaendige Tagesabdeckung, fehlende Daten, Abruffehler und veraltete
Vorhersagen werden nicht durch erfundene Nullwerte ersetzt.

Abruf normalerweise stuendlich, bei Fehlern fruehestens nach fuenf Minuten;
nach Ortswechsel oder erneuter WLAN-Verbindung frueher. Bei abgeschaltetem
Display erfolgen keine neuen Abrufe. Nach drei Stunden gilt der Cache als
veraltet; Daten fuer einen vorherigen Stationsstandort werden nicht angezeigt.

Daten: **DWD / Open-Meteo**, CC BY 4.0, https://open-meteo.com/en/docs/dwd-api .
Die kostenlose API ist fuer nichtkommerzielle Nutzung vorgesehen.

## Selbst bauen

ESP-IDF **v5.5.6**, Ziel `esp32s3`, 8-MB-Flash. Das Projekt waehlt die
XIAO-Defaults und `partitions_xiao.csv` automatisch.

```sh
idf.py build
python tools/merge_firmware.py
python -m unittest discover -s tests
node --check www/app.js
```

Der Bildspeicher benoetigt 48.000 Bytes. Wenn verfuegbar wird octales PSRAM
benutzt; der Rueckfall auf internen RAM wird protokolliert. Funk, Display und
Wetterabruf besitzen getrennte Tasks. Der Wetterabruf ist groessenbegrenzt.

## Herkunft und Lizenzen

Basis: Breezedude/BreezedudeGS, Tag V0.7.4. Die urspruengliche Lizenz
`LICENSE.txt` bleibt gueltig. Adafruit GFX 1.12.4 liegt unter BSD-Lizenz
(`components/gfx/license.txt`); lediglich die unbenutzte BusIO-Abhaengigkeit
wurde aus dem Header entfernt. Der Waveshare-V2-Treiber stammt aus
waveshareteam/e-Paper, Stand `d28b3c4cfc78eef1c6cd6e6e3013654e449d2864`,
MIT-Lizenztext im Quellkopf; angepasst fuer ESP-IDF und begrenztes BUSY-Warten.
