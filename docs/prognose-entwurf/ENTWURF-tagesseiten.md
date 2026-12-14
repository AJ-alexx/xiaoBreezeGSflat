# ENTWURF: Fluggelände heute und 2-Tage-Seite

**Stand: Entwurf zur Freigabe. Nichts davon ist in der Firmware.** Die Bilder
stammen aus `render_tagesseiten_entwurf.py` und zeigen ausschließlich
erfundene BEISPIELDATEN (Geländenamen, Wind, Wetter). Es wird nichts
abgerufen.

| Bild | Inhalt |
|---|---|
| `fluggelaende-heute-entwurf.png` | Heute 09–19 Uhr, 5 Gelände, große Darstellung |
| `fluggelaende-heute-entwurf-viele.png` | Heute, 10 von 17 Geländen, kleinste Darstellung mit Folgeseite |
| `fluggelaende-2tage-entwurf.png` | Morgen/übermorgen 09/12/15/18 Uhr, 5 Gelände |
| `fluggelaende-2tage-entwurf-viele.png` | 2 Tage, 10 von 17 Geländen mit Folgeseite |
| `fluggelaende-symbole-entwurf.png` | Erläuterung des Startrichtungs-Symbols, kein Displayinhalt |

Jedes Bild gibt es zusätzlich doppelt vergrößert als `…@2x.png`.

## Was die Seiten zeigen

- **Heute:** je Gelände eine Zeile, je Stunde 09–19 eine Spalte. Sortiert
  nach der Zahl fliegbarer Stunden, längste zuerst, bei Gleichstand das
  nähere Gelände.
- **2 Tage:** dieselbe Tabelle mit 4 Zeitpunkten je Tag.
- **Wert im Feld, auf beiden Seiten:** `23/30` = Wind in Startplatzhöhe /
  Bodenböe in km/h.
- **Fliegbar** heißt hier nur: Wind, Böe und Windrichtung liegen laut Modell
  innerhalb der eingestellten Grenzwerte und der Startsektoren des Geländes.
  Die Fußzeile sagt das auf jeder Seite, zusammen mit „keine Flugfreigabe“.
- `-` = geprüft und außerhalb der Grenzwerte, `?` = keine Daten. Es wird
  nichts geschätzt.

## Startrichtungs-Symbol

Das Symbol ist das der bestehenden Geländeübersicht (`siteCompass` in
`display_render.cpp`), nicht neu erfunden:

- Kreis mit Nord oben. Jede Startrichtung des Geländes ist ein schwarzer
  Sektor von 22,5° um ihre Himmelsrichtung. Das Datenmodell kennt 16
  Richtungen (N, NNO, NO … NNW) als Bitmaske; S, SSW und SW sind drei
  verschiedene Sektoren.
- Nur „S“ ist also ein schmaler Keil, „S-SW“ drei Keile nebeneinander,
  getrennte Richtungen („O W“) getrennte Keile.
- Rundumstarter (alle 16 Richtungen) haben einen fetten Ring statt einer
  vollen Scheibe.
- Gelände ohne Richtungsangabe passen nach der bestehenden Regel zu keinem
  Wind und erscheinen nicht.
- **Windpfeil:** Er steht außen am Kreis auf der Seite, aus der der Wind
  kommt (meteorologische Richtung), und seine Spitze zeigt zur Kreismitte,
  also in Strömungsrichtung. Der Wind passt, wenn der Pfeil auf einen
  schwarzen Sektor zeigt (`siteMatchesWind`).

In der Geländedatenbank haben von 982 Geländen 436 genau eine Richtung, 228
zwei getrennte Einzelrichtungen und 21 sind Rundumstarter.

## Wettersymbole: woher sie kommen

Eine gemeinsame Symbolzeile kann nicht für jedes Gelände stimmen. Der
Entwurf löst das so und beschriftet es auf der Seite:

- Die Symbolzeile oben ist das **Wetter am Stationsstandort**, ausdrücklich
  „nicht je Gelände“.
- Meldet die **eigene Ortsprognose eines Geländes** für eine fliegbare
  Stunde Regen oder Gewitter, steht im Feld dieses Geländes ein kleines
  Regen- bzw. Blitzzeichen.

## Anpassung an die Geländezahl und Überlauf

- Die Zeilenhöhe ergibt sich aus der Zahl der Gelände. Bis etwa 6 Gelände
  steht das Symbol über dem Wert, mit zweiter Zeile unter dem Namen
  (Startrichtungen, Dauer, Entfernung). Darüber stehen Symbol und Wert
  nebeneinander und das Symbol wird kleiner.
- Höchstens 10 Gelände je Seite. Weitere kommen auf Folgeseiten; die
  Kopfzeile nennt „10 von 17 fliegbar | 7 auf Folgeseite“. Es wird nichts
  stillschweigend weggelassen.
- Zu lange Namen werden wie in der Firmware mit `..` gekürzt. In der
  kleinsten Darstellung entfällt die Daueranzeige (`8h`) bei Namen, neben
  denen sie keinen Platz hat.
