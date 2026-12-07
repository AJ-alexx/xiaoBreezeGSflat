# Bodenstation bedienen

[Bebilderte Anleitung als PDF herunterladen](benutzeranleitung.pdf).

**Flugverkehr beobachten, Wetter ansehen, Lieblingspiloten verfolgen und
eigene Nachrichten anzeigen.** Diese Anleitung zeigt die Bedienung
der fertigen Station und die Anschlussuebersicht fuer Display und Seiten-Taster.

**Stand: 0.7.5-flat.15.** Nur neu auftauchende Favoriten unterbrechen eine
manuell fixierte Seite; die Verdrahtung bleibt unveraendert.

Alle Bilder sind Beispiele, **keine aktuellen Flug- oder Wetterdaten**.
Die Station ist **kein Kollisionswarner und keine Flugwetterberatung**.

## 1. Starten und einstellen

1. Station einschalten. Handy mit **BD-Groundstation** verbinden;
   anfaengliches WLAN-Passwort: **configureme**. Bei einer bereits eingerichteten
   Station gelten deren WLAN-Name und Passwort.
2. Im Browser **http://192.168.4.1/** oeffnen. Im Heimnetz stattdessen die
   Stations-IP verwenden: auf der Stationsuebersicht oder im Router ablesen.
3. **Settings** oeffnen, bei Passwortschutz zuerst **Unlock**.

![WLAN verbinden, Browser oeffnen und den passenden Menuebereich waehlen](images/bedienung-menue.png)

*Wegweiser zum WLAN-Menue; vereinfachte Darstellung, kein Bildschirmfoto.*

| Bereich im Browser | Damit kannst du ... |
|---|---|
| **Dashboard** | Empfangene Wetterstationen und Flugziele ansehen; Wetterstation fuer Details anklicken. |
| **Tools** | Sensor-Updatefortschritt, Repeater-Auswertung und OGN-Meldungen ansehen. |
| **Settings** | Standort, WLAN, Funk, Display und ntfy einstellen. |
| **System** | Status ansehen, Einstellungen sichern und Station neu starten. |

**Erste Einrichtung:** Unter **Station** Name (3-9 Buchstaben/Ziffern),
**Latitude / Longitude** und **Elevation (m MSL)** eintragen.
Die Hoehe ist ueber dem Meer. Unter **WiFi / Network / Password**
das Internet-WLAN eintragen; **Scan** hilft bei der Auswahl.
Der Stationsstandort bestimmt Radarentfernungen und Wettervorhersage.

**Richtig speichern:** Allgemeine Einstellungen mit **Save**;
Display, Widgets und Favoriten mit **Display speichern**;
ntfy mit **ntfy speichern**. Immer die Erfolgsmeldung abwarten.
Bei WLAN-Aenderungen gegebenenfalls neu verbinden.

---

## 2. Den Seiten-Taster bedienen

![Kurz vor oder zurueck, auf beiden Seiten lang fuer Automatik](images/bedienung-taster.png)

*Der Seiten-Taster blaettert; das Display ist kein Touchscreen.*

| Bedienung | Was passiert? |
|---|---|
| **Kurz Richtung vorwaerts tippen** | Eine Seite weiter. Diese Ansicht bleibt stehen; die Daten werden weiterhin aktualisiert. |
| **Kurz Richtung rueckwaerts tippen** | Eine Seite zurueck, auch bei laufendem Funkempfang. Am Ende/Anfang geht es umlaufend weiter. |
| **Eine beliebige Richtung laenger als 3 Sekunden halten** | Zur Automatik zurueck. Beim Loslassen wird nicht nochmals geblaettert. |

Der bisherige einzelne Seiten-Taster kann weiterhin vorwaerts blaettern.

