# Grafite: design notes

**English** | [Italiano](design.it.md)

**Why.** One place for all your games, instead of moving from one launcher to another. It is meant for anyone who uses a
Debian-based distribution, not for one specific PC.

## Goals (stage 1)
- One library: grid and list, covers, search, filters, sorting, favorites, collections, hidden games, play time.
- Finds Steam (Debian package, `~/.local/share/Steam`, Flatpak, Snap) on every drive, plus the games already in the menu.
- Adds any other game: Linux, AppImage, `.exe`, Windows installers, ROMs. Also by dragging files or scanning a folder.
- For each game: Proton/Wine, prefix, variables, arguments, Steam-style options (`VAR=1 wrapper %command% -arg`), GameMode, MangoHud, Gamescope.
- Built-in themes, a theme editor, import and export.
- Guided setup on first launch. A new language is a JSON file.
- `.deb` package.

## Goals (stage 2)
- Epic Games, GOG and Amazon Games: sign-in, list of games, install, update, file check, uninstall, launch.
- A download queue with pause, resume and cancel, which survives closing Grafite.

## Goals (0.4.0)
- “Why does it not start?”, “What shall I play?”, quick commands, games you just downloaded, break reminders.

## Goals (0.4.1)
- Six languages: English (default), Italian, Spanish, French, German, Brazilian Portuguese.

## Goals (0.5.0)
- Coming from another launcher: Lutris, Heroic, Bottles, shortcuts added to Steam by hand.
- Windows games without a terminal: Proton versions, components in one click, what ProtonDB says.
- Knowing more: description, news, Steam achievements, the free games of the week, disk space.
- Keeping things tidy: status, rating, combined filters, multiple selection, a game owned in several stores shown once.

## Grafite Pro
The paid features are a project of their own, not published here. What was free stays free.
- `src/core/pro.h` is the only thing Grafite knows about it. Without Pro, `src/nopro.cpp` takes its place.
- In the interface, `qml/ProPart.qml` shows a part of Pro where there is one, and nothing otherwise.
- Data made with Pro (diary, launch profiles, rules of the collections) is kept by a copy without Pro too.

## Outside these stages
Discord, mods, automatic payments, moving a game to another drive.
Friends, chat, the Workshop and Steam purchases stay in Steam.

## To avoid
- Paths, names or hardware of the developer's PC inside the code.
- Changing the files of Steam or of the other launchers: they are only read.
- Losing data: an unplugged drive or a new scan does not erase play time, favorites or changes.
- Hidden network traffic: covers, information, free games and new versions are looked up only on request, by opening their page, or if the user turns the option on.
- Accepting licences, downloading programs or deleting folders without an explicit yes.
- Showing a game as installed when it is not: a download counts only once its result has been checked.

## Constraints
C++20, Qt >= 6.4 (Debian 12, Ubuntu 24.04 and derivatives), CMake >= 3.22. No mandatory dependency on Steam, Wine or NVIDIA.

## Approaches considered
| Approach | Pros | Cons |
|---|---|---|
| **Qt 6 + QML (chosen)** | Themes that can be edited live, animations, ready for controller mode, present in every distribution | About 50 MB of shared libraries |
| GTK 4 / gtkmm | Fits in with GNOME | Free-form themes are hard, looks foreign on KDE |
| Dear ImGui | A single executable | Text, accessibility and input are less refined |

For the stores:

| Approach | Pros | Cons |
|---|---|---|
| **Drive legendary, gogdl and nile (chosen)** | Protocols proven for years in Heroic; the fragile parts are maintained by the people who know them | Three programs to download, two of which need Python |
| Rewrite the protocols in C++ | No external programs | Months of work on undocumented interfaces that change |
| Run the official launchers with Wine | Every original feature | Heavy, and still one launcher per store |

## Decisions
- **Steam starts hidden** (`-silent`) and only when one of its games needs it.
- **The play time of Steam games is Steam's**; for the others Grafite counts it. This way nothing is counted twice.
- **The game outlives Grafite.** Every launch has a marker in its environment (`GRAFITE_SESSION`); when it opens again, Grafite finds the game still running.
- **Three states**: installed, unavailable (unplugged drive), not installed.
- **Data** is in SQLite under `~/.local/share/grafite`; themes and languages are JSON.
- **The store programs have a fixed version and SHA-256 hash** in `src/core/stores.cpp`. A new version comes with Grafite, after it has been tried.
- **Sign-in happens in the browser**, never in a Grafite window: passwords and two-step verification stay outside.
- **Results do not trust the exit code**, which legendary and nile get wrong: the final message and the files on disk are read instead.
- **One download at a time.** A running game is not updated until it is closed.
- **Signing out of a store** removes the games that were never touched; installed, played, favorite and collected ones stay.
- **Opening the library of another computer adds and does not replace.** Store sign-ins never travel with it.
- **The diagnosis suggests and the user decides**: no fix starts by itself.
- **A game is recognised in the catalog only if the name is identical.** No information is better than another game's.
- **GE-Proton has no fixed hash**, because it comes out often: the one published next to the file is used, and without a hash nothing is downloaded.
- **Leftover Windows folders go to the trash**, never deleted, and right before that it is checked again that no game uses them.
- **An address that came from the network** is opened only if it is a web page, never a file or a program.
- **Grafite says that a new version is out, but does not update itself.**
- **Grafite starts in English** and the language is chosen on the first screen. People who used it before 0.4.1 without choosing one keep the system language.
- **The source texts are in English** and work as keys: if a translation is missing you read English, never a code.
- **One test per language opens the whole interface** at 900 and 1280 points wide and fails if a text is cut off, overlapping or outside the window.

## Cases that must not break
Each one has a test.
1. Unplugged external drive: its games stay, marked “unavailable”.
2. New scan: titles, covers, favorites and notes edited by hand do not change; a removed game does not come back.
3. Paths with spaces, quotes, `&` and accents.
4. Truncated or corrupted VDF files: no crash, the file is skipped.
5. Grafite closed during a game: the play time is recovered.
6. Answers from the network that are incomplete or not as expected: no crash, it says that it did not work.
7. A download that is not the published one: it is thrown away, and nothing is left half done.

## Updating a store program
Change version, address, size and hash in `storeTool()`, then compare its answers with `tests/fake_store.py`, which imitates them in the tests.
