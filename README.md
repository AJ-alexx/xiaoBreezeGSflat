# xiaoBreezeGSflat

**Bedienung und Einstellungen:** [Benutzeranleitung mit Beispielbildern](docs/benutzeranleitung.md).
Auch als [PDF zum Herunterladen](docs/benutzeranleitung.pdf) verfuegbar.
Kurz erklaert fuer die fertige Station: WLAN-Menue, Displayseiten,
Seiten-Taster und ntfy-Nachrichten mit kopierbaren Beispielen.
Ohne Anschlussplaene, Pinbelegung oder Programmierhinweise.

Die folgenden Abschnitte dokumentieren Aufbau, Installation und Entwicklung.

FANET-/FLARM-/ADS-L-Bodenstation fuer **Seeed XIAO ESP32S3 mit Wio-SX1262-Kit**
und **Waveshare 7.5inch e-Paper HAT V2**, schwarz/weiss, 800 x 480 Pixel
(RPI-EINK75, EAN 5904422338558).

Die native ESP-IDF-Firmware **0.7.5-flat.16** basiert auf **BreezedudeGS V0.7.5**
(`f77df242e3c498f6623de4eb54af2fa484f45d65`). Dessen Weboberflaeche,
Passwortschutz, Netzwerkfunktionen, Funkprotokolle, Statistiken, Repeater und
Sensor-OTA-Gateway bleiben erhalten. Hinzu kommen Displayeinstellungen und
Wettervorhersage und Wolkenverteilung.
**Die urspruenglichen Bodenstations-Firmwareupdates sind
gesperrt**, damit keine Heltec-Firmware das XIAO ueberschreibt.

**Status:** Software-Build und Tests ersetzen keinen Versuch am echten Board.
Verdrahtung, Displayrevision, Funkempfang und Stromversorgung muessen am
angeschlossenen Geraet kontrolliert werden. Kein Kollisionswarner und keine
Flugwetterberatung.

## Update auf 0.7.5

Uebernommen sind die Speicher- und Task-Optimierungen, der neue NTP-Client,
gemeinsamer FLARM-/ADS-L-Empfang nach EU-Zeitplan, Hoehen ueber Meeresspiegel,
strengere FLARM-Zeitpruefung und die schnelleren Sensor-Updates ueber LoRa.
Das Upstream-Release ist als **Beta** gekennzeichnet.

Radar, Dreiminuten-Flugspuren, Protokoll-/Zielfilter, Favoriten mit
Identitaetsverknuepfung, zwoelf SVG-Widgets, ICON-Vorhersage, ntfy,
Passwortschutz und Konfigurationsexport bleiben erhalten. Die bestehenden
NVS-Formate und die XIAO-Partitionstabelle sind unveraendert. Die feste
Pinbelegung mit LED GPIO21, BOOT GPIO0 und Display-BUSY GPIO44 wird nicht
durch die neue Upstream-Board-Erkennung ersetzt. Originale
Bodenstations-Updates bleiben gesperrt; Sensor-Updates bleiben verfuegbar.

**Achtung beim Installieren:** Das USB-Komplettimage enthaelt weiterhin leere
Datenpartitionen und loescht die gespeicherten Einstellungen. Vor dem Flashen
eine entsperrte Konfigurationssicherung exportieren und danach wiederherstellen.
Der Codeabgleich selbst loescht keine Einstellungen auf einem Geraet.

## USB flashen

**Im USB-Komplettimage enthalten:** Das Radar verwendet keinen Kartenhintergrund mehr.
Karten werden nur fuer sichtbare OGN-Favoritenseiten geladen und danach
freigegeben.

Das fertig gebaute [USB-Komplettimage](firmware/usb/xiao-flat-all-in-one.bin)
mit Vorwaerts-/Rueckwaertsblaettern ueber GPIO3/GPIO43 und Rueckkehr zur
Automatik durch langes Halten beider Tasterrichtungen liegt direkt im
Repository unter `firmware/usb/`. Das Radar behaelt seinen automatischen Massstab
ohne Kartenhintergrund. Die einzelnen OGN-Favoritenseiten zeigen
OpenStreetMap-Hintergruende mit duennen Kartenlinien und kraeftigen
Pilotensymbolen; nicht mehr benoetigter Kartenspeicher wird freigegeben.
Neu auftauchende Favoriten unterbrechen auch eine manuelle Seite; danach kann
wieder fest geblaettert werden.
Enthalten sind die zusammengefassten,
uebersichtlicheren Favoriten-/Widget-Editoren ohne sichtbare Einheiten-/
Zeitzonenauswahl sowie Wolkenschichten ohne ungefaehre Hoehenangaben.
Stationsuebersicht, Uhrseite, ntfy und die bisherigen Funktionen bleiben erhalten.
Im GitHub-Dateifenster **Download raw file** verwenden; die passende
[SHA256-Pruefsumme](firmware/usb/SHA256SUMS) liegt daneben. Dieses Image wurde
mit ESP-IDF 5.5.6 als Firmware **0.7.5-flat.16** aus Quellcommit
`65bb11a32c8d2860a352cae98e8027b3c7e5662a` gebaut und ist noch nicht
am Board getestet. Der ntfy-Task hat fuer die unveraenderte
Stack-Sicherheitspruefung mit 20 Prozent Reserve jetzt 9 statt 8 KiB Stack.
Der Live-Abruf der OSM-Kacheln wurde mit diesem Image nicht geprueft.
TLS verwendet PSRAM; CPU-Power-Down im Light Sleep ist
deaktiviert, normales automatisches Light Sleep bleibt aktiviert.
Stack-Budgets, Partitionsgroessen, Komplettimage und Pruefsumme wurden
geprueft. Fuer diesen PSRAM-Build fehlt weiterhin eine kalibrierte Messung
des internen Heaps am XIAO; das ist kein Nachweis fuer RAM-Sicherheit am Geraet.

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
loeschen und danach neu einrichten.** Jedes Flashen des Komplettimages loescht
WLAN-Zugang, Passwortschutz, Displayfavoriten und Sensor-Firmwarecache.
Ein vorhandener Arduino-Sketch ist keine aktuelle Firmware mehr; der alte
Stand bleibt in der Git-Historie erhalten.

