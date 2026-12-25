#!/usr/bin/env python3
"""Lists the texts of the program that are missing, or no longer used, in each language of i18n/.

Grafite Pro, when its folder is here, keeps the texts that only it uses in pro/i18n/."""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LITERAL = r'"((?:[^"\\]|\\.)*)"'
CALLS = [
    re.compile(r'\bqsTr\(\s*' + LITERAL),
    re.compile(r'(?<![\w.:])tr\(\s*((?:' + LITERAL + r'\s*)+)'),
    re.compile(r'(?:QT_TRANSLATE_NOOP|translate)\(\s*"\w+",\s*' + LITERAL),
]


def texts(root):
    found = set()
    for path in [*root.glob("qml/*.qml"), *root.glob("src/**/*.cpp")]:
        source = path.read_text(encoding="utf-8")
        for call in CALLS:
            for match in call.finditer(source):
                parts = re.findall(LITERAL, match.group(1)) if '"' in match.group(1) else [match.group(1)]
                found.add("".join(parts).replace('\\"', '"').replace("\\n", "\n"))
    for path in root.glob("themes/*.json"):  # the names of the built-in themes are translated too
        found.add(json.loads(path.read_text(encoding="utf-8"))["name"])
    found.discard("Grafite")
    return found


def check(root, wanted):
    failed = False
    for path in sorted(root.glob("i18n/*.json")):
        name = path.relative_to(ROOT)
        have = json.loads(path.read_text(encoding="utf-8"))
        # The source texts are in English already: only the plurals are needed.
        needed = {t for t in wanted if "%n" in t} if path.stem == "en" else wanted
        missing, extra = sorted(needed - have.keys()), sorted(have.keys() - wanted)
        for source, text in have.items():
            forms = text.values() if isinstance(text, dict) else [text]
            for mark in re.findall(r"%\d", source):
                if any(mark not in form for form in forms):
                    print(f"{name}: {mark} is missing in {source!r}")
                    failed = True
        for t in missing:
            print(f"{name}: to translate: {t!r}")
        for t in extra:
            print(f"{name}: no longer used: {t!r}")
        failed = failed or bool(missing or extra)
    return failed


def main():
    public = texts(ROOT)
    return check(ROOT, public) | check(ROOT / "pro", texts(ROOT / "pro") - public)


if __name__ == "__main__":
    sys.exit(main())
