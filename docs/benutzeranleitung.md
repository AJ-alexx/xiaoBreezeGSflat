# Benutzeranleitung

[Diese Anleitung als PDF herunterladen](benutzeranleitung.pdf).

Diese Anleitung erklaert die Bedienung, die Einstellungen im WLAN-Menue und die
Anzeigen auf dem Bildschirm. Die englischen Menuebezeichnungen stehen jeweils
dabei, damit du sie in der Oberflaeche wiederfindest.

**Wichtig:** Die Anzeige ist eine Orientierungshilfe, kein Kollisionswarner
und keine Flugwetterberatung. Fehlende Ziele bedeuten nicht, dass die Umgebung
frei von Flugverkehr ist.

## Inhalt

- [WLAN-Menue oeffnen und Einstellungen speichern](#wlan-menue-oeffnen-und-einstellungen-speichern)
- [Die vier Hauptbereiche](#die-vier-hauptbereiche)
- [Station und WLAN einrichten](#station-und-wlan-einrichten)
- [Funkempfang und Datenfreigabe](#funkempfang-und-datenfreigabe)
- [Display, Filter und Favoriten](#display-filter-und-favoriten)
- [Das Radar verstehen](#das-radar-verstehen)
- [Bis zu zwoelf Wetterstation-Widgets einrichten](#bis-zu-zwoelf-wetterstation-widgets-einrichten)
- [Seitenwechsel ohne angezeigte Piloten](#seitenwechsel-ohne-angezeigte-piloten)
- [Wetterbericht lesen](#wetterbericht-lesen)
- [Weitere WLAN-Funktionen](#weitere-wlan-funktionen)
- [Haeufige Fragen](#haeufige-fragen)

## WLAN-Menue oeffnen und Einstellungen speichern

1. Verbinde dein Handy, Tablet oder deinen Computer mit dem WLAN der Station.
   Nach einer Neueinrichtung heisst es **BD-Groundstation**, das anfaengliche
   WLAN-Passwort lautet **configureme**.
2. Oeffne im Browser **http://192.168.4.1/**. Ist die Station bereits in deinem
   Heimnetz, kannst du auch ihre dort zugewiesene Adresse verwenden. Die Adresse
   findest du bei Bedarf in der Geraeteliste deines Routers.
3. Waehle **Settings** fuer die Einstellungen. Bei gesetztem Zugriffspasswort
   zuerst **Unlock** waehlen und das Passwort eingeben.
4. Aendere die gewuenschten Werte und speichere sie. Warte auf die Bestaetigung
   oder eine Fehlermeldung.

**Zwei getrennte Speicherbereiche:** Station, WLAN, Datenfreigabe und
Funkempfang werden mit **Save** unten gespeichert. Displayeinstellungen,
Favoriten und saemtliche Widgets werden gemeinsam mit **Display speichern**
im Bereich **Display** gespeichert. Nur das Aufklappen oder Wechseln einer
Seite speichert noch nichts.

**Discard** verwirft nicht gespeicherte allgemeine Einstellungen. Es ist kein
Rueckgaengig-Knopf fuer bereits gespeicherte Werte oder fuer den Displaybereich.
Nach geaenderten WLAN-Einstellungen kann die Verbindung abbrechen; verbinde
dich dann mit dem neu eingestellten WLAN erneut.

## Die vier Hauptbereiche

| Bereich | Was du dort findest |
|---|---|
| **Dashboard** | Empfangene Wetterstationen, Flugverkehr, Empfangsaktivitaet und Verbindungsuebersicht |
| **Tools** | Anzeige laufender Sensoraktualisierungen, Repeater-Auswertung und OGN-Meldungen |
| **Settings** | Station, WLAN, Datenfreigabe, Funkempfang, Nachtmodus, Display und Zugriffsschutz |
| **System** | Stationsstatus, Portalverknuepfung, Neustart sowie Sichern und Wiederherstellen der Einstellungen |

Die Kopfzeile und Hinweise zeigen unter anderem den Verbindungszustand.
**Read only** bedeutet, dass du ansehen, aber ohne Freigabe nichts aendern
kannst. Eine Freigabe gilt nur fuer begrenzte Zeit in diesem Browser.

## Station und WLAN einrichten

### Station

Unter **Settings / Station** traegst du Folgendes ein:

| Einstellung | Bedeutung |
|---|---|
| **Name** | Stationsname, 3-9 Buchstaben oder Ziffern; keine Leerzeichen |
| **Latitude / Longitude** | Genauer Standort der Station, nicht der Standort deines Handys |
| **Elevation (m MSL)** | Hoehe des Stationsstandorts ueber dem Meer |
| **Choose on map** | Standort auf der Karte auswaehlen und uebernehmen; die Kartenfunktion benoetigt Internet |

Der Standort bestimmt die Entfernungen im Radar und den Ort der
Wettervorhersage. Solange Name und Standort nicht vollstaendig eingerichtet
sind, bleiben bestimmte Empfangs- und Freigabeoptionen gesperrt. Beachte den
Hinweis im Menue.

### WiFi

**Network** und **Password** sind die Zugangsdaten des WLANs, ueber das die
Station ins Internet gelangen soll. Mit **Scan** suchst du verfuegbare Netze.
**Show** blendet ein Passwort voruebergehend ein.

Unter **Access point** legst du Name und Passwort des eigenen Stations-WLANs
fest. Dieses Passwort ist nicht dasselbe wie der Zugriffsschutz fuer
Einstellungen.

| Auswahl | Verhalten |
|---|---|
| **Access Point (AP) always on** | Das Stations-WLAN bleibt dauerhaft erreichbar |
| **Turn on the AP for 3 minutes ...** | Nach Neustart oder Tastenbetaetigung zeitweise einschalten; bei verbundenem Geraet bleibt es an |
| Keine dieser Optionen | Das Stations-WLAN oeffnet, solange keine Verbindung zum eingestellten WLAN besteht |

Die beiden Einschaltoptionen schliessen sich gegenseitig aus. Ein dauerhaftes
Stations-WLAN erhoeht den Stromverbrauch.

## Funkempfang und Datenfreigabe

### Radio protocols: was die Station empfaengt

Unter **Settings / Radio protocols** schaltest du **FANET**, **FLARM** und
**ADS-L** ein oder aus. FANET umfasst auch empfangene Wetterstationen.

Sind mehrere Verfahren eingeschaltet, verteilt sich die Empfangszeit.
Mehr Zeit fuer FLARM/ADS-L kann den Empfang von FANET-Wetterstationen und
FANET-Piloten verschlechtern. Unter **Radio time for FLARM / ADS-L** waehlt
**Sparing** einen sparsamen Anteil, **Balanced** einen mittleren und
**Priority** einen hohen Anteil.

**Nicht verwechseln:** Diese Schalter beeinflussen den tatsaechlichen Empfang.
Die spaeter beschriebenen Filter unter **Display** blenden dagegen nur
Anzeigen aus.

### Data sharing: welche Daten weitergegeben werden

| Einstellung | Wirkung |
|---|---|
| **Send data to an APRS server (OGN)** | Empfangene Wetter- und Trackingdaten an den eingestellten Dienst weiterleiten |
| **Server / Port** | Ziel der OGN-Weiterleitung; nur aendern, wenn du einen anderen Dienst verwenden moechtest |
| **Send FANET data to Breezedude** | FANET-Daten fuer Breezedude bereitstellen, unter anderem fuer Sensordetails und Sensoraktualisierungen |
| **Send GS diagnostics to Breezedude** | Regelmaessige Zustandsmeldungen fuer die Stationsuebersicht im Portal senden |
| **Send packet history** | Zusaetzliche Empfangshistorie fuer das Portal senden; erhoeht den Datenverbrauch |
| **Allow changes from the device portal** | Bestimmte Betriebsoptionen auch vom Portal aus aendern lassen |

Die Portal-Fernbedienung gibt keine Aenderung von WLAN-Zugangsdaten,
Zugriffspasswort, Stationsname oder Standort frei. Weiterleitungsschalter
bestimmen nicht, welche Wetterstationen als Internet-Widgets erscheinen.

### Power: Nachtmodus

**Night power saving** reduziert den Empfang zwischen Sonnenuntergang und
Sonnenaufgang. Nachts werden dann gezielt Wetterstationen beruecksichtigt;
FLARM, ADS-L und die Pilotenverfolgung stehen dabei nicht normal zur Verfuegung.
Den angezeigten Nachtzeitraum beachten. Fuer durchgehende Pilotenanzeige
diesen Modus ausgeschaltet lassen.

Ausgegraute Optionen, beispielsweise Batterieanzeige, Solarmodus oder
zeitgesteuertes Ausschalten, stehen in dieser Ausgabe nicht zur Verfuegung.

## Display, Filter und Favoriten

Oeffne **Settings / Display**.

**Display aktiv** schaltet die laufende Bildschirmaktualisierung ein oder aus.
Nach dem Ausschalten kann das letzte Bild stehen bleiben. Das ist keine
aktuelle Anzeige mehr.

Der **Displaytitel fuer Radar und Widgetseiten** ist frei waehlbar. Leer
bedeutet: Stationsname verwenden. Die Vorhersageseite heisst unabhaengig davon
immer **Wetterbericht**.

### Funkquellen und Zielarten kombinieren

Unter **Funkquellen auf dem Display** kannst du FANET, FLARM und ADS-L einzeln,
zu zweit oder zusammen auswaehlen.

Unter **Zielarten auf dem Display** waehlst du unabhaengig davon:

- **Gleitschirme**
- **Flieger / andere Luftfahrzeuge**
- **Fussgaenger**
- **Sonstige Bodenziele**

Jede Kombination ist moeglich. Ein gelandeter, entsprechend erkannter
Gleitschirm erscheint als Fussgaenger. Andere Luftfahrzeuge werden durch die
Landung nicht automatisch zu Fussgaengern.

Es muessen immer alle ausgewaehlten Bedingungen passen. Sind keine
Funkquellen oder keine Zielarten angehakt, erscheinen keine Piloten auf dem
Display. Empfang, Weiterleitung und Dashboard werden durch diese Displayfilter
nicht abgeschaltet.

### Favoriten

Es gibt **sechs geordnete Favoriten**. Trage in **Adresse / Name** einen
empfangenen Namen oder eine Adresse ein, zum Beispiel `FANET:ABC123`.
Ein optionaler **Anzeigename** wie `Anna` ersetzt den angezeigten Namen.
Leere Favoritenfelder werden nicht verwendet.

Moegliche Adressformen sind `FANET:ABC123`, `FLARM:ABC123`, `ADSL:ABC123`
oder eine sechsstellige Hex-Adresse. Namen muessen genau mit dem empfangenen
Namen uebereinstimmen.

Sendet derselbe Pilot unter unterschiedlichen Adressen, kannst du sie in
einem Favoriten zusammen eintragen, beispielsweise
`FANET:ABC123,FLARM:DEF456,ADSL:123456`.
Pro Funkverfahren ist dabei eine Adresse moeglich. Gleiche Adressen werden
automatisch gemeinsam angezeigt; gleiche Namen allein reichen dafuer nicht.

**Nur Favoriten anzeigen** blendet alle anderen Ziele aus. Auch Favoriten
muessen empfangen werden und zu den ausgewaehlten Funkquellen und Zielarten
passen. Ohne passende Favoriten bleibt die Pilotenanzeige leer.

## Das Radar verstehen

![Beispiel: Radar mit Pilotenliste und ausgewaehltem Wetter-Widget](images/bedienung-radar.png)

*Beispielanzeige mit erfundenen Pilotennamen und einer ausgewaehlten
Wetterstation. Die Werte sind keine Live-Auskunft.*

Die Station liegt in der Mitte. **Norden ist oben.** Die Entfernungskreise
zeigen Abstaende zur Station; jeder zweite Kreis ist beschriftet. Der
angezeigte Radius passt sich den Zielen automatisch an.

Symbole unterscheiden Gleitschirme, Luftfahrzeuge und Fussgaenger. Die
Flugspur zeigt nur die letzten drei Minuten empfangener Positionen.
Verbindungen zwischen einzelnen Punkten sind keine lueckenlose Messung des
tatsaechlichen Flugwegs.

Rechts steht die Pilotenliste. Je nach verfuegbarem Platz erscheinen Name,
Hoehe ueber dem Meer, Steigen/Sinken und Entfernung. In groesseren Zeilen
kommen Quelle, Alter, Geschwindigkeit und Kurs hinzu. `Zu Fuss` bezeichnet
ein Fussgaengerziel. Die Seitenanzeige zeigt, wenn die Liste blaettert.

Empfangene Favoriten stehen bevorzugt vorn. Ist rechts unten ein Widget
eingeschaltet, bleiben darueber vier Listenplaetze. Fuellen Favoriten diese
Plaetze, blaettert die gesamte priorisierte Liste, damit weitere Ziele
trotzdem sichtbar werden.

**Nach drei Minuten ohne neue Positionsmeldung verschwindet ein Ziel** aus
Radar und Liste, auch ein Favorit. Es erscheint bei neuem Empfang wieder.
Erst wenn kein passendes Ziel mehr angezeigt wird, beginnt der eingestellte
Wechsel zu Widgets oder Wetterbericht.

## Bis zu zwoelf Wetterstation-Widgets einrichten

Oeffne unter **Display** das Untermenue **Wetterstation widgets**.
Es gibt **Widget 1 bis Widget 12**. Alle Eintraege sind voneinander unabhaengig;
keine Beispielstation ist fest vorgegeben.

### Ein Widget ausfuellen

1. Waehle die gewuenschte Station auf **breezedude.de** aus.
2. Lies die Stations-ID aus der Adresszeile ab. Beispielsweise bedeutet
   `?id=w77800` die ID `77800`. Das ist nur ein Beispiel fuer die Schreibweise.
3. Oeffne den gewuenschten Widget-Eintrag und trage die ID ein. Mit und ohne
   fuehrendes `w` ist moeglich.
4. Stelle Darstellung, Zeitraum, Einheit und Zeitzone ein.
5. Entscheide, ob dieser Eintrag auch ohne Piloten auf den Widgetseiten
   erscheinen soll.
6. Klicke **Display speichern** und pruefe die Bestaetigung.

| Einstellung je Eintrag | Bedeutung |
|---|---|
| **Breezedude-Stations-ID** | Gewuenschte Station; leer bedeutet unbenutzter Eintrag |
| **Darstellung** | Windverlauf, Windverlauf mit Windrose, aktueller Wind ohne Verlauf oder Windrose ohne Verlauf |
| **Zeitraum (Minuten)** | Rueckblick von 30 bis 360 Minuten in 30-Minuten-Schritten |
| **Einheit** | km/h, Knoten oder m/s; fuer jeden Eintrag separat |
| **IANA-Zeitzone** | Zeitzone der Widget-Uhrzeiten; fuer Deutschland normalerweise `Europe/Berlin` |
| **Ohne Piloten auf eigener Widgetseite anzeigen** | Diesen Eintrag in den Seitenwechsel aufnehmen |

Verlauf und Windrose kannst du damit fuer jeden Eintrag unabhaengig ein- oder
ausblenden. Ohne Verlauf bleiben die aktuellen Werte und gegebenenfalls die
Windrose sichtbar. Durchschnitt, Boeenspitze und Windrose beziehen sich
weiterhin auf den eingestellten Zeitraum.

Du kannst zwoelf verschiedene Stationen oder dieselbe Station mehrfach mit
unterschiedlichen Darstellungen einrichten. Ein Eintrag ohne ausgefuellte ID
wird nicht angezeigt. Zum Entfernen die ID leeren; ist der Eintrag als
Radar-Widget ausgewaehlt, gleichzeitig dort einen anderen Eintrag oder
**Kein Radar-Widget** waehlen.

### Was das Widget zeigt

![Beispiel: eine Wetterstation auf einer eigenen Seite](images/bedienung-widget.png)

*Original-Widget der Beispielstation 47800. Andere IDs sind frei waehlbar;
die abgebildeten Messwerte sind nicht aktuell.*

Die grosse Zahl zeigt den aktuellen Wind. Daneben stehen unter anderem
Durchschnitt und staerkste Boee fuer den gewaehlten Rueckblick.
Die Balken zeigen den mittleren Wind je Zeitraum, ihre helleren Aufsaetze
die Boeenspitzen. Pfeile zeigen, **wohin der Wind weht**. Ein blasser Pfeil
weist auf stark wechselnde Windrichtung hin.

Die zusaetzliche Windrose zeigt die Herkunftsrichtungen der Messungen;
aeltere Messungen erscheinen blasser. Farben der Internetdarstellung werden
auf dem Display durch Schwarz-Weiss-Abstufungen dargestellt. **Schrift und
Zahlen sind immer durchgehend schwarz**, ohne graue Rasterung. Grautoene
werden nur fuer Flaechen verwendet; Rahmen und Balkenkonturen sind duenne
schwarze Linien. Eine Anzeige
durch Beruehren oder mit der Maus gibt es auf dem Display nicht.

**Messalter und Abrufalter sind nicht dasselbe:** Die Zeitangabe im Widget
bezieht sich auf die Messung der Wetterstation. **Abruf vor ...** unter dem
Widget beschreibt, wann die Station das Widget zuletzt aus dem Internet
geladen hat. Ein frischer Abruf macht eine alte Messung nicht aktuell.

Fuer Widgets braucht die Station eine Internetverbindung und eine aktuelle
Uhrzeit. Neue Abrufe erfolgen hoechstens einmal pro Minute je verwendetem
Eintrag; haeufigeres Umschalten bringt keine schnelleren Messwerte.
Bei Fehlern bleibt ein vorhandenes Bild mit Hinweis stehen. Nach mehr als
15 Minuten ohne erfolgreichen Abruf erscheint **VERALTET**. Mehr aktivierte
Widgets bedeuten mehr Internet-Datenverbrauch.

### Ein bestimmtes Widget im Radar

Aktiviere **Widget im Radar aktivieren** und waehle unter
**Bestimmtes Widget rechts unten im Radar** den gewuenschten Eintrag.
Dieser braucht eine ausgefuellte Stations-ID.

Die Auswahl bleibt fest: Das Radar wechselt nicht selbst zwischen allen
zwoelf Eintraegen. Ob derselbe Eintrag zusaetzlich auf den Widgetseiten
erscheint, bestimmst du mit dessen eigener Seiten-Auswahl.

**Empfangene Funk-Wetterstationen sind davon getrennt:** Sie bleiben unter
**Dashboard / Weather stations** sichtbar und werden wie eingestellt
weitergegeben. Auf dem Display erscheinen stattdessen die von dir
ausgewaehlten Internet-Widgets.

## Seitenwechsel ohne angezeigte Piloten

Solange passende Piloten angezeigt werden, bleibt das Radar sichtbar.
Sind keine mehr vorhanden, gelten die Einstellungen im Untermenue
**Wetterstation widgets**:

| Gewuenschte Anzeige | So einstellen |
|---|---|
| Nur Wettervorhersage | Bei allen Widgets die eigene Widgetseite abwaehlen; **Wetterbericht im Seitenwechsel anzeigen** einschalten |
| Nur ein Widget | Nur diesen Eintrag fuer die Widgetseiten auswaehlen; Wetterbericht ausschalten |
| Mehrere Widgets einzeln nacheinander | Gewuenschte Eintraege fuer Widgetseiten auswaehlen; **Kachelansicht** und Wetterbericht ausschalten |
| Widgets einzeln und Wetterbericht im Wechsel | Gewuenschte Eintraege auswaehlen; Kachelansicht ausschalten; Wetterbericht einschalten |
| Mehrere Widgets zusammen | **Kachelansicht** einschalten; Wetterbericht nach Wunsch ein- oder ausschalten |

**Seitenwechsel ohne angezeigte Piloten (Sekunden)** bestimmt die
Anzeigedauer einer Seite: 10-120 Sekunden in 10er-Schritten.
Die Widgets erscheinen in der Reihenfolge ihrer Eintraege, danach folgt
gegebenenfalls der Wetterbericht. Bei nur einer Seite bleibt diese stehen.

![Beispiel: vier Widgets gemeinsam auf einer Seite](images/bedienung-widgetkacheln.png)

*Layoutbeispiel mit den vier Darstellungen derselben Beispielstation:
oben mit Verlauf, unten ohne Verlauf, jeweils ohne und mit Windrose.
Im Alltag kannst du dafuer vier unterschiedliche Stationen waehlen.*

Es stehen **bis zu vier Widgets auf einer Kachelseite**. Zwoelf ausgewaehlte
Eintraege ergeben drei Kachelseiten oder zwoelf Einzelseiten; mit
eingeschaltetem Wetterbericht kommt eine weitere Seite dazu.

Sind keine Widgetseiten und kein Wetterbericht ausgewaehlt, erscheint
**Keine Widgetseiten aktiviert**. Sobald wieder ein passendes Pilotenziel
angezeigt wird, kehrt die Anzeige automatisch zum Radar zurueck.

## Wetterbericht lesen

![Beispiel: Wetterbericht fuer drei Tage](images/bedienung-wetterbericht.png)

*Beispielwerte zur Erlaeuterung; keine aktuelle Vorhersage.*

Der **Wetterbericht** zeigt drei Tage fuer den gespeicherten
**Stationsstandort**, nicht fuer die ausgewaehlte Widget-Wetterstation.
Die Seite enthaelt je Tag:

- Datum und Wettersymbol
- niedrigste und hoechste Temperatur
- Niederschlagssumme
- hoechsten Wind und staerkste Boee
- Angabe der zugrunde liegenden Vorhersage und Datenabdeckung

**ICON-D2** und **ICON-EU** bezeichnen unterschiedliche Wettervorhersagen.
Da ICON-D2 nur bis 48 Stunden reicht, koennen spaetere Stunden aus ICON-EU
stammen. Bei gemischter Abdeckung steht **ICON-D2 + ICON-EU** dabei.
Hinweise auf fehlende Stunden, Abruffehler oder veraltete Daten beachten;
fehlende Werte sind keine Nullwerte.

Die Vorhersage benoetigt Internet, aktuelle Uhrzeit und den eingerichteten
Stationsstandort. Normalerweise wird sie stuendlich erneuert, nach Fehlern
fruehestens nach fuenf Minuten erneut versucht. Nach drei Stunden ohne
erfolgreiche Aktualisierung gilt sie als veraltet.

## Weitere WLAN-Funktionen

### Dashboard: empfangene Daten ansehen

**Weather stations** zeigt ueber Funk empfangene Stationen mit Wind, Boeen,
Temperatur und weiteren verfuegbaren Werten. Klicke eine Station fuer Details
an. Diese Liste ist nicht die Liste deiner Internet-Widgets. Hier kann auch
Luftfeuchte stehen; auf den Displayseiten wird sie nicht dargestellt.

**Live traffic** zeigt empfangene Luft- und Bodenziele samt Quelle, Zustand,
Entfernung und weiteren Daten. Die Webliste und das Display koennen wegen
der Displayfilter und unterschiedlicher Anzeigedauern voneinander abweichen.

Die Uebersicht und Verlaufskurven helfen einzuschaetzen, ob Daten empfangen
werden und die WLAN-Verbindung stabil ist. Empfangsaktivitaet und WLAN-Signal
lassen sich ueber die letzten 24 Stunden ansehen. Ein fehlender Wert
bedeutet nicht automatisch einen gemessenen Wert von null.

### Tools

**Sensor firmware update** zeigt den Fortschritt einer laufenden
Sensoraktualisierung. Das ist keine Aktualisierung dieser Bodenstation.

**Repeater analysis** zeigt, welche empfangenen Meldungen auch ueber
Weiterleitungsstationen ankamen. Du kannst Zeitfenster von 5, 15, 30 oder
60 Minuten waehlen und die Paketliste aufklappen. **Reset** setzt die
Auswertung zurueck, nicht deine Stationseinstellungen.

**APRS / OGN console** zeigt Meldungen der entsprechenden Weiterleitung.
Bei ausgeschalteter OGN-Freigabe erscheint dort nichts. **Clear** leert die
Meldungsanzeige, schaltet aber keine Weiterleitung ab.

### Limit access: Einstellungen schuetzen

Unter **Settings / Limit access** kannst du ein Zugriffspasswort setzen,
aendern oder entfernen. Neues Passwort zweimal eingeben und mit
**Set password** beziehungsweise **Change password** bestaetigen.

Der Schutz verhindert unberechtigte Aenderungen, verbirgt aber nicht die
lesbaren Stationsdaten vor anderen Teilnehmern desselben Netzes.
WLAN-Passwoerter und Zugriffspasswort getrennt behandeln und nur in einem
vertrauenswuerdigen Netzwerk verwalten.

### System: Portal, Neustart und Sicherung

**Breezedude portal:** Mit **Link to my Breezedude account** kannst du die
Station deinem Konto zuordnen. Dafuer muessen Diagnosemeldungen freigegeben
und vom Dienst angenommen sein; fuer Aenderungen musst du entsperrt sein.
Den angezeigten einmaligen Verknuepfungslink innerhalb von 15 Minuten
verwenden. Fehlermeldungen des Portals beachten.

**Restart** startet die Station neu. Dabei wird die Verbindung
voruebergehend unterbrochen; die gespeicherten Einstellungen bleiben bestehen.

**Export configuration** sichert die Einstellungen einschliesslich
Display, Favoriten und Widgets. **Achtung: Die Sicherung enthaelt auch
Passwoerter.** Bewahre sie geschuetzt auf und veroeffentliche sie nicht.
Mit **Import configuration** waehlst du eine vorherige Sicherung aus.
Ergebnis pruefen und gegebenenfalls mit dem wiederhergestellten WLAN
neu verbinden.

Die **System console** zeigt Betriebs- und Fehlermeldungen. Die zusaetzlichen
Detail-Schalter fuer den normalen Betrieb ausgeschaltet lassen; insbesondere
Empfangsdetails koennen den regulaeren Empfang beeinflussen.
Die automatische oder manuelle Aktualisierung der Bodenstation ueber diese
WLAN-Oberflaeche wird in dieser Ausgabe nicht angeboten.

## Haeufige Fragen

| Beobachtung | Was du pruefen kannst |
|---|---|
| Ich sehe Piloten im Dashboard, aber nicht auf dem Display. | Display aktiv? Funkquelle und Zielart angehakt? **Nur Favoriten anzeigen** eingeschaltet? Passt der Favorit genau? |
| Es erscheint Wetter, obwohl noch etwas empfangen wird. | Entscheidend sind die nach deinen Displayfiltern angezeigten Piloten, nicht saemtliche empfangenen Meldungen. |
| Nach dem letzten Empfang bleibt das Radar noch stehen. | Ein Ziel bleibt bis zu drei Minuten nach der letzten Positionsmeldung sichtbar. Danach beginnt der Seitenwechsel. |
| Ich habe etwas geaendert, aber das Display reagiert nicht. | **Display speichern** statt nur **Save** verwendet? Erfolgsmeldung abgewartet? Die Anzeige aktualisiert sich nicht sofort; einige Sekunden warten. |
| Das Bild bleibt trotz ausgeschaltetem Display sichtbar. | Das letzte Bild kann stehen bleiben. Zum Aktualisieren **Display aktiv** wieder einschalten und speichern. |
| Ein Widget fehlt. | Richtige Stations-ID? Fuer Widgetseiten ausgewaehlt oder als Radar-Widget gewaehlt? Internet und angezeigten Fehler pruefen. |
| Das Widget zeigt alte Werte. | Messalter im Widget und **Abruf vor ...** darunter getrennt pruefen. Auch die Wetterstation selbst kann laenger keine neue Messung geliefert haben. |
| Es steht **Keine Widgetseiten aktiviert** da. | Mindestens einen ausgefuellten Widget-Eintrag fuer Seiten auswaehlen oder den Wetterbericht einschalten. |
| Der Wetterbericht passt zum falschen Ort. | Gespeicherten Standort unter **Station** pruefen. Die Widget-ID bestimmt nicht den Vorhersageort. |
| Alle Eingabefelder sind gesperrt. | Mit **Unlock** entsperren; einige grundsaetzlich nicht verfuegbare Optionen bleiben trotzdem grau. |
| Empfangene Wetterstationen erscheinen nicht als Display-Widget. | Im Dashboard empfangene Stationen und Internet-Widgets sind getrennt. Gewuenschte Breezedude-ID unter **Display / Wetterstation widgets** eintragen. |
| Fuer eine Aenderung kommt eine Fehlermeldung. | Eingabe korrigieren, erneut mit dem passenden Knopf speichern und die Bestaetigung abwarten. Die Oberflaeche gegebenenfalls neu laden. |