Nach einer Neueinrichtung: WLAN **`BD-Groundstation`**, Standardpasswort
**`configureme`**, Weboberflaeche normalerweise **http://192.168.4.1/**.
WLAN-Zugang, Stationsname, Hoehe sowie exakte Laengen-/Breitenkoordinaten
eintragen. Danach AP- und Zugriffs-Passwoerter aendern.
BOOT beim Start setzt die Stations- und Displayeinstellungen zurueck.

**WLAN sichtbar, Browser meldet "Verbindung verweigert":** Im seriellen
USB-Monitor mit 115200 Baud nach RESET die Startausgabe pruefen.
`httpd_start failed: ESP_ERR_HTTPD_TASK` zusammen mit
`SPI transfer failed: ESP_ERR_NO_MEM` weist auf fehlenden internen RAM hin,
auch wenn mehrere MiB PSRAM frei sind. Die XIAO-Konfiguration legt normale
Heap-Allokationen bevorzugt in PSRAM ab und reserviert 64 KiB internen RAM
fuer Task-Stacks und DMA. Nach einem Firmware-Build mit diesen Einstellungen
das neue Komplettimage flashen; dabei werden gespeicherte Einstellungen
geloescht. Ein erfolgreicher Webserver-Start meldet `web server up`.
Die Displaymeldung zu WLAN, Uhrzeit und Stationskoordinaten verhindert
den Zugriff auf das WLAN-Menue nicht.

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

### Optionaler Seiten-Taster

Einen Schliesser-Taster zwischen **D2 / GPIO3 und GND** anschliessen.
Der Eingang verwendet den internen Pull-up und wird entprellt;
der Taster verbindet nur nach GND. GPIO3 ist ein ESP32-S3-Strapping-Pin: den Taster
beim Einschalten oder Reset nicht gedrueckt halten. BOOT auf GPIO0 behaelt
seine bisherigen Funktionen.

Fuer beide Blaetterrichtungen einen beidseitig federnden
**(Ein)-Aus-(Ein)-Taster** verwenden. COM anhand des Datenblatts oder mit
einem Durchgangspruefer bestimmen, nicht nach der Lage der Loetanschluesse.
Vor dem Verdrahten die Versorgung trennen:

![Verdrahtung von E-Paper und Seiten-Taster mit optionalen Pull-ups](docs/images/bedienung-verdrahtung.png)

```text
D2 / GPIO3 --------------------- Kontakt A (vorwaerts)
GND ---------------------------- COM
D6 / GPIO43 ----[ 1 kOhm ]------- Kontakt B (rueckwaerts)
```

In Mittelstellung sind beide Kontakte offen. Beide Eingaenge verwenden
interne Pull-ups und wecken aus Light Sleep auf. Optional kann an jedem
GPIO ein **10-kOhm-Pull-up nach 3,3 V** bleiben oder ergaenzt werden;
an GPIO43 liegt dessen Anschluss auf der GPIO-Seite des 1-kOhm-Widerstands.
Niemals 5 V anschliessen. Der **1-kOhm-Serienwiderstand ist erforderlich**:
GPIO43 sendet beim Start ROM-UART-Ausgaben und darf dabei nicht direkt
auf Masse kurzgeschlossen werden. GPIO3 beim Einschalten/Reset freilassen.
Ohne zweiten Kontakt funktioniert der bisherige Vorwaerts-Taster weiter.
**Fuer 0.7.5-flat.16 ist keine Aenderung der Verdrahtung erforderlich.**
Die Favoriten-Unterbrechung wird ausschliesslich per Software entschieden.

