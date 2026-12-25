#!/usr/bin/env python3
"""Fa le veci di legendary, gogdl e nile nelle prove: stessi comandi, stessi file, stesse righe, nessuna rete.

Il nome con cui viene chiamato decide quale dei tre è. Il titolo del gioco decide come va a finire:
  slow      scarica piano e si lascia interrompere
  dies      esce con 0 a metà strada
  liar      si registra come installato senza aver finito
  holes     dimentica un file (lo ritrova alla verifica)
  full      disco pieno
"""
import json
import lzma
import os
import pathlib
import signal
import sys
import time

TOOL = pathlib.Path(sys.argv[0]).name
HERE = pathlib.Path(sys.argv[0]).resolve().parent
args = sys.argv[1:]
NEW = (HERE / "new-version").exists()  # il negozio ha pubblicato un aggiornamento
with open(HERE / "calls", "a") as f:
    f.write(TOOL + " " + " ".join(args) + "\n")


def log(name, text, level="INFO"):
    line = f"{level} [{name}]:\t {text}" if TOOL == "nile" else f"[{name}] {level}: {text}"
    print(line, file=sys.stderr, flush=True)


def load(path, default):
    return json.loads(path.read_text()) if path.exists() else default


def store(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data))


def option(name, default=""):
    return args[args.index(name) + 1] if name in args else default


def download(folder, files, kind, name, resume):
    """Scrive i file uno alla volta, saltando quelli già fatti. Torna quanti ne ha scritti."""
    done = load(resume, [])
    todo = [f for f in files if f not in done]
    if kind == "holes" and "verify" not in args:
        todo = todo[1:]
    for i, path in enumerate(todo):
        target = folder / path.replace("\\", "/")
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text("x" * 100)
        if path.endswith(".sh"):
            target.write_text("#!/bin/sh\necho \"$@\" > \"$(dirname \"$0\")/started\"\nsleep 1\n")
            target.chmod(0o755)
        done.append(path)
        store(resume, done)
        percent = 100 * len(done) / len(files)
        sign = "%" if TOOL == "legendary" else ""
        log(name, f"= Progress: {percent:.02f}{sign} ({len(done)}/{len(files)}), Running for: 00:00:01, ETA: 00:01:05")
        log(name, " + Download\t- 2.50 MiB/s" + ("" if TOOL == "nile" else " (raw) / 5.00 MiB/s (decompressed)"))
        if kind == "dies" and len(done) == 2:
            log(name, "Connection to https://cdn.example.com/f?token=SECRETSECRET lost", "ERROR")
            sys.exit(0)
        time.sleep(0.3 if kind == "slow" else 0.01)
    resume.unlink(missing_ok=True)
    return len(todo)


