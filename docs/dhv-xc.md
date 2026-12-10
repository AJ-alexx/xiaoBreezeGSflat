# DHV-XC: Machbarkeit und noch offene Freigabe

Recherche vom 10.12.2026. **Keine DHV-XC-Funktion in flat.20-testneobeta2.**
Keine Passwoerter, Tokens, Cookies oder privaten Flugdaten abgefragt/gespeichert.

## Gewuenschtes Ergebnis

Im WLAN-Einstellbereich ein Abschnitt **DHV-XC / Mein Verein** mit bis zu
drei frei waehlbaren, standardmaessig leeren Vereinen. Beispiel des Nutzers:
**1. Bamberger Gleitschirm Club e. V.**, Ausgangsseite
<https://de.dhv-xc.de/flights>. Keine fest verdrahtete Vereins-ID.

Je Verein eigene 800x480-Schwarzweiss-Displayseiten mit **sechs Fluegen pro
Seite** als Ziel, gut sichtbarem Vereinsnamen, Flugdatum und Seitenstand.
Die Daten eines Flugs bleiben zusammen: Pilot, Ort, XC-Punkte, XC-Strecke km,
km/h, Start-/Landezeit und Dauer. Alle Fluege des juengsten tatsaechlich
belegten Vereinstages vollstaendig paginieren (6/7/12/13 -> 1/2/2/3 Seiten).
Bei weniger als sechs Fluegen nur die benoetigten aelteren Vereinsfluege
nachladen; keine Begrenzung auf den aktuellen Monat oder das aktuelle Jahr.
Dann Datum **pro Flug**, nicht ein irrefuehrendes gemeinsames Tagesdatum.
Tage absteigend, innerhalb eines Tages XC-Punkte absteigend und stabiler
Gleichstandsentscheid. Keine Vermischung mit anderen Vereinen/globalen Fluegen.
Sechs lesbare Zeilengruppen sind ein Ziel, **kein hier verifiziertes Layout**.

## Oeffentlich belegte Anhaltspunkte

- Die [offizielle DHV-XC-Beschreibung](https://www.dhv.de/wettbewerb/dhv-xc/)
  beschreibt das Flugbuch und Vereinswertungen.
- Die [offiziellen Releaseinformationen](https://de.dhv-xc.de/info/lavora-con-noi)
  nennen den Klick auf Vereine in Vereinswertungen als Weg zu deren Flugliste.
  Sie unterscheiden ausserdem private, nur fuer den Piloten sichtbare Fluege.
- Oeffentlich indexierte Vereins-Fluglisten verwenden `clubde[]` und
  `l-clubde[]`. Das belegt einen Vereinsfilter, **nicht** die korrekte ID des
  Bamberger Vereins und auch nicht dessen aktuelle API-Semantik.
- Der oeffentliche Client [DACHS](https://github.com/KaiWissel/DACHS)
  referenziert in `config.mjs` und `utils/url-helper.mjs`
  `https://en.dhv-xc.de/api/fli/flights`, Datumsgrenzen `d0`/`d1` und
  `navpars` mit `start`, `limit` und Sortierung nach `FlightDate`/
  `BestTaskPoints`. `index.mjs` wertet `meta.totalCount` und `data` aus.
  Dies ist ein **belegter Clientvertrag**, keine hier erfolgreich empfangene
  aktuelle API-Antwort.
- Auch [xccat](https://github.com/abbbi/xccat) verwendet diesen Endpunkt
  ohne Login, mit Tagesparameter `d`. Die aelteren Clients unterscheiden sich
  teilweise in Feldschreibung/Antwortschema. Ungepruefte Uebernahme waere
  deshalb nicht zuverlaessig.

Direktversuche mit `curl`, Webabruf und Browser auf
`https://de.dhv-xc.de/flights` sowie `curl` auf den belegten englischen
API-Endpunkt scheiterten hier an **DNS / ERR_NAME_NOT_RESOLVED**,
nicht an einem nachgewiesenen Loginzwang. Es wurde weder ein Verein
identifiziert noch ein letzter Flugtag verifiziert.

## Was fuer eine tragfaehige Umsetzung noch fehlt

1. Einen **oeffentlichen, bereits auf den gewuenschten Verein gefilterten
   Link** im eigenen Browser kopieren. Der reine Vereinsname und die
   allgemeine Flugliste reichen fuer eine bestaetigte ID nicht.
2. Sobald Zugriff moeglich ist: Vereinsfilter direkt am API-Endpunkt
   verifizieren, serverseitig absteigend nach Flugdatum den letzten
   belegten Tag bestimmen, dessen Gesamttrefferzahl/Pagination kontrollieren.
   Nie auf globale Fluege zurueckfallen, wenn der Filter leer/ungueltig ist.
3. Feldbedeutungen und Einheiten pruefen, besonders XC-Kilometer vs. geflogene
   Strecke und Geschwindigkeit. Start/Landung/Datumsgrenzen samt Quellzeitzone
   pruefen; bei fehlender Geschwindigkeit `n.v.` statt erfundener km/h.
4. DHV-Nutzungsbedingungen/Betreiberfreigabe fuer einen sparsamen
   automatischen Abruf pruefen. Oeffentliche Lesbarkeit allein belegt
   keine dokumentierte, dauerhaft freigegebene Integrations-API.
5. Danach begrenzte Antwort-/Flugmengen, Cachealter und Fehlerdarstellung
   festlegen: grosse Listen/JSON/HTTP ausschliesslich PSRAM, keine neue Task,
   vorhandener serialisierter Netzwerkdienst und **ein** Displayframebuffer.
   Falls ein Ressourcenlimit alle Fluege eines Tages verhindert, das offen
   entscheiden/anzeigen, nicht still die erste API-Seite abschneiden.
   Sechserlayout und Mehrvereins-/Monats-/Jahres-/Pagingfaelle dann wirklich
   rendern und testen.

## Anmeldung

Nach den offiziellen Releaseinformationen gibt es Browseranmeldung mit
XC- oder DHV-Serviceportal-Zugang und Verknuepfung der Mitgliedschaft.
Eine fuer diese Firmware nutzbare, offiziell dokumentierte API-/OAuth-
Autorisierung wurde **nicht** verifiziert. Falls oeffentliche Vereinsfluege
nicht reichen, ist der naechste Schritt eine Betreiberanfrage nach einem
erlaubten API-/Tokenweg, **nicht** ein Passwort im Chat, Sessioncookie-Export,
Browser-Scraping oder Umgehung von Anmelde-/CAPTCHA-Schutz.