Ein kurzer Druck blaettert beim Loslassen genau eine Seite weiter und
haelt diese als Daueransicht fest; Kontakt B blaettert eine Seite zurueck.
Am Anfang und Ende wird umlaufend weitergeblaettert. Manuell sind das Radar auch ohne Ziele
und alle konfigurierten Widget-, Wetter- und OGN-Favoritenseiten
erreichbar, auch waehrend Funkempfang. Die Daten werden weiter aktualisiert;
automatische Listen-/Teilseitenwechsel pausieren ebenfalls.
**Egal welchen Kontakt laenger als drei Sekunden gedrueckt halten** schaltet schon waehrend
des Haltens zur Automatik zurueck; beim Loslassen wird nicht weitergeblaettert.
Die Automatik behaelt unabhaengig von der letzten Tasterrichtung immer
ihre bisherige Vorwaerts-Reihenfolge bei.
Bei frischen passenden Funkzielen oder OGN-Favoriten wechseln ausschliesslich
Radar (falls Funkziele vorhanden) und die einzelnen frischen OGN-Favoritenkarten
im eingestellten Seitenintervall. Ohne diese Ziele gilt der normale automatische
Wechsel zwischen Widgets, Wetter/Wolken und Uhr.

Ein **neu empfangener Funkfavorit** oder **neu sichtbarer OGN-Favorit** schaltet
ohne Abwarten des Seitenintervalls auf das Radar bzw. dessen Favoritenkarte,
auch von einer manuell fixierten Uhr- oder anderen Seite. Anschliessend gilt
der automatische Radar-/OGN-Umlauf. Ein kurzer Tastendruck fixiert wieder
die selbst gewaehlte Seite. Weitere Positionsmeldungen bereits sichtbarer
Piloten unterbrechen diese Auswahl nicht; erst ein weiterer neu auftauchender
Favorit oder ein nach Ablauf erneut sichtbarer Favorit loest wieder einen Wechsel aus.
Neue Funkpiloten ohne Favoriteneintrag unterbrechen eine manuell fixierte
Widget-, Uhr- oder andere Seite nicht. Sie bleiben im Radar sichtbar und
aktivieren in der Automatik weiterhin den Radar-/OGN-Umlauf.
Gleichzeitiges manuelles Blaettern hat Vorrang. Verschwinden alle frischen Ziele,
kehrt die Automatik zum normalen Seitenwechsel zurueck, sofern nicht inzwischen
wieder manuell eine Seite fixiert wurde. Die dreiminuetige Gueltigkeit der
Positionen bleibt unveraendert; ein ausbleibendes einzelnes Paket beendet
den Empfangsmodus nicht sofort.
Auch von einer sichtbaren ntfy-Seite blaettert ein kurzer Tastendruck weiter;
die aktuelle Nachricht bleibt danach ausgeblendet. Eine neue Nachricht
oder die Rueckkehr zur Automatik zeigt ntfy wieder, sofern die Nachricht
noch aktiv ist. Nach Neustart startet die
Automatik; geaenderte Seitenkonfigurationen koennen die manuelle Auswahl
aendern. Auch ohne angeschlossenen Taster gilt die Radar-/OGN-Prioritaet.
Das E-Paper braucht mehrere Sekunden pro Aktualisierung; Tastendruecke
waehrend eines Refreshs werden fuer die naechste Ansicht gesammelt.

Die **Stationsuebersicht** ist die letzte Seite im manuellen Umlauf,
direkt vor dem Radar, und erscheint **nie im automatischen Seitenwechsel**.
Sie zeigt WLAN-Name, Verbindung, RSSI und IP, Stations-AP, Firmware,
Standort, Versorgung und Schlafplan sowie die eingeschalteten Funkprotokolle,
deren letzte Paket-Signalwerte, Flugziele und empfangene Wetterstationen.
Displayfilter, Zeitprofil, Widgets, Vorhersage, Hintergrund und
Weiterleitungseinstellungen werden ebenfalls angezeigt; keine Passwoerter
oder Zugriffstoken. Flugziele zaehlen vor den Displayfiltern fuer drei Minuten,
verknuepfte Identitaeten einmal; Protokollzahlen koennen dasselbe Ziel enthalten.
Wetterstationen gelten fuer 15 Minuten als empfangen. Signalwerte beziehen
sich auf das letzte gueltige Paket je Protokoll, nicht auf die Funkreichweite;
ohne Paket in den letzten drei Minuten erscheint `--`. Die Seite wird auch
als manuelle Daueransicht weiter aktualisiert.

## Display

Unter **Settings / Display / Uhrseite anzeigen** laesst sich eine
Uhrseite ein- oder ausblenden; danach **Display speichern** waehlen.
Sie zeigt eine grosse analoge Uhr links sowie digitale Ortszeit (`HH:MM`)
und Datum (`TT.MM.JJJJ`) rechts, ohne Kopf-/Fusszeile oder weitere Beschriftung.
Aktiviert erscheint sie automatisch im Seitenumlauf und ist auch manuell
erreichbar. Radar bei Flugzielen und ntfy behalten ihren Vorrang.
Die Uhr verwendet die Stationszeitzone mit Sommer-/Winterzeit und wird
minutenweise aktualisiert; ohne gueltige Uhrzeit erscheinen Platzhalter
und keine Zeiger. Bei bestehenden Einstellungen und nach einem frischen
Flash ist die Uhrseite zunaechst aus, damit der bisherige Umlauf gleich bleibt.

- Nordorientiertes Radar mit automatischem Reichweitenwechsel, benannten
  Gleitschirmen und Flugzeugsymbolen; rechts adaptive Pilotenliste mit Seitenwechsel.