def legendary():
    home = pathlib.Path(os.environ["LEGENDARY_CONFIG_PATH"])
    user, registry = home / "user.json", home / "installed.json"
    apps = {"Slow": "slow", "Dies": "dies", "Liar": "liar", "Full": "full", "Good": "good"}
    version = "2.0" if NEW else "1.0"
    words = [a for a in args if a not in ("-y", "--json")]
    if words[0] == "auth":
        if "--delete" in words:
            user.unlink(missing_ok=True)
        elif option("--code") == "a" * 32:
            store(user, {"displayName": "Prova", "access_token": "eg1~segreto"})
            log("cli", "Successfully logged in as \"Prova\"")
        else:
            log("cli", "Login attempt failed, please see log for details.", "ERROR")
        return
    if not user.exists():
        raise ValueError("No saved credentials")
    app = words[1] if len(words) > 1 else ""
    installed = load(registry, {})
    if words[0] == "list":
        games = [{"app_name": a, "app_title": f"Epic {a}", "asset_infos": {"Windows": {"build_version": version}},
                  "dlcs": [{"app_name": "D", "app_title": "Costumi"}] if a == "Good" else [],
                  "metadata": {"keyImages": [{"type": "DieselGameBoxTall", "url": "https://img.example.com/t.jpg"}],
                               "customAttributes": {}}} for a in apps]
        games.append({"app_name": "Ea", "app_title": "Epic Ea", "asset_infos": {}, "dlcs": [], "metadata": {
            "customAttributes": {"ThirdPartyManagedApp": {"type": "STRING", "value": "The EA App"}}}})
        print(json.dumps(games))
    elif words[0] == "info":
        print(json.dumps({"game": {}, "install": {}, "manifest": {"disk_size": 5000, "download_size": 3000, "build_version": version}}))
    elif words[0] == "eula":
        agreed = home / "agreed"
        if "-y" in args:
            agreed.touch()
        elif "--json" in args:
            print(json.dumps([] if agreed.exists() else [{"title": "Licenza di prova", "url": "https://example.com/eula", "key": "k"}]))
    elif words[0] in ("install", "repair"):
        old = installed.get(app)
        folder = pathlib.Path(old["install_path"]) if old else pathlib.Path(option("--base-path")) / option("--game-folder")
        if apps[app] == "full":
            print(" ! Failure: Not enough available disk space! 5 GiB < 9 GiB")
            log("cli", "Installation cannot proceed, exiting.", "CRITICAL")
            sys.exit(1)
        if old and old["version"] == version:
            log("cli", "Download size is 0, the game is either already up to date or has not changed. Exiting...")
            return
        try:
            download(folder, [f"Bin/f{i}" for i in range(8)] + ["Bin/Game.exe"], "dies" if apps[app] == "liar" else apps[app],
                     "DLManager", home / "tmp" / f"{app}.resume")
            log("DLManager", "All done! Download manager quitting...")
        except KeyboardInterrupt:
            log("cli", "Command was aborted via KeyboardInterrupt, cleaning up...")
            return
        except SystemExit:
            if apps[app] != "liar":
                raise
        installed = load(registry, {})
        installed[app] = {"app_name": app, "title": f"Epic {app}", "version": version, "install_path": str(folder), "is_dlc": False,
                          "install_size": 900, "executable": "bin\\game.exe", "platform": "Windows"}
        store(registry, installed)
    elif words[0] == "uninstall":
        entry = installed.pop(app)
        if "--keep-files" not in args:
            folder = pathlib.Path(entry["install_path"])
            for f in folder.glob("Bin/f*"):
                f.unlink()
            (folder / "Bin/Game.exe").unlink(missing_ok=True)
            if not any((folder / "Bin").iterdir()):
                (folder / "Bin").rmdir()
        store(registry, installed)
    elif words[0] == "launch":
        if "--offline" not in args and (HERE / "offline").exists():
            log("cli", "requests.exceptions.ConnectionError: Max retries exceeded", "ERROR")
            sys.exit(1)
        entry = installed[app]
        print(json.dumps({"game_parameters": ["-skip intro"], "game_executable": "bin/game.exe", "game_directory": entry["install_path"],
                          "egl_parameters": ["-AUTH_PASSWORD=segretissimo", "-epicusername=Nome Cognome"], "launch_command": [],
                          "working_directory": entry["install_path"] + "/bin", "user_parameters": [], "environment": {"FROM_STORE": "1"}}))


def gogdl():
    tokens = pathlib.Path(option("--auth-config-path"))
    manifests = pathlib.Path(os.environ["GOGDL_CONFIG_PATH"]) / "heroic_gogdl" / "manifests"
    words = args[2:]
    if words[0] == "auth":
        if "--code" in words:
            if option("--code") != "g" * 45:
                return print(json.dumps({"error": True}))
            store(tokens, {"46899977096215655": {"access_token": "gog-token"}})
        return print(json.dumps(load(tokens, {}).get("46899977096215655")))
    game, linux = words[1], option("--platform") == "linux"
    if words[0] == "info":
        if linux:
            return print(json.dumps({"download_size": 700, "disk_size": 900, "dlcs": [], "languages": ["en-US"], "folder_name": "X", "versionName": "1.5"}))
        sizes = {"*": {"download_size": 1000, "disk_size": 2000}, "it-IT": {"download_size": 10, "disk_size": 20}, "en-US": {"download_size": 1, "disk_size": 2}}
        return print(json.dumps({"size": {k: v for k, v in sizes.items() if k in ("*", option("--lang"))}, "languages": ["en-US", "it-IT"], "buildId": "100",
                                 "versionName": "1.0", "folder_name": "X", "dlcs": [{"id": "9", "title": "Mappe", "size": {"*": {"download_size": 5, "disk_size": 6}}}]}))
    folder, kind = pathlib.Path(option("--path")), {"2": "slow", "3": "dies", "4": "full"}.get(game, "good")
    if kind == "full":
        print("Unable to proceed, Not enough disk space")
        sys.exit(2)
    manifest = folder / ".gogdl-linux-manifest" if linux else manifests / game
    if words[0] == "update" and not NEW and manifest.exists():
        return log("V2", "Nothing to do")
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    files = [f"f{i}" for i in range(8)] + (["start.sh"] if linux else ["Game.exe", f"goggame-{game}.info"])
    download(folder, files, kind, "PROGRESS", folder / ".gogdl-resume")
    if not linux:
        store(folder / f"goggame-{game}.info", {"playTasks": [{"path": "config.exe"}, {"isPrimary": True, "path": "GAME.EXE", "arguments": "-conf \"..\\a b.conf\""}]})
    store(manifest, {"done": True})