- Grenze der Lesbarkeit: In der kleinsten Darstellung ist der Kreis 16 px
  breit; ein einzelner Sektor ist dann etwa 3 px breit. S, SSW und SW sind
  noch unterscheidbar, aber knapp.

## Festgehaltene Anforderungen für die spätere Umsetzung

Vom Nutzer genannt, noch nicht umgesetzt:

1. **Leere Seiten entfallen.** Hat die Heute-Seite oder die 2-Tage-Seite
   keinen Eintrag, wird sie weder in der Automatik noch beim manuellen
   Blättern aufgerufen. Das gilt auch für Folgeseiten: es gibt sie nur,
   wenn sie mindestens ein Gelände enthalten.
2. **Fehlende Daten sind etwas anderes als „passt nicht“.** „Kein Eintrag“
   darf nur heißen, dass geprüft wurde und nichts passt. Fehlen
   Prognosedaten, darf die Firmware nicht so tun, als sei geprüft worden.
   Wie das angezeigt wird, wenn die Seite dann ganz entfällt, ist offen
   (siehe Entscheidung 3).
3. **Gruppenbild „Fluggelände & Prognose“.** Sitzender und startender
   Pilot sind ausschließlich die zwei Bildvarianten dieser einen Gruppe:
   - startender Pilot, wenn heute mindestens ein Gelände anhand vorhandener
     gültiger Wetter- und Grenzwertdaten als passend ausgewertet ist;
   - sitzender Pilot, wenn kein Gelände passt.
   Fehlende Daten dürfen nie als Flugmöglichkeit erscheinen. Das Bild darf
   nicht wie eine Flugfreigabe wirken.
4. **Offen/geschlossen auf jedem Gruppenbild.** Alle Gruppenbilder zeigen
   ihren eigenen Zustand „Gruppe offen“ bzw. „Gruppe geschlossen“, auch
   beide Varianten von „Fluggelände & Prognose“. Offen: die nichtleeren
   Inhaltsseiten der Gruppe sind erreichbar. Geschlossen: sie bleiben
   verborgen.
5. **Andere Gruppen behalten ihre Bildlogik.** Insbesondere das Empfangsbild
   bleibt vom Empfang abhängig (Antenne allein bzw. Antenne mit
   Gleitschirmflieger). Kein anderes Gruppenbild wird durch die
   Pilotenbilder ersetzt.

Stand der Firmware dazu (unverändert, nur zur Einordnung):

- Die Gruppe heißt dort „Fluggelände“; das Gruppenbild hat bereits zwei
  Varianten (Startbild, sitzender Pilot), und alle fünf Gruppenbilder
  tragen „Gruppe offen“ bzw. „Gruppe geschlossen“.
- Die Variante richtet sich bisher nach der bestehenden Tagesprüfung mit
  drei Zeitpunkten (09/12/18 Uhr), nicht nach der stündlichen Heute-Seite.
- Die bestehende Prüfung zeigt den sitzenden Piloten auch dann, wenn heute
  kein Gelände angezeigt wird, weil Daten fehlen. Das unterscheidet
  „geprüft, passt nicht“ noch nicht von „keine Daten“.
- Die Umbenennung der Beschriftung in „Fluggelände & Prognose“ ist noch
  nicht erfolgt.

## Was die Firmware für die Seiten noch nicht hat

- Die Stationsprognose speichert je Tag nur drei Wettercodes (09/12/18 Uhr).
  Stündliche Stationssymbole und der Zeitpunkt 15 Uhr brauchen eine
  Erweiterung.
- Die Geländeprüfung rechnet bisher mit drei Zeitpunkten je Tag (09/12/18).
  Stündliche Prüfung für heute und 09/12/15/18 für die Folgetage sind neu.
- Die Ortsprognose jedes Geländes liefert stündlichen Wind, Böe und
  Wettercode bereits für 09–20 Uhr an allen drei Tagen.

## Offene Entscheidungen

1. Wettersymbole wie gezeichnet (Station oben, Regen/Gewitter je Gelände im
   Feld)?
2. Symbolgröße: höchstens 10 Gelände je Seite wie gezeichnet, oder weniger
   Gelände je Seite und dafür größere Symbole?
3. **Fehlende Daten.** Festgelegt ist nur: Datenmangel ist keine
   Flugmöglichkeit. Nicht festgelegt ist, was dann zu sehen ist. Zu
   entscheiden:
   - Gruppenbild: sitzender Pilot wie bei „passt nicht“, oder eine
     erkennbare Kennzeichnung „keine Daten“ (Texthinweis im Balken oder
     eigene Darstellung)?
   - Seiten: Entfällt eine Seite, die nur wegen fehlender Daten leer ist,
     ebenfalls, oder bleibt dafür ein Hinweis stehen?
   Bis zur Entscheidung wird hierzu keine Regel eingebaut.
4. Soll die Beschriftung des Gruppenbilds von „Fluggelände“ in „Fluggelände
   & Prognose“ geändert werden? Der längere Name passt in der großen Schrift
   nur gekürzt oder kleiner in den Balken.