- Der zweite und vierte Entfernungskreis zeigen ihren Radius ab Bodenstation
  lesbar in Metern oder Kilometern; die Beschriftung folgt dem Autozoom.
- Gleiche Funkadressen werden ueber FANET, FLARM und ADS-L hinweg als **ein Pilot**
  dargestellt, mit der neuesten Position und gemeinsamer Flugspur.
  Unterschiedliche Adressen lassen sich ueber einen gemeinsamen Favoriten verknuepfen:
  `FANET:ABC123,FLARM:DEF456,ADSL:123456`.
  Name oder raeumliche Naehe allein fuehren nicht zur Zusammenfassung.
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
- Auf dem E-Paper ersetzen Internet-Widgets von Breezedude die empfangenen
  FANET-Wetterstationen. Deren Empfang, Weiterleitung und originale WLAN-Ansicht
  einschliesslich Luftfeuchte bleiben unveraendert.
- Ohne zum Displayfilter passende Ziele wechseln die konfigurierten Widgetseiten
  und optional Wetterbericht und
  Wolkenverteilung; standardmaessig alle 30 Sekunden.
- Aktualisierung etwa alle zehn Sekunden; regelmaessiger Vollrefresh gegen
  Geisterbilder. Eine Bildschirmaktualisierung dauert mehrere Sekunden.
  Fehlendes BUSY-Signal fuehrt zu einem begrenzten Fehler statt einer Endlosschleife.