**Manueller Umlauf:** Radar, eingerichtete Widgetseiten, eingeschaltete
Wetter-/Wolkenseiten, alle eingerichteten OGN-Favoriten, eingeschaltete Uhrseite,
zuletzt **Stationsuebersicht**. Danach wieder Radar.
Nicht eingerichtete Seiten werden ausgelassen. Favoritenseiten ohne frische
Position bleiben manuell erreichbar, zeigen aber keine alte Position als aktuell.

**Automatik:** Bei frischen Funkzielen und/oder OGN-Favoriten wechseln nur
Radar (falls Funkziele empfangen werden) und die einzelnen frischen
Favoritenkarten. Ohne frische Ziele wechseln wieder die normalen eingerichteten
Seiten, normalerweise alle 30 Sekunden.
Die Stationsuebersicht erscheint **nur beim manuellen Blaettern**.
Nach einem Neustart ist wieder Automatik aktiv.
Die Automatik laeuft immer in derselben Reihenfolge, unabhaengig davon,
in welche Richtung zuletzt manuell geblaettert wurde.

**Neuer Favorit:** Auch eine manuell fixierte Uhr-, Widget- oder andere Seite wird durch
einen neu empfangenen Funkfavoriten bzw. neu sichtbaren OGN-Favoriten unterbrochen.
Das Radar bzw. dessen Favoritenkarte erscheint ohne Abwarten des Seitenintervalls;
danach wechseln die aktiven Radar-/OGN-Seiten automatisch. Blaetterst du selbst
wieder weg, bleibt deine Auswahl stehen. Neue Positionspakete desselben Piloten
holen dich nicht zurueck. Erst ein neu hinzukommender oder nach Ablauf wieder
sichtbarer Favorit unterbricht erneut. Neue Funkpiloten ohne Favoriteneintrag
unterbrechen deine manuell fixierte Seite nicht. In der Automatik bleibt das
Verhalten unveraendert: Auch solche Piloten aktivieren den Radar-/OGN-Umlauf.
Gleichzeitiges manuelles Blaettern hat Vorrang.
Ohne neue Daten gelten Positionen noch bis zu drei Minuten als frisch.
Danach geht es zum normalen Automatikumlauf zurueck, ausser du hast inzwischen
wieder selbst eine Seite fixiert.

**Bei einer ntfy-Nachricht:** Kurz druecken verlaesst den Text und blendet
diese Nachricht aus. Eine neue Nachricht hat wieder Vorrang.
Langes Halten zeigt die bisherige Nachricht wieder, sofern sie noch laeuft.

**Geduld:** E-Paper braucht mehrere Sekunden. Kurzes Schwarz-Weiss-Blinken
ist normal. In der manuellen Ansicht pausieren auch automatische Listenwechsel.

---

### Anschlussuebersicht

![E-Paper und Seiten-Taster mit optionalen 10-kOhm-Pull-ups](images/bedienung-verdrahtung.png)

Vor dem Verdrahten stromlos machen. Ausschliesslich **3,3 V** und gemeinsame
Masse verwenden. Der federnde **(Ein)-Aus-(Ein)-Taster** verbindet COM/GND
wahlweise mit **D2/GPIO3** (vorwaerts) oder ueber **1 kOhm mit D6/GPIO43**
(rueckwaerts). COM mit dem Durchgangspruefer bestimmen.
Interne Pull-ups sind aktiv; vorhandene externe **10 kOhm nach 3,3 V**
koennen bleiben. An GPIO43 muss der Pull-up auf der GPIO-Seite des
1-kOhm-Serienwiderstands liegen. Der Serienwiderstand ist wegen der
UART-Ausgaben beim Start erforderlich. GPIO3 beim Einschalten/Reset
nicht gedrueckt halten. GPIO44 bleibt ausschliesslich Display-BUSY.
Die neue Favoritenlogik erfordert keine anderen Anschluesse.

## 3. Radar und Lieblingspiloten

![Radar mit Karte, kraeftigen Zielsymbolen und Pilotenliste](images/bedienung-radar.png)

