# ENTWURF: Fluggelände heute und 2-Tage-Seite

**Stand: Entwurf zur Freigabe. Nichts davon ist in der Firmware.** Die Bilder
stammen aus `render_tagesseiten_entwurf.py` und zeigen ausschließlich
erfundene BEISPIELDATEN (Geländenamen, Wind, Wetter). Es wird nichts
abgerufen.

| Bild | Inhalt |
|---|---|
| `fluggelaende-heute-entwurf.png` | Heute 09–19 Uhr, 5 Gelände, große Darstellung |
| `fluggelaende-heute-entwurf-viele.png` | Heute, 12 von 17 Geländen, kleinste Darstellung mit Folgeseite |
| `fluggelaende-2tage-entwurf.png` | Morgen/übermorgen 09/12/15/18 Uhr, 5 Gelände |
| `fluggelaende-2tage-entwurf-viele.png` | 2 Tage, 12 von 15 Geländen mit Folgeseite |

Jedes Bild gibt es zusätzlich doppelt vergrößert als `…@2x.png`.

## Was die Seiten zeigen

- **Heute:** je Gelände eine Zeile, je Stunde 09–19 eine Spalte. Sortiert
  nach der Zahl fliegbarer Stunden, längste zuerst, bei Gleichstand das
  nähere Gelände.
- **2 Tage:** dieselbe Tabelle mit 4 Zeitpunkten je Tag. Im Feld stehen
  Wind in Startplatzhöhe und Bodenböe (`18/30`).
- **Fliegbar** heißt hier nur: Wind, Böe und Windrichtung liegen laut Modell
  innerhalb der eingestellten Grenzwerte und der Startrichtung des Geländes.
  Die Fußzeile sagt das auf jeder Seite, zusammen mit „keine Flugfreigabe“.
- **Symbol:** schwarzer Halbkreis, runde Seite zeigt in die Startrichtung;
  der Pfeil ist der Wind (Strömungsrichtung, Nord oben).
- `-` = außerhalb der Grenzwerte, `?` = keine Daten. Es wird nichts geschätzt.

## Wettersymbole: woher sie kommen

Eine gemeinsame Symbolzeile kann nicht für jedes Gelände stimmen. Der
Entwurf löst das so und beschriftet es auf der Seite:

- Die Symbolzeile oben ist das **Wetter am Stationsstandort**, ausdrücklich
  „nicht je Gelände“.
- Meldet die **eigene Ortsprognose eines Geländes** für eine fliegbare
  Stunde Regen oder Gewitter, steht im Feld dieses Geländes ein kleines
  Regen- bzw. Blitzzeichen.

Alternativen, falls das nicht gewünscht ist: ein eigenes kleines Symbol in
jedem Feld (passt nur bei wenigen Geländen) oder gar keine gemeinsame Zeile.

## Anpassung an die Geländezahl und Überlauf

- Die Zeilenhöhe ergibt sich aus der Zahl der Gelände. Bis etwa 6 Gelände
  steht das Symbol über dem Wert, mit zweiter Zeile unter dem Namen
  (Startrichtung, Dauer, Entfernung). Darüber stehen Symbol und Wert
  nebeneinander.
- Höchstens 12 Gelände je Seite. Weitere kommen auf Folgeseiten; die
  Kopfzeile nennt „12 von 17 fliegbar | 5 auf Folgeseite“. Es wird nichts
  stillschweigend weggelassen.
- Zu lange Namen werden wie in der Firmware mit `..` gekürzt. In der
  kleinsten Darstellung entfällt die Daueranzeige (`8h`) bei Namen, neben
  denen sie keinen Platz hat.

## Was die Firmware dafür noch nicht hat

- Die Stationsprognose speichert je Tag nur drei Wettercodes (09/12/18 Uhr).
  Stündliche Stationssymbole und der Zeitpunkt 15 Uhr brauchen eine
  Erweiterung.
- Die Geländeprüfung rechnet bisher mit drei Zeitpunkten je Tag (09/12/18).
  Stündliche Prüfung für heute und 09/12/15/18 für die Folgetage sind neu.
- Die Ortsprognose jedes Geländes liefert stündlichen Wind, Böe und
  Wettercode bereits für 09–20 Uhr an allen drei Tagen.

## Offene Entscheidungen

1. Wettersymbole wie gezeichnet (Station oben, Regen/Gewitter je Gelände im
   Feld) oder eine der Alternativen?
2. Halbkreis: Gelände mit mehreren oder sehr breiten Startsektoren werden
   auf eine Richtung vereinfacht. Reicht das, oder soll der tatsächliche
   Sektor gezeichnet werden?
3. Höchstens 12 Gelände je Seite mit Folgeseiten, oder lieber weniger und
   größer?
