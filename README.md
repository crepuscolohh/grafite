# Grafite

**English** | [Italiano](README.it.md) | [Español](README.es.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [Português (Brasil)](README.pt-BR.md)

All your games in one place: the ones on Steam, the ones you own on Epic Games, GOG and Amazon Games, the ones in the
applications menu and the ones downloaded elsewhere. It is written in C++ with Qt 6, for Debian-based distributions.

[![Grafite in use: the library, “What shall I play?” and the themes](docs/video/grafite-en.webp)](https://github.com/crepuscolohh/grafite/raw/main/docs/video/grafite-en.mp4)

**[Download the whole video](https://github.com/crepuscolohh/grafite/raw/main/docs/video/grafite-en.mp4)** (77 seconds, with sound, 10 MB). The games in it are made up. The scenes
marked “Grafite Pro” show features that are [only in the ready-made package](#grafite-pro).

## Install

The quickest way is the [ready-made package](https://github.com/crepuscolohh/grafite/releases/latest), for 64-bit PCs
(amd64). It was created on a distribution based on Ubuntu 24.04, and it also contains Grafite Pro, which stays off until
you enter a key. Download `grafite_0.5.0_amd64.deb`, then, from the folder you saved it in:

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

You can also create it yourself. This repository holds the free part of Grafite. Create its package with
`packaging/build-deb.sh`, after installing what is listed in [Build](#build): it ends up in the `dist` folder. Then:

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

It needs Qt 6.4 or later, which means Ubuntu 24.04, Debian 12 or a distribution based on them. A package is good for the
distribution it was created on: if `apt` refuses it on another one, create it again there.

To remove it: `sudo apt remove grafite`. The library stays in `~/.local/share/grafite`, together with the store sign-ins:
to remove those, use “Sign out” in the settings first.

## Use

- **Add a game:** drag a file or a folder into the window, or press “Add a game”. Linux programs, AppImages, `.exe` files,
  Windows installers, ROMs and whole folders all work.
- **Connect a store:** press “Connect a store” in the sidebar and follow the three steps. You sign in on the store's own
  page, in your browser; then you copy the final address or text and Grafite recognizes it.
- **Install and update:** open a game from a store and press “Install”. The “Downloads” page (`Ctrl+J`) shows the queue and
  the updates; a download that is paused, or cut off by closing Grafite, resumes from where it was.
- **Uninstall:** from the game's menu. Before deleting anything, Grafite shows the folder that will be removed.
- **Settings of a game:** open its page, “Launch” tab. There you choose Proton or Wine, the prefix, the variables and the
  options, with the same syntax as Steam (`VARIABLE=1 program %command% -argument`).
- **Themes:** in the settings. Every theme can be copied, edited, exported and imported.
- **What shall I play?:** you say how much time you have and Grafite suggests a game that is ready, and says why.
- **Coming from another launcher:** “Add a game”, “From another launcher…” finds the games of Lutris, Heroic and Bottles and the
  ones you added to Steam by hand. They keep their prefix, arguments and hours; the other launcher goes on working as before.
- **Finding a game:** the filter button combines status, rating, genre, store and more. With `Ctrl` and a click you select
  several, to change them together. A game you own in several stores can be shown only once.
- **The page of a game:** note how far you are and how much you like it. If you ask, Grafite looks up the description, the news and
  what ProtonDB says about running it on Linux. For Steam games it shows the achievements.
- **Free games:** the ones Epic is giving away these days, and the next ones. If you like, it tells you when they change.
- **Windows games:** “Proton versions…” in the settings downloads GE-Proton. In the “Launch” tab of a game you add, with one click,
  the components it is missing (winetricks is needed), a frame limit, the graphics card, commands to run before and after.
- **Disk space:** the largest games, and the Windows files left by games you no longer have.
- **Always at hand:** in the settings you can keep Grafite in the system tray, choose a theme for the night and be told when a new
  version is out.
- **A game does not start?** On its page, “Why does it not start?” checks the game and reads the errors of the last run.
  When it can, it suggests the fix and applies it with one click.
- **Games you just downloaded:** when something that looks like a game lands in your Downloads folder, Grafite offers to add
  it. You can turn this off in the settings, where you also find the reminder to take breaks.
- **Keyboard:** `Ctrl+K` opens the quick commands (games, pages, settings), `Ctrl+F` searches, the arrows and `Enter` open a
  game, `Esc` goes back.
- **From a terminal:** `grafite run <id>` starts a game of the library.

## Grafite Pro

Fourteen more features, turned on with a key. Everything else is free, and stays free.

The code of Pro is not published here: it is only in the [ready-made
package](https://github.com/crepuscolohh/grafite/releases/latest). A copy built from this repository has everything
else, and uses the same library: moving from one to the other loses nothing.

- **Save backups:** when you stop playing, Grafite copies the saves if they changed. In the game's “Saves” tab you choose
  which copy to go back to; the current ones are copied first. The last 20 automatic copies are kept, plus the ones you
  mark. Each copy is an ordinary folder of files, readable without Grafite too.
- **Controller mode** (`F11`): your games in full screen, to pick with a controller or the keyboard.
- **Phone remote:** scan a QR code and start and stop games from your phone, with nothing to install.
- **Statistics and your year:** when you play, how much and what, with a summary picture to save.
- **Goals:** for example, finish twelve games this year, or play no more than ten hours a week.
- **Wishlist:** the games you would like, with their price on Steam and the lowest one seen; if you like, a notice when it drops.
- **Album:** the screenshots you take while playing, sorted by game. The originals stay where they are.
- **Diary:** when you stop, two words about where you are; the next time Grafite reminds you.
- **Launch profiles:** the same game with different arguments and options, to pick next to “Play”.
- **Smart collections:** they fill themselves according to the rules you choose.
- **Focus:** while you play it holds notifications and keeps the screen on; then it puts everything back.
- **Downloads at the right time:** only within certain hours, with sleep or shutdown at the end if you want.
- **Move house:** the library in a single file, to open on another computer. Opening it does not need Pro.
- **Colors from the game:** a hint of the cover's color while you are on its page.

To turn it on: Settings, “See Grafite Pro”, paste the key. The network is needed only at that moment, after that it works
offline too. If you change computer use “Disconnect this computer”, so its place is freed. If the key expires, what you made
stays yours: copies can be restored, the diary can be read, collections remain.

Grafite finds the saves from the name of the game and from the files that change while you play. For emulators, and for games
that save in unusual places, add the folder by hand in the same tab.

## Languages

Grafite starts in English. You choose the language on the first screen and can change it at any time in the settings: English,
Italian, Spanish, French, German and Portuguese (Brazil). The translations other than English and Italian have not been
reviewed by native speakers yet: corrections are welcome.

To add one, copy `i18n/it.json`, name the file after the language code and translate the values.
`tools/check_translations.py` tells you what is missing. To try it without building, put the file in
`~/.local/share/grafite/i18n/` and open Grafite again.

## What you need to play

| Games | You need |
|---|---|
| Steam | Steam installed: Grafite starts it hidden, only when required |
| Windows | Proton (Steam's own works too) or Wine |
| Epic Games and GOG | Python 3.10 or later, plus Proton or Wine for Windows games |
| Amazon Games | Proton or Wine |
| ROMs | The emulator for that console |
| Optional | GameMode, MangoHud, Gamescope, winetricks |

## What it does not do

- It does not replace the Steam program: Steam games need it to start. Purchases, friends and the Workshop stay there.
- It does not buy games and does not show the shop pages of Epic, GOG and Amazon: that is what their sites are for.
- It does not install by itself the extra Windows components (Visual C++, for example) that some Epic and GOG games ask for:
  if a game does not start because of that, you add them from its “Launch” tab.
- It does not install the games that Epic hands over to another program, such as the EA app or Ubisoft Connect: it tells you first.
- It does not sync saves with the stores' clouds. With Pro you can keep the copies in a folder that syncs by itself.

## Data and network

Everything is in `~/.local/share/grafite`; games from the stores go in the folder you choose. The files of Steam and of
the other launchers are only read.
Grafite uses the network only in these cases:

- **Covers:** it looks for them in Steam's public catalog, if you ask or if you turn the option on. It sends the game titles.
- **Stores:** only the ones you connect. At startup, and when you ask, it reads the list of games and their versions.
- **Store programs:** [legendary](https://github.com/legendary-gl/legendary) for Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) for GOG and
  [nile](https://github.com/imLinguin/nile) for Amazon. They are free software, unofficial, and are downloaded from GitHub
  only after you agree; Grafite checks that every file is exactly the expected one.
- **Information about the games:** if you ask or if you turn the option on. The name of the game goes to Steam's public catalog, its Steam
  number to ProtonDB.
- **Free games:** when you open the page, or a few times a day if you turn the notice on, it asks Epic for the list. It sends only your country.
- **Versions of Proton and of Grafite:** it asks GitHub when you press the button; for Grafite also once a day, if you turn the notice on.
  GE-Proton is downloaded only if you choose it, and Grafite checks that the file is the published one.
- **Windows components:** winetricks downloads them from their makers, only when you add one.
- **Wishlist (Pro):** the words you search for and the numbers of the games in the list go to the Steam catalog, with your country.
- **Grafite Pro:** only if you turn it on. The licence server receives the key and an anonymous code for this computer, never
  your games. At startup, at most once every two weeks, it asks whether the licence is still valid.
- **Phone remote:** off until you turn it on. It answers only the phones you pair, on your home network, on port 47815. If you
  use a firewall you have to open it: Grafite shows you the command. The connection is not encrypted, so do not use it on
  public Wi-Fi.

Passwords never go through Grafite. The sign-ins stay in `stores/`, readable only by your user: whoever copies that folder can
use your accounts, so do not share it.

## How it is built

| Folder | Contains |
|---|---|
| `src/core` | Library, starting games, stores: everything that does not need a window |
| `src/ui` | The link between the program and the interface |
| `qml` | The interface |
| `themes`, `i18n` | Themes and languages, in JSON |
| `tests` | The tests, including the ones that open the real interface in every language |
| `packaging` | The `.deb` package |

Grafite Pro and its licence server are kept elsewhere. There are no private keys or passwords here: do not add any.
The comments in the code are in Italian.

## Build

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

On Debian 12 `qt6-svg-dev` is called `libqt6svg6-dev`.

The design decisions are in [docs/design.md](docs/design.md).

## Licence

Grafite is free to use, but it is not free software: you can read the code and build it for yourself, not redistribute it
without permission. The details are in [LICENSE](LICENSE).