*Beispieldaten und schematischer Kartenhintergrund, keine Live-Positionen.*

*Beispiel: Norden oben, Bodenstation in der Mitte, Pilotenliste rechts.*

**Entfernung:** Beschriftete Kreise zeigen den Abstand zur Station.
Der Massstab passt sich automatisch an. Die Spuren zeigen die letzten
drei Minuten empfangener Positionen, keinen lueckenlos gemessenen Flugweg.

**Pilotenliste:** Name, Hoehe ueber dem Meer, Entfernung und je nach Platz
weitere Flugdaten. Erkannte gelandete Gleitschirme erscheinen als Fussgaenger.
**Nach drei Minuten ohne neue Position verschwindet ein Ziel**, auch ein Favorit.
Keine Anzeige bedeutet nicht: kein Flugverkehr.

### Favoriten einstellen

Unter **Settings / Display / Favoriten** einen der sechs Eintraege oeffnen:
**Adresse / Name** z. B. `FANET:ABC123`, **Anzeigename** z. B. `Anna`.
Mit **Display speichern** bestaetigen.
**Nur Favoriten anzeigen** blendet die anderen Ziele aus.
In der geschlossenen Liste bleiben Name, Adresse und OGN-Status sichtbar.
Es ist jeweils nur ein Eintrag offen; **Eintrag schliessen** fuehrt zur
Uebersicht zurueck. Aenderungen bleiben bis **Display speichern** ungespeichert.

Ein Pilot mit mehreren Funkadressen kann gemeinsam eingetragen werden:
`FANET:ABC123,FLARM:DEF456,ADSL:123456`.

### OGN-Favoriten aus dem Internet

Beim Favoriten **OGN fuer diesen Piloten abfragen** einschalten und das
exakte OGN-Rufzeichen eintragen, z. B. `FLRABC123`; dann **Display speichern**.
Internet und gueltige Uhrzeit sind erforderlich.

![OGN-Favoritenkarte mit Hoehe und Alter der letzten Position](images/bedienung-ogn.png)

*Beispieldaten und schematischer Kartenhintergrund, keine Live-Position.*

Jeder frische Favorit bekommt eine eigene Karte. Die letzte gemeldete Position
ist kraeftig markiert; Hoehe, Alter und Koordinaten stehen daneben.
Die Karte erfindet keine Flugrichtung. Nach drei Minuten ohne neue Position
entfaellt der Favorit im Automatikumlauf. Manuell ist seine Seite weiterhin
waehlbar, aber ohne alte Position oder Hoehe.

Auch das Radar hat eine Karte: Der Massstab passt sich den Entfernungen der
empfangenen Ziele und ihrer frischen Spuren an. Kartenlinien sind duenn und
heller, Piloten und Fussgaenger kraeftig gezeichnet.
OpenStreetMap-Kacheln werden nur fuer die gerade sichtbare Seite geladen.
Der begrenzte PSRAM-Cache geht bei Neustart verloren; Offline-Karten sind nicht
zugesichert. Bei fehlendem Internet oder Kartenfehlern erscheint ein Hinweis;
Radar und gemeldete Koordinaten funktionieren weiterhin ohne Hintergrundkarte.
Kartendaten: OpenStreetMap-Mitwirkende,
https://www.openstreetmap.org/copyright.

---

## 4. Wetterstationen als Widgets

![Vier Wetter-Widgets in der Kachelansicht](images/bedienung-widgetkacheln.png)

*Beispiel: vier Darstellungen derselben Station. Du kannst unterschiedliche
Stationen waehlen.*

1. Gewuenschte Station auf **breezedude.de** oeffnen. Aus der Adresse
   `?id=w47800` wird die Stations-ID **47800** (nur ein Beispiel).
2. **Settings / Display / Wetterstation widgets** aufklappen.
   Bei **Widget 1** die **Breezedude-Stations-ID** eintragen.
