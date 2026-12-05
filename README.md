# xiaoBreezeGSflat

**Bedienung und Einstellungen:** [Benutzeranleitung mit Beispielbildern](docs/benutzeranleitung.md).
Auch als [PDF zum Herunterladen](docs/benutzeranleitung.pdf) verfuegbar.
Sie erklaert ausschliesslich das WLAN-Menue und die Displayanzeigen,
ohne Anschlussplaene oder Programmierhinweise.

Die folgenden Abschnitte dokumentieren Aufbau, Installation und Entwicklung.

FANET-/FLARM-/ADS-L-Bodenstation fuer **Seeed XIAO ESP32S3 mit Wio-SX1262-Kit**
und **Waveshare 7.5inch e-Paper HAT V2**, schwarz/weiss, 800 x 480 Pixel
(RPI-EINK75, EAN 5904422338558).

Die native ESP-IDF-Firmware **0.7.5-flat.7** basiert auf **BreezedudeGS V0.7.5**
(`f77df242e3c498f6623de4eb54af2fa484f45d65`). Dessen Weboberflaeche,
Passwortschutz, Netzwerkfunktionen, Funkprotokolle, Statistiken, Repeater und
Sensor-OTA-Gateway bleiben erhalten. Hinzu kommen Displayeinstellungen und
Wettervorhersage, Tages-Thermikschätzung, Modellsichtweite und Wolkenverteilung.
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

Das fertig gebaute [USB-Komplettimage](firmware/usb/xiao-flat-all-in-one.bin)
mit RAM-, TLS-/Light-Sleep-Korrektur, festem Hintergrund auch beim Teilrefresh
und Wetterbericht, Tages-Thermikschätzung, Sichtbedingungen sowie
Wolkenverteilung liegt auch direkt im Repository
unter `firmware/usb/`.
Im GitHub-Dateifenster **Download raw file** verwenden; die passende
[SHA256-Pruefsumme](firmware/usb/SHA256SUMS) liegt daneben. Dieses Image wurde
mit ESP-IDF 5.5.6 als Firmware **0.7.5-flat.6** aus Quellcommit
`e404d2ccc27ea7732c7c7b7de6a0b6c939698d21` gebaut und ist noch nicht
am Board getestet. TLS verwendet PSRAM; CPU-Power-Down im Light Sleep ist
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

## Display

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
  und optional Wetterbericht, Tages-Thermikschätzung, Sichtbedingungen und
  Wolkenverteilung; standardmaessig alle 30 Sekunden.
- Aktualisierung etwa alle zehn Sekunden; regelmaessiger Vollrefresh gegen
  Geisterbilder. Eine Bildschirmaktualisierung dauert mehrere Sekunden.
  Fehlendes BUSY-Signal fuehrt zu einem begrenzten Fehler statt einer Endlosschleife.

Unter **Settings / Display** kann das Display abgeschaltet werden
(das letzte E-Paper-Bild bleibt physikalisch sichtbar). Der manuell eingebbare
Displaytitel gilt fuer Radar und Widgetseiten; leer bedeutet Stationsname.
Die Wetterseiten haben feste Ueberschriften: **Wetterbericht**,
**Thermikschätzung**, **Sichtbedingungen** und **Wolkenverteilung**.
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

## Wetterstation widgets

Unter **Display / Wetterstation widgets** sind **zwoelf unabhaengige Eintraege**
moeglich. Jeder hat seine eigene Stations-ID, Ansicht mit/ohne Verlauf und
mit/ohne Windrose, Rueckschau
(30-360 Minuten in 30er-Schritten), Einheit (km/h, kt, m/s), IANA-Zeitzone und
Auswahl fuer die Widgetseiten. Alle IDs sind anfangs leer; Beispielstationen
sind nicht fest in der Firmware hinterlegt. `47800` und `w47800` sind gleichwertig.

Ein bestimmter Eintrag kann rechts unten im Radar stehen. Die Pilotenliste
darueber blaettert, das Radar bleibt bei passenden Piloten dauerhaft sichtbar.
Ohne angezeigte Piloten erscheinen die ausgewaehlten Widgets einzeln nacheinander
oder als Kacheln mit **bis zu vier Widgets je Seite**. Zwoelf Stationen ergeben
damit zwoelf Einzel- oder drei Kachelseiten. Der Wetterseiten-Schalter aktiviert
zusaetzlich den Wetterbericht und drei weitere Modellseiten. Bei beiden
Wetterbericht-Ansichten sind es insgesamt fuenf statt vier Wetterseiten.
Die Wechselzeit ist von 10 bis 120 Sekunden einstellbar.
Sind weder Widgetseiten noch Wetterbericht aktiviert, erscheint ein expliziter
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

