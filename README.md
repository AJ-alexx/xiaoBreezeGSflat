# xiao-breezeGS

FANET/OGN-Bodenstation fuer das **Seeed XIAO ESP32S3 + Wio-SX1262 Kit
(862-930 MHz)**. Die Firmware ersetzt den bisherigen Projektstand und basiert
neu auf [Breezedude/breezedudeGS](https://github.com/Breezedude/breezedudeGS),
Branch **`arduino`**, Commit `11fa9ceeb8d043680164cbf9206c873a64dda464`.
Die aktuelle `main`-Version des Originals verwendet ESP-IDF; hier wird bewusst
die Arduino-Basis verwendet.

Die Einstellungen verwenden das Kartenlayout aus **BreezedudeGS V0.7.4**
(`9e2ab9ba8a34e1f5aa7be83f7d4a61e6ceca29c0`), mit den hier vorhandenen
Arduino-Funktionen. WLAN und Stationsdaten werden getrennt gespeichert.
Nur in der ESP-IDF-Version vorhandene Funktionen sind sichtbar, aber gesperrt;
Akkuerfassung, Schlafmodus und automatische Heltec-Updates bleiben fuer dieses
XIAO-Kit deaktiviert.

Die FLARM-/ADS-L-Decoder und Manchester-Decodierung stammen aus V0.7.4.
Zusaetzlich prueft FLARM-V7 den entschluesselten Zeitstempel: Bei bis zu zwei
Sekunden Uhrzeitversatz werden die Nachbarsekunden untersucht. Passen mehrere
Zeitschluessel zu einer plausiblen Position, wird das Paket mit einer
Diagnosemeldung verworfen statt eine moeglicherweise falsche Position zu senden.
FLARM-V6 bleibt unveraendert. Uebernommen wurden FANET-Bodentracking-Onlineflags und
die OGN/APRS-Korrekturen dieser Version: Protokollkennung, Flugzeugtypen,
Datenschutzbits, Positionspraezision und UTC-Zeit. FANET-Bodenpositionen mit
Status **Walking** werden pro Absender hoechstens einmal pro Minute an OGN
weitergeleitet, ohne erfundene Hoehe. Andere Bodenstatus bleiben lokal.
Fuer FLARM/ADS-L wird kein kuenstlicher SNR-Wert gesendet, da diese Arduino-Basis
keine Rauschbodenmessung bereitstellt. Funkparameter, Empfangszeitfenster und
XIAO-TCXO/RF-Schalter bleiben unveraendert; RadioLib-8-/ESP-IDF-Treiber werden
nicht in die Arduino-Basis kopiert. **FAMP ist nicht enthalten.**

**Nur einen Sketch kopieren und flashen:**
[`arduino/xiao_breezeGS/xiao_breezeGS.ino`](arduino/xiao_breezeGS/xiao_breezeGS.ino).
Er enthaelt den gesamten Code und die Weboberflaeche. Keine weiteren
Sketch-Dateien, kein PlatformIO, kein LittleFS-Plugin und kein separater
Dateisystem-Upload sind erforderlich.

## Arduino IDE

1. Arduino IDE 2 installieren. Im Boardverwalter **esp32 by Espressif Systems,
   Version 2.0.17**, installieren. Falls das Paket nicht angeboten wird, unter
   Einstellungen diese zusaetzliche Boardverwalter-URL eintragen:
   `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`.
2. Im Bibliotheksverwalter folgende Bibliotheken installieren; die angegebenen
   Versionen verwenden, insbesondere **nicht RadioLib 8**:

   | Bibliothek | Version |
   |---|---|
   | RadioLib | 7.1.1 |
   | Time | 1.6.1 |
   | ESPAsyncWebServer | 3.7.9 |
   | AsyncTCP | 3.4.5 |
   | ArduinoJson | 7.4.2 |

   WiFi, SPI, Preferences, LittleFS, DNSServer und HTTPClient gehoeren bereits
   zum ESP32-Boardpaket. Bluetooth wird von dieser Bodenstation nicht verwendet.
3. Die oben verlinkte `.ino`-Datei oeffnen, **Raw** waehlen und den **gesamten
   Inhalt** in einen neuen Arduino-Sketch kopieren. Als `xiao_breezeGS` speichern.
   Keine alten Sketch-Tabs oder andere Projektdateien hinzufuegen.
4. Unter Werkzeuge einstellen:

   | Einstellung | Wert |
   |---|---|
   | Board | **XIAO_ESP32S3** |
   | Flash Size | **8MB (64Mb)** |
   | Partition Scheme | **Default with spiffs (3MB APP/1.5MB SPIFFS)** |
   | USB Mode | **Hardware CDC and JTAG** |
   | USB CDC On Boot | **Enabled** |
   | Flash Mode | **QIO 80MHz** |
   | PSRAM | **Disabled** (nicht erforderlich) |
   | Port | USB-Port des XIAO |

5. Eine passende **868-MHz-Antenne anschliessen**, das zusammengesteckte Kit
   ueber USB verbinden und **Hochladen** anklicken. Wird es nicht erkannt:
   BOOT gedrueckt halten, Reset kurz druecken, BOOT loslassen und den neu
   erschienenen Port auswaehlen. Nach dem Upload BOOT loslassen und Reset
   druecken. BOOT nicht beim normalen Start gedrueckt halten, ausser zum
   Zuruecksetzen der Einstellungen.

Beim ersten Start formatiert die Firmware eine unformatierte
Dateisystempartition und installiert die eingebaute Weboberflaeche automatisch.
Bei einer geaenderten Weboberflaeche wird sie beim naechsten Start erneuert.
Bestehende WLAN- und Stationsdaten in NVS werden dabei nicht geloescht; nach
dem Austausch alter Firmware diese Einstellungen kontrollieren.
Ein falsches Partitionsschema wird gemeldet, **nicht** automatisch umgeschrieben.

## Einrichtung

Mit dem WLAN **BD-Groundstation**, Passwort **configureme**, verbinden und
**http://192.168.4.1/** oeffnen. Eigenes WLAN, Stationsname, genaue Position und
Hoehe eintragen. APRS/OGN und Breezedude-Weiterleitung erst nach korrekter
Einrichtung einschalten. Fuer die Diagnose den seriellen Monitor mit
**115200 Baud** verwenden.

Zum Zuruecksetzen: Reset kurz druecken, unmittelbar danach die **BOOT-Taste
(GPIO0)** etwa eine Sekunde gedrueckt halten. Die aktive LOW-LED auf GPIO21
bestaetigt das Zuruecksetzen. Gemeint ist die BOOT-Taste des XIAO, nicht eine
eventuell vorhandene Taste der Erweiterungsplatine.

## Hardwareanpassung

Das Wio-Modul wird mit dem vorgesehenen Board-to-Board-Stecker des Kits
verbunden; keine alternative SPI-Verdrahtung erforderlich.

| Signal | XIAO-GPIO |
|---|---:|
| SCK / MISO / MOSI | **7 / 8 / 9** |
| NSS / RESET | **41 / 42** |
| DIO1 / BUSY | **39 / 40** |
| RXEN / RF-Switch | **38** |
| Status-LED, aktiv LOW | **21** |
| BOOT-Taste, aktiv LOW | **0** |

Der SX1262 verwendet **1,8 V TCXO ueber DIO3**, den DIO2-RF-Schalter und
zusaetzlich GPIO38 als RXEN. Diese Einstellung bleibt auch beim Wechsel
zwischen LoRa und FSK erhalten. Die FANET-Funkparameter der Basis bleiben
**868,2 MHz, SF7, 250 kHz, CR 4/5, Syncwort 0xF1**.
Die Belegung entspricht der
[Meshtastic-XIAO-Variante](https://github.com/meshtastic/firmware/blob/master/variants/esp32s3/seeed_xiao_s3/variant.h)
fuer SPI, SX1262, TCXO und RXEN sowie den
[Arduino-XIAO-Pins](https://github.com/espressif/arduino-esp32/blob/2.0.17/variants/XIAO_ESP32S3/pins_arduino.h)
fuer SPI und LED.

Erhalten sind FANET-Empfang, OGN/APRS, Breezedude-Weiterleitung, Weboberflaeche,
optionaler FLARM/ADS-L-Empfang und LoRa-Updates/Remote-Konfiguration der
Breezedude-Sensoren. Das Kit wird damit **nicht zu einem Meshtastic-Knoten**;
die Meshtastic-Firmware wird durch diese Bodenstationsfirmware ersetzt.

Das XIAO hat keinen eingebauten Batteriespannungsteiler. Batteriespannung,
Unterspannungsschutz und der daran gekoppelte Schlafmodus sind deshalb
deaktiviert; es werden keine erfundenen Batteriewerte angezeigt.
**Automatische Heltec-Firmwareupdates sind gesperrt**, damit sie die
XIAO-Anpassung nicht ueberschreiben. Aktualisierungen erfolgen mit diesem
Arduino-Sketch oder dessen ueber die Arduino IDE exportierter App-Binaerdatei
ueber den manuellen Web-Updater. Keine Heltec- oder ESP-IDF-Binaerdateien verwenden.

## Entwicklung

`src/` enthaelt die angepasste Arduino-Quellbasis, `www/` die Weboberflaeche.
Nach Aenderungen den Einzel-Sketch mit Python 3 neu erzeugen:

```sh
python tools/build_sketch.py
python -m unittest discover -s tests
arduino-cli compile \
  --fqbn esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,FlashSize=8M,PartitionScheme=default_8MB,PSRAM=disabled \
  arduino/xiao_breezeGS
```

Der Generator bettet gzip-Webdateien reproduzierbar ein. Die benoetigten
Vorwaertsdeklarationen und die Trennung gleichnamiger privater Decoder-Helfer
sind fuer die Zusammenfuehrung in einen Arduino-Sketch erforderlich.
Die kompilierte Firmware ist nicht am realen Kit hardwaregetestet.

## Lizenz

Copyright 2025 Breezedude. **CC BY-NC 4.0, nur nichtkommerzielle Nutzung**,
siehe [LICENSE.txt](LICENSE.txt). Die XIAO-Anpassungen werden unter denselben
Bedingungen bereitgestellt. Kommerzielle Nutzung erfordert eine separate
Genehmigung des Rechteinhabers. Upstream-Herkunft und Aenderungen sind oben
dokumentiert.