3. Darstellung und Zeitraum waehlen. Einheit und Zeitzone werden nicht mehr
   angeboten; Standard sind km/h und Europe/Berlin. Bereits gespeicherte
   Werte bleiben erhalten.
4. **Display speichern**. Fuer weitere Stationen Widget 2-12 ausfuellen.

Die Uebersicht zeigt Stations-ID, Darstellung und Zeitraum direkt am Eintrag.
Es ist nur ein Widget zur Bearbeitung offen. Mit **Eintrag schliessen**
zur Liste zurueckkehren; der Knopf **Display speichern** bleibt erreichbar.

| Wunsch | Einstellung |
|---|---|
| Eine Station gross anzeigen | Eine ID eintragen, **Kachelansicht** ausschalten. |
| Mehrere Stationen zusammen | Mehrere IDs eintragen, **Kachelansicht** einschalten: bis zu vier je Seite. |
| Ein Widget neben dem Radar | **Widget im Radar aktivieren**, Eintrag unter **Bestimmtes Widget rechts unten im Radar** auswaehlen. |
| Ein Widget entfernen | Seine ID leeren; gegebenenfalls die Radar-Auswahl anpassen. |

**Lesen:** Grosse Zahl = aktueller Wind; Verlauf = Wind und Boeen;
Pfeile zeigen, **wohin** der Wind weht, die Windrose, **woher** er kommt.
Darstellungen mit oder ohne Verlauf und Windrose sind waehlbar.

**Aktualitaet:** Messzeit im Widget und **Abruf vor ...** darunter getrennt
pruefen. **VERALTET** bedeutet: seit ueber 15 Minuten kein erfolgreicher Abruf.
Widgets benoetigen Internet; empfangene Funk-Wetterstationen findest du
stattdessen im **Dashboard / Weather stations**.

---

## 5. Wetterbericht und Wolken

**Einschalten:** **Settings / Display / Wetterstation widgets /
Wetterbericht und Wolken im Seitenwechsel anzeigen**, danach **Display speichern**.
Beide Seiten beziehen sich auf den **Stationsstandort**, nicht auf eine Widget-ID.

![Wetterbericht fuer drei Tage mit morgens, mittags und abends](images/bedienung-wetterbericht.png)

*Drei Tage: Temperatur, Regen, Wind und Boeen. `3/10` heisst:
3 km/h Grundwind, 10 km/h Boeen. Windrichtung = Herkunft; Pfeil = Stroemung.*

Unter **Wetterbericht-Ansicht**: ein Wettersymbol pro Tag,
drei Symbole fuer 08:00 / 12:00 / 18:00 oder **Beide Ansichten im Wechsel**.

![Wolkenverteilung nach Uhrzeit und Hoehenschicht](images/bedienung-wolken.png)

*Wolken: hohe, mittlere und tiefe Bedeckung. Beim weissen Hintergrund:
dunkler = mehr Wolken. `?` = fehlende Daten, nicht wolkenlos.*

**Wolkentag:** Vor 12 Uhr Ortszeit heute, ab 12 Uhr morgen.
**Hoch, mittel, tief** bezeichnen Modellschichten, **keine gemessene Wolkenbasis**.
Ungefaehre Hoehenangaben werden nicht angezeigt.
Internet und gueltige Uhrzeit sind noetig; Fehler- und Altershinweise beachten.
Keine Thermikhoehen- oder Flugwetterberatung.

---

## 6. Uhr und Stationsuebersicht

![Analoge Uhr mit digitaler Ortszeit und Datum](images/bedienung-uhr.png)

*Uhrseite: analoge Uhr, digitale Uhrzeit und Datum.*

Unter **Settings / Display / Uhrseite anzeigen** einschalten und
**Display speichern**. Dann automatisch und per Taster erreichbar.
Die Uhr nutzt die Stations-Ortszeit inklusive Sommer-/Winterzeit.
Ohne gueltige Uhrzeit erscheinen Platzhalter. Anfangs ist die Uhrseite aus.