### Tages-Thermikschätzung

Die Thermikhöhe bleibt ein **Tagesmaximum**, keine stündliche Verlaufskurve.
Sie ist eine eigene trockene Mischhöhen-Schätzung aus Temperatur in 2 m,
Oberflächendruck, fühlbarem Wärmefluss und den ICON-Temperatur-/Geopotentialprofilen
bei 1000, 975, 950, 925, 900, 850, 800, 700 und 600 hPa.
Die Profile werden nicht zwischen Modellen vermischt. Ein vollständiger
ICON-D2-Datensatz wird bevorzugt; bei fehlenden Zusatzdaten kann ICON-EU
die gesamte thermische Berechnung einer Stunde übernehmen.

Ein trocken aufsteigendes Oberflächen-Luftpaket wird über seine potentielle
Temperatur `theta = T * (1000 / p)^0.286` mit dem Modellprofil verglichen.
Die erste Schnittstelle begrenzt die geschätzte Mischhöhe; Geopotentialhöhen
sind über Meer, die angezeigte Differenz zur API-Geländehöhe ist **über Grund**.
ICONs `ASHFL_S` ist positiv abwärts und wird für die Berechnung in positiven
aufwärts gerichteten Wärmefluss umgerechnet. Bei fehlendem Profil, fehlendem
Wärmefluss oder nicht begrenztem Aufstieg bleibt die Schätzung **unverfügbar**.
Eine stabile Schichtung oder kein aufwärts gerichteter Wärmefluss liefert
bei vollständigen Daten dagegen einen echten Modellwert von 0 m.

**Thermikskala w*** ist das Tagesmaximum der konvektiven Geschwindigkeitsskala
`cbrt(g * H * zi / (rho * cp * T))`, mit `rho = p / (R * T)`.
Sie ist **keine mittlere oder maximale Piloten-Steigrate**. Die Modellstunde,
Bodenwind, Wind in 850 hPa sowie Temperatur/Taupunkt gehören zum ausgewählten
Maximum der Mischhöhe, nicht notwendigerweise zum Maximum von w*.
Die Abdeckung zeigt gültige/erwartete Tagstunden. Maximum bedeutet das Maximum
der verfügbaren gültigen Stunden; ein unvollständiger Tag kann seine Spitze
vermissen. Grobe Druckniveaus, Feuchte, Gelände und Wind begrenzen die Aussage.
Weder eine garantiert nutzbare Flughöhe noch eine offizielle DWD-Thermikprognose.

### Sichtbedingungen und Wolken

Die Modellsichtweite wird für 08/12/18 Uhr Ortszeit bevorzugt aus ICON-D2,
dann ICON-EU und bei fehlenden Werten aus **NOAA GFS** übernommen. Der tatsächlich
verwendete Anbieter steht an jedem Wert. Ein gemeldeter Wert von 0 m ist von
fehlenden Daten unterscheidbar. Die Worte Sehr gut/Gut/Eingeschränkt/Gering/Sehr
gering bezeichnen nur Sichtweiten ab 10/5/2/1 km beziehungsweise darunter.
**Keine GAFOR-Codes oder GAFOR-Flugklassifikation**, insbesondere ohne
Bewertung einer Wolkenuntergrenze.

Das Wolkendiagramm zeigt die Modellbedeckung in tiefen, mittleren und hohen
Schichten für 06/09/12/15/18/21 Uhr Ortszeit. Mehr Rasterpunkte in Schriftfarbe
bedeuten mehr Bedeckung, **nicht optische Dichte oder physische Schichtdicke**. Die drei
Schichten sind keine punktgenauen Höhenbereiche. Es wird keine genaue
Wolkenuntergrenze erfunden; fehlende Schichten sind schraffiert und mit `?`
markiert; bekannte 0 % haben die Hintergrundfarbe, 100 % die Schriftfarbe.
Die zugehörige Tages-Thermikhöhe bleibt als
konstanter Zahlenwert erhalten.

Die Zusatzseiten wechseln pro vollständigem Seitenzyklus zum nächsten der
drei Kalendertage. Der vorhandene Wetterseiten-Schalter schaltet alle gemeinsam;
NVS-Format und bestehende Sicherungen bleiben unverändert. Radar und ntfy
behalten Vorrang. Kein Nachweis für fehlende Vereisung, Turbulenz oder Gewitter.

Daten: **DWD / NOAA / Open-Meteo**, CC BY 4.0,
https://open-meteo.com/en/docs/dwd-api und https://open-meteo.com/en/docs/gfs-api .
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
