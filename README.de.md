# Grafite

[English](README.md) | [Italiano](README.it.md) | [Español](README.es.md) | [Français](README.fr.md) | **Deutsch** | [Português (Brasil)](README.pt-BR.md)

Alle deine Spiele an einem Ort: die von Steam, die du bei Epic Games, GOG und Amazon Games besitzt, die aus dem
Anwendungsmenü und die, die du woanders heruntergeladen hast. Geschrieben in C++ mit Qt 6, für Distributionen auf
Debian-Basis.

## Installieren

Am schnellsten geht es mit dem [fertigen Paket](https://github.com/crepuscolohh/grafite/releases/latest) für 64-Bit-PCs
(amd64). Es wurde auf einer Distribution auf Basis von Ubuntu 24.04 erstellt und enthält auch Grafite Pro, das
ausgeschaltet bleibt, bis du einen Schlüssel eingibst. Lade `grafite_0.5.0_amd64.deb` herunter und gib dann in dem
Ordner, in dem du es gespeichert hast, Folgendes ein:

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

Du kannst das Paket auch selbst erstellen. Dieses Repository enthält den kostenlosen Teil von Grafite. Erstelle sein
Paket mit `packaging/build-deb.sh`, nachdem du installiert hast, was unter [Kompilieren](#kompilieren) steht: Danach
liegt es im Ordner `dist`. Dann:

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

Nötig ist mindestens Qt 6.4, also Ubuntu 24.04, Debian 12 oder eine darauf aufbauende Distribution. Ein Paket passt zu der
Distribution, auf der es erstellt wurde: Lehnt `apt` es auf einer anderen ab, erstelle es dort neu.

Entfernen: `sudo apt remove grafite`. Die Bibliothek bleibt in `~/.local/share/grafite`, zusammen mit den Anmeldungen bei den
Shops: Um diese zu entfernen, nutze vorher „Abmelden“ in den Einstellungen.

## Benutzen

- **Spiel hinzufügen:** Zieh eine Datei oder einen Ordner ins Fenster oder drücke „Spiel hinzufügen“. Es gehen
  Linux-Programme, AppImages, `.exe`, Windows-Installationsprogramme, ROMs und ganze Ordner.
- **Shop verbinden:** Drücke in der Seitenleiste „Shop verbinden“ und folge den drei Schritten. Du meldest dich auf der Seite
  des Shops an, in deinem Browser; dann kopierst du die Adresse oder den Text am Ende, und Grafite erkennt ihn.
- **Installieren und aktualisieren:** Öffne ein Spiel aus dem Shop und drücke „Installieren“. Die Seite „Downloads“ (`Strg+J`)
  zeigt die Warteschlange und die Updates; ein angehaltener oder durch das Schließen von Grafite unterbrochener Download geht
  dort weiter, wo er war.
- **Deinstallieren:** über das Menü des Spiels. Bevor etwas gelöscht wird, zeigt Grafite den betroffenen Ordner.
- **Einstellungen eines Spiels:** Öffne seine Seite, Reiter „Start“. Dort wählst du Proton oder Wine, den Prefix, die Variablen
  und die Optionen, in derselben Schreibweise wie bei Steam (`VARIABLE=1 programm %command% -argument`).
- **Designs:** in den Einstellungen. Jedes Design lässt sich kopieren, bearbeiten, exportieren und importieren.
- **Was soll ich spielen?:** Du sagst, wie viel Zeit du hast, und Grafite schlägt ein spielbereites Spiel vor und sagt, warum.
- **Aus einem anderen Launcher kommen:** „Spiel hinzufügen“, „Aus einem anderen Launcher…“ findet die Spiele von Lutris, Heroic und
  Bottles und die, die du von Hand zu Steam hinzugefügt hast. Sie behalten Prefix, Argumente und Stunden; der andere Launcher
  funktioniert weiter wie bisher.
- **Ein Spiel finden:** Der Filterknopf verbindet Status, Bewertung, Genre, Shop und mehr. Mit `Strg` und Klick wählst du mehrere aus,
  um sie zusammen zu ändern. Ein Spiel, das du in mehreren Shops hast, lässt sich nur einmal zeigen.
- **Die Seite eines Spiels:** Halte fest, wie weit du bist und wie gut es dir gefällt. Auf Wunsch sucht Grafite Beschreibung,
  Neuigkeiten und was ProtonDB dazu sagt, wie es unter Linux läuft. Bei Steam-Spielen zeigt es die Errungenschaften.
- **Kostenlose Spiele:** die, die Epic gerade verschenkt, und die nächsten. Auf Wunsch sagt Grafite Bescheid, wenn sie wechseln.
- **Windows-Spiele:** „Proton-Versionen…“ in den Einstellungen lädt GE-Proton herunter. Im Reiter „Start“ eines Spiels fügst du mit
  einem Klick fehlende Komponenten hinzu (dafür brauchst du winetricks), dazu ein Bildraten-Limit, die Grafikkarte und Befehle
  davor und danach.
- **Speicherplatz:** die größten Spiele und die Windows-Dateien von Spielen, die du nicht mehr hast.
- **Immer zur Hand:** In den Einstellungen kannst du Grafite im Infobereich lassen, ein Design für die Nacht wählen und dir Bescheid
  sagen lassen, wenn eine neue Version da ist.
- **Ein Spiel startet nicht?** Auf seiner Seite prüft „Warum startet es nicht?“ das Spiel und liest die Fehler des letzten
  Starts. Wenn es geht, schlägt Grafite die Lösung vor und wendet sie mit einem Klick an.
- **Gerade heruntergeladene Spiele:** Landet im Download-Ordner etwas, das wie ein Spiel aussieht, bietet Grafite an, es
  hinzuzufügen. Das lässt sich in den Einstellungen abschalten, wo du auch die Erinnerung an Pausen findest.
- **Tastatur:** `Strg+K` öffnet die Schnellbefehle (Spiele, Seiten, Einstellungen), `Strg+F` sucht, Pfeile und `Eingabe` öffnen
  ein Spiel, `Esc` geht zurück.
- **Im Terminal:** `grafite run <id>` startet ein Spiel aus der Bibliothek.

## Grafite Pro

Vierzehn Extras, die du mit einem Schlüssel einschaltest. Alles andere ist kostenlos und bleibt es.

Der Code von Pro wird hier nicht veröffentlicht: Er steckt nur im [fertigen
Paket](https://github.com/crepuscolohh/grafite/releases/latest). Eine aus diesem Repository kompilierte Kopie hat alles
andere und nutzt dieselbe Bibliothek: Beim Wechsel zwischen beiden geht nichts verloren.

- **Kopien der Spielstände:** Wenn du aufhörst zu spielen, kopiert Grafite die Spielstände, falls sie sich geändert haben. Im
  Reiter „Spielstände“ des Spiels wählst du, zu welcher Kopie du zurückkehrst; vorher werden die jetzigen kopiert. Es bleiben
  die letzten 20 automatischen Kopien, dazu die, die du markierst. Jede Kopie ist ein gewöhnlicher Ordner mit Dateien, auch
  ohne Grafite lesbar.
- **Controller-Modus** (`F11`): deine Spiele im Vollbild, mit Controller oder Tastatur auszuwählen.
- **Fernbedienung per Telefon:** QR-Code scannen, dann Spiele per Telefon starten und beenden, ohne etwas zu installieren.
- **Statistik und dein Jahr:** wann du spielst, wie viel und was, mit einem Bild als Zusammenfassung zum Speichern.
- **Ziele:** zum Beispiel zwölf Spiele in diesem Jahr durchspielen oder höchstens zehn Stunden pro Woche spielen.
- **Wunschliste:** die Spiele, die du gern hättest, mit ihrem Preis bei Steam und dem niedrigsten bisher; auf Wunsch mit Hinweis, wenn er fällt.
- **Album:** die Bildschirmfotos vom Spielen, nach Spiel sortiert. Die Originale bleiben, wo sie sind.
- **Tagebuch:** Wenn du aufhörst, zwei Worte dazu, wo du stehst; beim nächsten Mal erinnert dich Grafite daran.
- **Startprofile:** dasselbe Spiel mit anderen Argumenten und Optionen, neben „Spielen“ auszuwählen.
- **Intelligente Sammlungen:** Sie füllen sich von selbst nach den Regeln, die du wählst.
- **Konzentration:** hält beim Spielen Benachrichtigungen zurück und den Bildschirm an; danach ist alles wieder wie vorher.
- **Downloads zur richtigen Zeit:** nur in bestimmten Stunden, auf Wunsch mit Ruhezustand oder Ausschalten am Ende.
- **Umzug:** die Bibliothek in einer einzigen Datei, zum Öffnen auf einem anderen Computer. Zum Öffnen brauchst du kein Pro.
- **Farben aus dem Spiel:** ein Hauch der Farbe des Titelbilds, solange du auf seiner Seite bist.

Einschalten: Einstellungen, „Grafite Pro ansehen“, Schlüssel einfügen. Das Netz ist nur in diesem Moment nötig, danach läuft es
auch offline. Wenn du den Computer wechselst, nutze „Diesen Computer trennen“, damit sein Platz frei wird. Läuft der Schlüssel
ab, bleibt dir, was du angelegt hast: Kopien lassen sich zurückholen, das Tagebuch lesen, die Sammlungen bleiben.

Grafite findet die Spielstände über den Namen des Spiels und über die Dateien, die sich beim Spielen ändern. Für Emulatoren und
für Spiele, die an ungewöhnlichen Orten speichern, füge den Ordner im selben Reiter von Hand hinzu.

## Sprachen

Grafite startet auf Englisch. Die Sprache wählst du auf dem ersten Bildschirm und änderst sie jederzeit in den Einstellungen:
Englisch, Italienisch, Spanisch, Französisch, Deutsch und Portugiesisch (Brasilien). Alle Übersetzungen außer Englisch und
Italienisch wurden noch nicht von Menschen geprüft, die diese Sprachen sprechen: Korrekturen sind willkommen.

Um eine hinzuzufügen, kopiere `i18n/it.json`, benenne die Datei nach dem Sprachcode und übersetze die Werte.
`tools/check_translations.py` sagt dir, was fehlt. Zum Ausprobieren ohne Kompilieren leg die Datei in
`~/.local/share/grafite/i18n/` und öffne Grafite neu.

## Was du zum Spielen brauchst

| Spiele | Du brauchst |
|---|---|
| Steam | Steam installiert: Grafite startet es verborgen, nur wenn nötig |
| Windows | Proton (auch das von Steam) oder Wine |
| Epic Games und GOG | Python 3.10 oder neuer, dazu Proton oder Wine für Windows-Spiele |
| Amazon Games | Proton oder Wine |
| ROMs | Den Emulator der Konsole |
| Optional | GameMode, MangoHud, Gamescope, winetricks |

## Was es nicht tut

- Es ersetzt nicht das Programm von Steam: Dessen Spiele brauchen es zum Starten. Käufe, Freunde und Workshop bleiben dort.
- Es kauft keine Spiele und zeigt nicht die Schaufenster von Epic, GOG und Amazon: Dafür gibt es deren Websites.
- Es installiert nicht von sich aus die zusätzlichen Windows-Komponenten (zum Beispiel Visual C++), die manche Spiele von Epic
  und GOG verlangen: Startet ein Spiel deshalb nicht, fügst du sie in seinem Reiter „Start“ hinzu.
- Es installiert keine Spiele, die Epic einem anderen Programm überlässt, etwa der EA-App oder Ubisoft Connect: Es sagt das vorher.
- Es gleicht Spielstände nicht mit der Cloud der Shops ab. Mit Pro kannst du die Kopien in einen Ordner legen, der sich selbst
  synchronisiert.

## Daten und Netz

Alles liegt in `~/.local/share/grafite`; Spiele aus den Shops kommen in den Ordner, den du wählst. Die Dateien von Steam und den
anderen Launchern werden nur gelesen. Grafite nutzt das Netz nur in diesen Fällen:

- **Titelbilder:** Es sucht sie im öffentlichen Steam-Katalog, wenn du es verlangst oder die Option einschaltest. Gesendet
  werden die Titel der Spiele.
- **Shops:** nur die, die du verbindest. Beim Start, und wenn du es verlangst, liest es die Liste der Spiele und die Versionen.
- **Programme für die Shops:** [legendary](https://github.com/legendary-gl/legendary) für Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) für GOG und
  [nile](https://github.com/imLinguin/nile) für Amazon. Sie sind frei, nicht offiziell und werden erst nach deiner Zustimmung
  von GitHub heruntergeladen; Grafite prüft, ob jede Datei genau die erwartete ist.
- **Infos zu den Spielen:** wenn du es verlangst oder die Option einschaltest. Der Name des Spiels geht an den öffentlichen
  Steam-Katalog, seine Steam-Nummer an ProtonDB.
- **Kostenlose Spiele:** Wenn du die Seite öffnest, oder ein paar Mal am Tag, falls du den Hinweis einschaltest, fragt es bei Epic nach
  der Liste. Gesendet wird nur dein Land.
- **Versionen von Proton und Grafite:** Es fragt bei GitHub nach, wenn du den Knopf drückst; nach Grafite auch einmal am Tag, falls du
  den Hinweis einschaltest. GE-Proton wird nur heruntergeladen, wenn du es auswählst, und Grafite prüft, ob die Datei die
  veröffentlichte ist.
- **Windows-Komponenten:** winetricks lädt sie von ihren Herstellern, nur wenn du eine hinzufügst.
- **Wunschliste (Pro):** Die Wörter, nach denen du suchst, und die Nummern der Spiele auf der Liste gehen an den Steam-Katalog, mit deinem Land.
- **Grafite Pro:** nur, wenn du es einschaltest. Der Lizenzserver bekommt den Schlüssel und einen anonymen Code dieses
  Computers, nie deine Spiele. Beim Start, höchstens alle zwei Wochen, fragt es, ob die Lizenz noch gilt.
- **Fernbedienung per Telefon:** aus, bis du sie einschaltest. Sie antwortet nur den Telefonen, die du koppelst, in deinem
  Heimnetz, auf Port 47815. Mit einer Firewall musst du ihn öffnen: Grafite zeigt dir den Befehl. Die Verbindung ist nicht
  verschlüsselt, nutze sie also nicht in öffentlichen WLANs.

Passwörter laufen nie über Grafite. Die Anmeldungen bleiben in `stores/`, nur für deinen Benutzer lesbar: Wer diesen Ordner
kopiert, kann deine Konten nutzen, gib ihn also nicht weiter.

## Wie es aufgebaut ist

| Ordner | Enthält |
|---|---|
| `src/core` | Bibliothek, Starten der Spiele, Shops: alles, was kein Fenster braucht |
| `src/ui` | Die Verbindung zwischen Programm und Oberfläche |
| `qml` | Die Oberfläche |
| `themes`, `i18n` | Designs und Sprachen, als JSON |
| `tests` | Die Tests, auch die, die die echte Oberfläche in jeder Sprache öffnen |
| `packaging` | Das `.deb`-Paket |

Grafite Pro und sein Lizenzserver liegen woanders. Hier gibt es keine privaten Schlüssel oder Passwörter: Füge keine hinzu.
Die Kommentare im Code sind auf Italienisch.

## Kompilieren

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

Unter Debian 12 heißt `qt6-svg-dev` `libqt6svg6-dev`.

Die Entwurfsentscheidungen stehen in [docs/design.md](docs/design.md), auf Englisch.

## Lizenz

Grafite ist kostenlos, aber keine freie Software: Du darfst den Code lesen und für dich kompilieren, ihn aber ohne Erlaubnis
nicht weiterverbreiten. Einzelheiten stehen in [LICENSE](LICENSE), auf Englisch und Italienisch.