![Stationsuebersicht mit WLAN, IP-Adresse, Funkempfang und Displaystatus](images/bedienung-station.png)

*Stationsuebersicht: nur per Taster erreichbar; letzte Seite vor dem Radar.*

Hier findest du **WLAN-Verbindung und IP-Adresse**, Stations-WLAN,
Firmware, Standort, Funkempfang und aktive Einstellungen.
Hilfreich, wenn das Internet fehlt oder die Browseradresse unbekannt ist.
Keine Passwoerter oder Zugriffstoken werden angezeigt.

Die Signalwerte betreffen das letzte Funkpaket, nicht die gesamte Reichweite.
Auch diese manuell festgehaltene Seite aktualisiert ihre Daten weiter.

---

## 7. Eine ntfy-Nachricht senden

### Einmal einrichten

1. **Settings / ntfy-Nachrichten**: **ntfy aktivieren** einschalten.
2. **ntfy-Server**: `https://ntfy.sh` oder deinen HTTPS-Server eintragen,
   ohne abschliessenden Schraegstrich.
3. **Abonniertes Thema**: dein Thema eintragen. In App und Station
   muessen **Server und Thema exakt gleich** sein.
4. Bei geschuetztem Thema **Zugriffstoken** mit **Lese- und Schreibrecht**
   eintragen. **ntfy speichern** und Status **ntfy verbunden** abwarten.

![Vom identischen ntfy-Thema in App und Station zur angezeigten Nachricht](images/bedienung-ntfy-senden.png)

*Schematisches Beispiel: `DEIN-THEMA` durch dein eigenes Thema ersetzen.*

### Vom Handy

In der **ntfy-App** denselben Server und dasselbe Thema abonnieren.
Die Funktion zum Veroeffentlichen/Senden oeffnen und **als Nachrichtentext**
eingeben, nicht als Titel:

`0,5.dauer.Treffpunkt um 14 Uhr`

**Senden.** Die Station antwortet im selben Thema:
**Nachricht erhalten, wird ausgefuehrt**.
Der Text erscheint 30 Minuten; Abruf und Display brauchen einige Sekunden.

### Vom Computer

Alternativ im Terminal (Beispiel fuer ein Thema ohne Token):

```bash
curl -d '0,5.dauer.Treffpunkt um 14 Uhr' https://ntfy.sh/DEIN-THEMA
```

Bei Token-Schutz zusaetzlich den HTTP-Header
`Authorization: Bearer DEIN-TOKEN` mitsenden.
**Token nie weitergeben.** Ein oeffentlicher Themenname ist kein
Zugriffsschutz: Wer schreiben darf, steuert die Anzeige.

---

## 8. ntfy-Befehle und Anzeige

![Beispiel einer Geburtstagsnachricht auf dem Display](images/bedienung-ntfy.png)

*Kurzer Text wird gross dargestellt; der eingestellte Display-Hintergrund gilt.*

**So schreibst du den Befehl:** `Stunden.Modus.Text`

| Nachrichtentext | Ergebnis |
|---|---|
| `2.wechsel.Alles Gute Zum Geburtstag` | Zwei Stunden: abwechselnd 15 Sekunden Nachricht und 15 Sekunden normale Ansicht. |
| `0,5.dauer.Treffpunkt um 14 Uhr` | 30 Minuten nur diese Nachricht. |
| `1,5.dauer.Dein Text` | Anderthalb Stunden nur diese Nachricht. |
| `Stopp` | Nachricht beenden, normale Ansicht zurueckholen. |
| `Hilfe` | Befehlsanleitung als Antwort im selben Thema erhalten. |