def field(number, value):
    """Un campo protobuf: testo o numero."""
    def number_bytes(n):
        out = b""
        while n > 127:
            out += bytes([n & 127 | 128])
            n >>= 7
        return out + bytes([n])
    if isinstance(value, int):
        return number_bytes(number << 3) + number_bytes(value)
    return number_bytes(number << 3 | 2) + number_bytes(len(value)) + value


def write_manifest(path, files):
    """Lo stesso formato di Amazon: intestazione, poi l'elenco dei file compresso."""
    package = field(1, b"base") + b"".join(field(2, field(1, f.encode()) + field(2, 420) + field(3, 100) + field(5, field(2, b"h"))) for f in files)
    header = field(1, field(1, 1)) + field(3, field(2, b"firma"))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(len(header).to_bytes(4, "big") + header + lzma.compress(field(1, package)))


def nile():
    home = pathlib.Path(os.environ["NILE_CONFIG_PATH"]) / "nile"
    user, registry = home / "current_user.json", home / "installed.json"
    ids = {"amzn1.good": "good", "amzn1.slow": "slow", "amzn1.holes": "holes"}
    version = "v2" if NEW else "v1"
    if args[0] == "auth":
        if "--login" in args:
            print(json.dumps({"client_id": "c", "code_verifier": "v", "serial": "s", "url": "https://amazon.com/ap/signin?x=1"}))
        elif "--logout" in args:
            sys.exit(1)  # come quando Amazon non risponde
        return
    if args[0] == "register":
        if option("--code") == "AMZNCODE12345678" and option("--serial") == "s":
            store(user, {"name": "Prova", "user_id": "u"})
            (home / "abc.enc").write_text("segreto")
        return print("{'tokens': 'segreto'}")
    installed = load(registry, [])
    entry = next((g for g in installed if len(args) > 1 and g["id"] == args[1]), None)
    if args[0] == "library":
        store(home / "library.json", [{"id": "ent-" + i, "product": {"id": i, "title": "Amazon " + k, "productDetail": {"iconUrl": "https://img.example.com/a.png", "details": {}}}} for i, k in ids.items()])
    elif args[0] == "list-updates":
        print(json.dumps([g["id"] for g in installed if g["version"] != version]))
    elif "--info" in args:
        print(json.dumps({"download_size": 900}))
    elif args[0] in ("install", "update", "verify"):
        folder = pathlib.Path(option("--path"))
        if args[0] == "verify" or not entry or entry["version"] != version:
            files = [f"f{i}" for i in range(7)] + ["Dati\\f7", "Game.exe"]
            done = home / f"{args[1]}.half"
            if args[0] == "verify":  # quello vero ricontrolla ogni file
                store(done, [f for f in files if (folder / f.replace("\\", "/")).exists()])
            download(folder, files, ids[args[1]], "PROGRESS", done)
            write_manifest(home / "manifests" / f"{args[1]}.raw", files)
        (folder / "fuel.json").write_text('{ // commento\n "SchemaVersion": "2", "Main": {"Command": "game.exe", "Args": ["-a"],}, }')
        installed = [g for g in installed if g["id"] != args[1]] + [{"id": args[1], "version": version, "path": str(folder), "size": 900}]
        store(registry, installed)
        log("CLI", "Download complete")
    elif args[0] == "uninstall":
        folder = pathlib.Path(entry["path"])
        for f in [*folder.glob("f?"), folder / "Dati/f7", folder / "Game.exe"]:
            f.unlink(missing_ok=True)
        if (folder / "Dati").is_dir():
            (folder / "Dati").rmdir()
        store(registry, [g for g in installed if g["id"] != args[1]])
    elif args[0] == "launch":
        print(json.dumps({"command": {"instruction": entry["path"] + "/game.exe", "arguments": ["-a"]}, "game_directory": entry["path"], "env": {"FUEL_DIR": "/x"}}))


{"legendary": legendary, "gogdl": gogdl, "nile": nile}[TOOL]()