Unter **Settings / Display** kann das Display abgeschaltet werden
(das letzte E-Paper-Bild bleibt physikalisch sichtbar). Der manuell eingebbare
Displaytitel gilt fuer Radar und Widgetseiten; leer bedeutet Stationsname.
Die Wetterseiten haben feste Ueberschriften: **Wetterbericht**
und **Wolkenverteilung**.
Umlaute, scharfes S und Gradzeichen werden als echte Glyphen dargestellt.
**Display-Hintergrund** waehlt **Weiss**, **Schwarz** oder **Im Wechsel** mit
kontrastierender Schrift fuer alle E-Paper-Seiten. Weiss und Schwarz bleiben
fest; Im Wechsel startet weiss und merkt Seitenwechsel fuer den naechsten
regulaeren Vollrefresh vor. Der automatische Vollrefresh erfolgt fruehestens
nach 180 Sekunden, nicht bei jeder Datenaktualisierung oder jedem Seitenwechsel.
Dazwischen verwendet die unterstuetzte V2-Revision Teilrefreshs; der Panel-Treiber
schaltet nach jedem Refresh die Hochspannung ab, ohne den RAM per Tiefschlaf zu
loeschen. Eine unveraenderte Nachricht wird spaetestens nach 24 Stunden erneuert.
Manuelles Aendern des Hintergrundmodus und Neustart koennen sofort einen Vollrefresh
ausloesen. Dies folgt den [Waveshare-Hinweisen](https://www.waveshare.com/wiki/7.5inch_e-Paper_HAT_Manual)
zu Teilrefresh, regelmaessigem Vollrefresh und abgeschalteter Panel-Spannung.
Eine Lebensdauer- oder Hardwaregarantie ist damit nicht verbunden.
Vorhandene feste Einstellungen
bleiben beim Laden erhalten. Ab **0.7.5-flat.5** bleibt die gewaehlte
Farbe auch beim Wechsel zwischen Voll- und Teilrefresh erhalten; eine
zusaetzliche Invertierung beim Teilrefresh ist entfernt. Das kurze Blinken
waehrend des Vollrefresh bleibt normal und ist kein Ansichtswechsel.
**Wetterbericht-Ansicht** waehlt ein Symbol pro Tag mit Winddaten, drei Symbole
fuer morgens/mittags/abends oder beide Ansichten im Wechsel. Beide zeigen
Windrichtung, Grundwind und Boeen um 08:00, 12:00 und 18:00 Ortszeit.
Der Wechsel nutzt die konfigurierte Seitenwechselzeit; Radar hat weiter Vorrang.

FANET, FLARM und ADS-L sind einzeln oder beliebig kombiniert waehlbar.
Bei Mehrprotokoll-Piloten werden nur die ausgewaehlten Funkquellen zur Anzeige
herangezogen. Gleitschirme, Flieger/andere Luftfahrzeuge, Fussgaenger und sonstige
Bodenziele lassen sich ebenfalls unabhaengig auswaehlen. Gelandete Gleitschirme
zaehlen als Fussgaenger, andere bekannte Luftfahrzeuge bleiben Flieger.
**Nur Favoriten anzeigen** schliesst alle nicht favorisierten Ziele aus;
ohne eingetragene Favoriten erscheinen in diesem Modus keine Ziele.
Das ausgewaehlte Internet-Widget in der **Radaransicht** besitzt einen eigenen
Schalter; die eigenstaendigen Widgetseiten bleiben davon unabhaengig.
Alle Filter gelten gleichzeitig fuer Radar und Displayliste und aendern weder
Funkempfang noch Weiterleitung oder die originalen WLAN-Tabellen.
Keine ausgewaehlte Funkquelle oder Zielart bedeutet keine angezeigten Funkziele.

Dort sind sechs
geordnete Favoriten moeglich: `FANET:ABC123`, `FLARM:ABC123`, `ADSL:ABC123`,
sechsstellige Hex-Adresse oder exakter empfangener Name, plus optionaler Alias.
Mehrere Adressen desselben Piloten koennen in einem Feld kommagetrennt stehen,
hoechstens eine Adresse pro Protokoll.
Nur empfangene, aktuelle Favoriten werden oben festgehalten. Danach folgen
die uebrigen Ziele. Mit Radar-Widget stehen vier Listenplaetze zur Verfuegung;
bei vier oder mehr Favoriten blaettert die gesamte priorisierte Liste,
damit kein Ziel dauerhaft unsichtbar bleibt. Die Einstellungen werden getrennt in NVS gespeichert,
sind im Konfigurationsexport enthalten und benutzen den originalen Passwortschutz.

Pro Favorit ist optional **OGN fuer diesen Piloten abfragen** einstellbar.
Der Schalter steht direkt im jeweiligen Favoritenbereich.
Dazu das exakte OGN-Rufzeichen (`FNTABC123`, `FLRABC123`,
`ICAABC123` oder `OGNABC123`) angeben, nicht nur den Pilotennamen.
Die reine Empfangsverbindung zu `aprs.glidernet.org:14580` filtert diese Geraete
und funktioniert unabhaengig vom OGN-Uplink. Frische eigene Funkdaten haben
Vorrang, auch wenn Displayfilter sie ausblenden. OGN-Ziele werden nicht in das
Radar oder die Funk-/Weiterleitungstabellen eingespeist.

Jeder frische OGN-Favorit hat eine eigene Karte mit hervorgehobener Position,
Name, **letzter gemeldeter Hoehe in Metern MSL**, Meldungsalter, Koordinaten und
ausdruecklich gemeldetem Flug-/Bodenstatus.
Fehlende Hoehe bleibt `--`; ohne eindeutige Flugstatusmeldung erscheint
**Flugstatus unbekannt**. Geschwindigkeit oder Steigen werden nicht zu einem
Flug-/Bodenstatus umgedeutet. Ohne neue Positionsmeldung bleibt der Eintrag
bis zu **drei Minuten ab Messzeit** sichtbar; dann verschwindet er. Nicht
empfangene Favoriten und geschuetzte OGN-Identitaeten erscheinen nicht im Automatikumlauf.
Bei lokalen Piloten steht die Liste rechts unten, bei mehreren OGN-Favoriten
in Dreiergruppen. Ein eingerichtetes Radar-Widget wechselt dort mit der Liste
im eingestellten Seitenintervall. Der Hauptumlauf wechselt zwischen Radar und
den einzelnen frischen OGN-Karten, nicht zwischen normalen Wetter-/Widgetseiten.
Manuell bleiben alle konfigurierten Favoriten erreichbar; nach Ablauf werden
alte Positionen und Hoehen ausgeblendet, statt sie als aktuell darzustellen.

**Radar und Karten:** Das Radar zeigt Ziele, Entfernungskreise und frische Spuren
ohne Kartenhintergrund und ohne Kartenabrufe. Sein Massstab passt sich weiterhin
automatisch an. Nur die OGN-Favoritenseiten verwenden OpenStreetMap-Karten;
deren Kartenlinien werden duenn und aufgehellt gezeichnet.
Karten benoetigen Internet und eine gueltige NTP-Uhrzeit. Es werden nur Kacheln
der gerade angezeigten Seite geladen, mit HTTPS-Zertifikatspruefung,
HTTP-Cachevorgaben und einem begrenzten PSRAM-Cache (maximal 64 Kacheln).
Beim Wechsel auf eine Seite ohne Karte, bei einer eingeblendeten Nachricht
oder beim Abschalten des Displays wird die fertige Kartenansicht freigegeben.
Der Kartendienst gibt auch alle Kachelbilder frei, sobald ein laufender
Kachelabruf sicher beendet ist, sonst beim naechsten Durchlauf (etwa eine Sekunde).
Beim erneuten Oeffnen werden benoetigte Kacheln neu geladen.
Kein Offline-Kartenversprechen.
Lade-, Netzwerk- und Speicherfehler erscheinen im Display; Radarziele und
OGN-Koordinaten bleiben ohne Kartenabruf nutzbar. Die oeffentlichen
OpenStreetMap-Kachelserver sind ein externer Dienst ohne Verfuegbarkeitsgarantie.
Kartendaten: OpenStreetMap-Mitwirkende, https://www.openstreetmap.org/copyright;
Kacheln: https://tile.openstreetmap.org/.

Format und Hoehenbezug folgen der
[offiziellen OGN-Protokollbeschreibung](https://github.com/glidernet/ogn-aprs-protocol/blob/main/Publishing_to_OGN.md).
Der Online-Status bedeutet eine frische Positionsmeldung, keine garantierte
Dauerverbindung und keine exakte Position in diesem Moment.

## Wetterstation widgets

Unter **Display / Wetterstation widgets** sind **zwoelf unabhaengige Eintraege**
moeglich. Jeder hat seine eigene Stations-ID, Ansicht mit/ohne Verlauf und
mit/ohne Windrose, Rueckschau
(30-360 Minuten in 30er-Schritten), Einheit (km/h, kt, m/s) und IANA-Zeitzone.
Alle Widgets mit eingetragener ID erscheinen automatisch im Seitenwechsel;
ein zusaetzlicher Seiten-Haken entfaellt. Alle IDs sind anfangs leer; Beispielstationen
sind nicht fest in der Firmware hinterlegt. `47800` und `w47800` sind gleichwertig.

Ein bestimmter Eintrag kann rechts unten im Radar stehen. Die Pilotenliste
darueber blaettert, das Radar bleibt bei passenden Piloten dauerhaft sichtbar.
Ohne angezeigte Piloten erscheinen alle eingetragenen Widgets einzeln nacheinander
oder als Kacheln mit **bis zu vier Widgets je Seite**. Zwoelf Stationen ergeben
damit zwoelf Einzel- oder drei Kachelseiten. Der Wetterseiten-Schalter aktiviert
zusaetzlich den Wetterbericht und die Wolkenseite. Bei beiden
Wetterbericht-Ansichten sind es insgesamt drei statt zwei Wetterseiten.
**Display-Seitenwechsel** steht direkt in den Display-Einstellungen zur Auswahl:
10 bis 120 Sekunden in 10er-Schritten, standardmaessig 30 Sekunden. Die Auswahl
gilt fuer Widget-, Wetter- und Wolkenseiten ohne angezeigte Piloten; die
schonende Vollrefresh-Taktung ist davon unabhaengig.
Sind keine Widget-IDs eingetragen und ist der Wetterbericht ausgeschaltet, erscheint ein expliziter
Konfigurationshinweis statt einer unerwuenschten Ersatzseite.

Die Firmware laedt die originalen SVGs von `https://breezedude.de/widget/ID.svg`
ueber zertifikatsgeprueftes HTTPS und rendert sie mit eingebetteter Schrift.
Verlauf, Mittelwind, staerkste Boee und Windpfeile bleiben erhalten; Farben
werden nur in Flaechen fuer das Schwarz-Weiss-Panel gerastert. Schrift und
Zahlen bleiben durchgehend schwarz, Rahmen und Balkenkonturen sind schwarze
Linien. Die Ansicht ohne Verlauf blendet Zeitbalken lokal aus; Zeitraumwerte
und eine gegebenenfalls ausgewaehlte Windrose bleiben erhalten. Mausinfos/Links sind dort nicht
bedienbar. Internet, NTP-Uhrzeit und ausreichend freier **PSRAM** sind erforderlich.
Ein konfiguriertes, verwendetes Widget wird hoechstens einmal pro Minute geladen;
bei Fehlern folgt der naechste Versuch nach fuenf Minuten. Datenverbrauch
steigt mit der Widgetanzahl. Fehler und Cache-Alter werden sichtbar angezeigt,
ein mehr als 15 Minuten alter Abruf wird als **VERALTET** markiert.
Bei ausgeschaltetem Display erfolgen keine neuen Abrufe.

Die SVGs sind auf 256 KiB und begrenzte Elementanzahl/Verschachtelung beschraenkt.
Es werden ausschliesslich die fest eingestellten Breezedude-URLs abgerufen;
fremde eingebettete Bilder, Skripte und externe SVG-Ressourcen sind nicht erlaubt.
Der Widgetabruf folgt bis zu drei HTTPS-Weiterleitungen (301/302/303/307/308).
Zertifikatspruefung, SVG-Groessenlimit und das gemeinsame 30-Sekunden-Zeitlimit
bleiben aktiv; Weiterleitungen auf unverschluesseltes HTTP werden abgelehnt.
Die urspruenglichen Displayfavoriten und Filter aus NVS-Version 1/2 bleiben
beim Laden erhalten; die Widgets starten dabei unkonfiguriert.
NVS-Version 4 erhaelt auch die Widgeteinstellungen aus Version 3.
Bestehende Einstellungen und aeltere Web-Sicherungen verwenden als Standard
weiterhin Weiss und drei Wettersymbole pro Tag.

## Dreitagesvorhersage

Standort sind die gespeicherten GPS-Koordinaten der Bodenstation, nicht der
Browserstandort. Die Station benoetigt Internet und eine gueltige NTP-Uhrzeit.
HTTPS prueft das Serverzertifikat ueber das ESP-IDF-Zertifikatsbuendel.

**ICON-D2 reicht nur bis 48 Stunden.** Pro Stunde wird ein vollstaendiger
ICON-D2-Datensatz bevorzugt, fehlende Stunden kommen aus **ICON-EU**.
Jeder Tag zeigt eindeutig `ICON-D2`, `ICON-EU` oder `ICON-D2 + ICON-EU`.
Die drei lokalen Kalendertage zeigen Minimum/Maximum der Temperatur,
Niederschlagssumme und Wind-/Boeen-Maxima. Darunter stehen pro Tag drei
getrennte Abschnitte fuer morgens (08:00), mittags (12:00) und abends (18:00)
in Ortszeit, jeweils mit **eigenem Wettersymbol und Wettertext**
(zum Beispiel Nebel / Sonnig / Bedeckt). Dazu kommen Herkunftsrichtung als
Himmelsrichtung und Gradzahl, ein Pfeil in Stroemungsrichtung und **Grundwind/Boeen** in km/h
(zum Beispiel `3/10`), jeweils **10 m ueber Grund**.
Fehlende Windrichtungen werden nicht als Nordwind dargestellt; wenn noetig
stammen Richtung und Geschwindigkeit gemeinsam aus ICON-EU.
Unvollstaendige Tagesabdeckung, fehlende Daten, Abruffehler und veraltete
Vorhersagen werden nicht durch erfundene Nullwerte ersetzt.

Abruf normalerweise stuendlich, bei Fehlern fruehestens nach fuenf Minuten;
nach Ortswechsel oder erneuter WLAN-Verbindung frueher. Bei abgeschaltetem
Display erfolgen keine neuen Abrufe. Nach drei Stunden gilt der Cache als
veraltet; Daten fuer einen vorherigen Stationsstandort werden nicht angezeigt.

### Wolkenverteilung

Die bisherigen Thermik- und Sichtseiten entfallen. Es werden keine eigene
Thermikhöhe und keine Modellsichtweite mehr berechnet oder abgerufen.

Das Wolkendiagramm zeigt die Modellbedeckung in tiefen, mittleren und hohen
Schichten für 06/09/12/15/18/21 Uhr Ortszeit. Mehr Rasterpunkte in Schriftfarbe
bedeuten mehr Bedeckung, **nicht optische Dichte oder physische Schichtdicke**. Die drei
Schichten sind keine punktgenauen Höhenbereiche. Als grobe Orientierung nach
der [Open-Meteo-Definition](https://open-meteo.com/en/docs) stehen **tief: bis ca.
3 km**, **mittel: ca. 3-8 km**, **hoch: ab ca. 8 km** an den Schichten.
Das sind Modellbereiche, keine gemessenen Höhen am Standort. Es wird keine genaue
Wolkenuntergrenze erfunden; fehlende Schichten sind schraffiert und mit `?`
markiert; bekannte 0 % haben die Hintergrundfarbe, 100 % die Schriftfarbe.
Die Wolkenseite zeigt vor **12 Uhr Ortszeit heute**, ab **12 Uhr den Folgetag**.
Sie wechselt nicht durch drei Kalendertage. Die Wetterbericht-Ansichten bleiben
unverändert. Der vorhandene Wetterseiten-Schalter schaltet alle gemeinsam;
NVS-Format und bestehende Sicherungen bleiben unverändert. Radar und ntfy
behalten Vorrang. Kein Nachweis für fehlende Vereisung, Turbulenz oder Gewitter.

Daten: **DWD / Open-Meteo**, CC BY 4.0,
https://open-meteo.com/en/docs/dwd-api .
Die kostenlose API ist fuer nichtkommerzielle Nutzung vorgesehen.
Die Produktion und der Live-API-Test benutzen denselben URL-Builder und
denselben Antwortgrenzwert von 192 KiB. Antwortpuffer und JSON-Allokationen
bevorzugen PSRAM; Speicherfehler bleiben sichtbar.

## ntfy-Nachrichten

Unter **Settings / ntfy-Nachrichten** werden HTTPS-Server, Thema und ein
optionaler Zugriffstoken mit Lese-/Schreibberechtigung konfiguriert.
**ntfy speichern** speichert unabhaengig von WLAN und Display.

- `2.wechsel.Alles Gute Zum Geburtstag`: zwei Stunden, jeweils 15 Sekunden
  Nachricht und aktuelle normale Ansicht im Wechsel.
- `1,5.dauer.Dein Text`: ausschliesslich den Text fuer anderthalb Stunden.
- `Stopp`: normale Anzeige fortsetzen. `Hilfe`: Befehlsanleitung anfordern.

Die Station bestaetigt Befehle im selben Thema; markierte Rueckmeldungen
werden nicht erneut verarbeitet. Neue Texte ersetzen die vorherige Nachricht.
Neustart und erneutes Speichern der ntfy-Konfiguration beenden den Text;
alte Cache-Nachrichten werden nach dem Start nicht wiederholt.
Text maximal 1000 UTF-8-Bytes, schwarze Schrift auf weissem Grund.
Funkempfang und normale Ansichtsplanung laufen weiter.

Der Abruf verwendet kurze HTTPS-Polls mit Nachrichten-ID-Cursor und geprueftem
Serverzertifikat, normalerweise alle fuenf Sekunden. Fehler erscheinen in
der Statuszeile. Zugangsdaten sind in NVS gespeichert; der Token wird nur
entsperrten Websitzungen fuer die Sicherung ausgegeben.
Ein oeffentliches Thema ist kein Zugriffsschutz: Schreibberechtigte koennen
die Anzeige steuern. Geschuetztes Thema und WLAN-Zugriffsschutz verwenden.
Die [Benutzeranleitung](docs/benutzeranleitung.md#nachrichten-mit-ntfy-anzeigen)
enthaelt Einrichtung, Beispiele und Hinweise zu Schrift und Laufzeit.

## Selbst bauen

ESP-IDF **v5.5.6**, Ziel `esp32s3`, 8-MB-Flash. Das Projekt waehlt die
XIAO-Defaults und `partitions_xiao.csv` automatisch.

```sh
idf.py build
python tools/merge_firmware.py
git clone --depth 1 --branch v7.4.3 https://github.com/bblanchon/ArduinoJson.git host-deps/ArduinoJson
git clone --depth 1 --branch v3.5.0 --recurse-submodules https://github.com/sammycage/lunasvg.git host-deps/LunaSVG
python -m unittest discover -s tests
node --check www/app.js
```

Der Bildspeicher benoetigt 48.000 Bytes. Wenn verfuegbar wird octales PSRAM
benutzt; der Rueckfall auf internen RAM wird protokolliert. Funk, Display und
Vorhersageplanung, Widget-Rendering und ntfy besitzen getrennte Tasks; alle
ausgehenden HTTP-/HTTPS-Abrufe laufen nacheinander im gemeinsamen Netzwerk-Task.
Ein laufendes Sensor-Update verschiebt neue Abrufe dieser Zusatzdienste.
Die Widgets benoetigen
zusaetzlich bis zu etwa 2,7 MB PSRAM fuer zwoelf Bildcaches. Beim ersten Build
laedt CMake den festgelegten SVG-Renderer samt Untermodul aus GitHub.
Der Build prueft ausserdem die Stackbudgets einschliesslich der Zusatz-Tasks.
Die neue Heapbudget-Pruefung besitzt nur einen auf Heltec ohne PSRAM gemessenen
Startverbrauch. Bei diesem XIAO mit PSRAM meldet sie deshalb ausdruecklich ein
fehlendes kalibriertes Budget statt eine nicht zutreffende Speicherfreigabe.
Interner Heap und Stackreserven muessen am Geraet unter Last gemessen werden.

### TLS-Speicherfehler auf dem XIAO

TLS verwendet explizit **PSRAM** (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`).
Der ESP-IDF-Standard verwendet dagegen ausschliesslich internes RAM: Dadurch
kann `Dynamic Impl: alloc(16749 bytes) failed` trotz mehrerer MB freiem PSRAM
auftreten. Die Diagnose-Abrufe pruefen deshalb freien PSRAM und dessen groessten
zusammenhaengenden Block, nicht den freien Gesamtheap. Zertifikatspruefung
und die normale TLS-Empfangsgroesse bleiben unveraendert.

`CONFIG_PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP=n` vermeidet die zusaetzliche
DMA-faehige Retention-Allokation, die beim Start mit
`Failed to enable CPU power down during light sleep` scheitern kann.
DFS und automatisches Light Sleep bleiben aktiviert; lediglich das
zusaetzliche Abschalten der CPU-Stromdomaene entfaellt.
Eine bestehende `sdkconfig` uebernimmt geaenderte Defaults nicht automatisch.
Der Build bricht bei den alten Einstellungen frueh ab. Mit
`idf.py -DSDKCONFIG=sdkconfig.xiao-psram build` eine neue Konfiguration aus
den korrigierten Defaults erstellen; die bisherige `sdkconfig` bleibt erhalten.

Nach dem Flashen mindestens zwei Widget-Wiederholungen (mehr als zehn Minuten)
mit aktivem ntfy und Web-UI beobachten: keine TLS-Allokationsfehler,
Widget erfolgreich geladen und Funkempfang weiterhin aktiv.
Ein HTTP **401** der Breezedude-Diagnose ist dagegen eine separate
serverseitige Ablehnung des Geraeteschluessels; mehr RAM behebt sie nicht.
Die wiederkehrenden Zertifikatsmeldungen passen zu den kurzen ntfy-Polls.

## Herkunft und Lizenzen

Basis: Breezedude/BreezedudeGS, Tag V0.7.5. Die urspruengliche Lizenz
`LICENSE.txt` bleibt gueltig. Adafruit GFX 1.12.4 liegt unter BSD-Lizenz
(`components/gfx/license.txt`); der Header ist an die vorhandene native
Print-Kompatibilitaet angepasst, ohne BusIO-Abhaengigkeit. Der Waveshare-V2-Treiber stammt aus
waveshareteam/e-Paper, Stand `d28b3c4cfc78eef1c6cd6e6e3013654e449d2864`,
MIT-Lizenztext im Quellkopf; angepasst fuer ESP-IDF und begrenztes BUSY-Warten.
LunaSVG ist auf `83c58df8103dc7dca423dfd824992af94d49bed6` (v3.5.0)
einschliesslich PlutoVG festgelegt; beide MIT-Lizenzen liegen im Build-Download.
Die eingebettete Schrift **FlatWidgetSans** ist eine umbenannte, nicht gehintete
Teilmenge von Lato Regular/Bold aus google/fonts
`15e8fc68b03a0214ace8b52ca0153e1b597345ec` (Latin/Griechisch/Kyrillisch,
Interpunktion und Pfeile). Die SIL-OFL-Lizenz liegt unter
`components/widget_svg/fonts/OFL.txt`.