**Dezimalstunden mit Komma**, nicht mit Punkt.
Weitere Punkte im Text sind erlaubt. Ein neuer Text ersetzt den vorherigen.
Kurze Texte sind am besten lesbar; maximal 1000 UTF-8-Bytes.
Umlaute erscheinen als ae/oe/ue/ss; Emojis koennen als `?` erscheinen.

**Anzeige verlassen:** Seiten-Taster kurz druecken. Die aktuelle Nachricht
bleibt ausgeblendet, laeuft aber weiter. Langes Halten bringt sie wieder,
solange sie aktiv ist. Nach Ablauf oder **Stopp** endet sie.

**Neustart**, Abschalten von ntfy oder erneutes **ntfy speichern** beendet
die Nachricht. Empfangene Texte laufen ohne Internet weiter; neue Befehle
brauchen Internet. Funkempfang laeuft waehrend der Nachricht weiter.

**Kein Text?** **Display aktiv**, ntfy-Schalter, Server, Thema, Tokenrechte
und Statuszeile pruefen. Mit **Hilfe** die Verbindung testen.
Ein ausgeblendeter Text laesst sich durch langes Halten wieder anzeigen.

---

## 9. Weitere Einstellungen und schnelle Hilfe

| Unter **Settings** | Kurz erklaert |
|---|---|
| **WiFi / Access point** | Name und Passwort des Stations-WLANs aendern. **AP always on** haelt es erreichbar, braucht mehr Strom. Die 3-Minuten-Option oeffnet es nach Neustart oder Betaetigung des separaten BOOT-Tasters. |
| **Radio protocols** | FANET, FLARM und ADS-L bestimmen den echten Funkempfang. Mehr FLARM-/ADS-L-Zeit bedeutet weniger FANET-Empfang. |
| **Data sharing** | Empfang an OGN/Breezedude weiterleiten; Diagnostik und Portal-Fernbedienung separat freigeben. |
| **Power / Night power saving** | Nachts eingeschraenkter Wetterempfang, keine normale Pilotenverfolgung. Fuer durchgehenden Flugempfang ausschalten. Ausgegraute Batterie-/Solaroptionen sind hier nicht verfuegbar. |
| **Display** | Aktivierung, Hintergrund, Titel und Seitenwechsel (10-120 Sekunden). **Funkquellen** und **Zielarten** filtern nur die Anzeige, nicht den Empfang. |
| **Limit access** | Zugriffspasswort zweimal eingeben und **Set password**. Spaeter mit **Unlock** entsperren. Nicht mit dem WLAN-Passwort verwechseln. |

**BOOT ist nicht der Seiten-Taster:** Im laufenden Betrieb kann er das
zeitweise Stations-WLAN oeffnen und eine angeforderte Browser-Freigabe
bestaetigen. Beim Start nicht gedrueckt halten: Einstellungen koennen
zurueckgesetzt werden.

**Sichern:** **System / Export configuration**, vorher entsperren.
Die Datei enthaelt auch Passwoerter und Token: sicher aufbewahren.
**Import configuration** stellt eine Sicherung wieder her.
**Restart** startet neu; gespeicherte Einstellungen bleiben.
Bodenstations-Updates werden in diesem WLAN-Menue nicht angeboten.

| Problem | Schnell pruefen |
|---|---|
| Seite wechselt nicht mehr | Seiten-Taster laenger als 3 Sekunden halten. |
| Pilot nur im Browser sichtbar | Displayfilter und **Nur Favoriten anzeigen** pruefen. |
| Wetter oder Widget fehlt | Internet, Stationsstandort, Widget-ID und Statushinweis pruefen. |
| Aenderung wirkt nicht | Passenden Speicherknopf verwenden, Bestaetigung und Refresh abwarten. |
| Bild bleibt trotz Ausschalten | Normal bei E-Paper; stehendes Bild ist dann nicht mehr aktuell. |
| ntfy-Dauertext stoert | **Stopp** senden oder mit kurzem Tastendruck ausblenden. |
