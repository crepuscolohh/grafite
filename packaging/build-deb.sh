#!/bin/sh
# Builds Grafite and creates the .deb package for the distribution in use.
# Usage: packaging/build-deb.sh [destination folder]
# GRAFITE_MAINTAINER="Name <mail>" sets the maintainer of the package.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
out=$(mkdir -p "${1:-$root/dist}" && cd "${1:-$root/dist}" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for tool in cmake dpkg-shlibdeps dpkg-deb strip; do
    command -v "$tool" >/dev/null || { echo "$tool is missing. Install it with: sudo apt install build-essential cmake dpkg-dev" >&2; exit 1; }
done

cmake -S "$root" -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DGRAFITE_TESTS=OFF >/dev/null
cmake --build "$work/build" -j"$(nproc)"
DESTDIR="$work/pkg" cmake --install "$work/build" --strip >/dev/null

version=$(sed -n 's/^project(grafite VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
arch=$(dpkg --print-architecture)

# The libraries it needs, with the versions read from the built program.
mkdir -p "$work/debian"
printf 'Source: grafite\n\nPackage: grafite\nArchitecture: any\n' > "$work/debian/control"
libs=$(cd "$work" && dpkg-shlibdeps -O pkg/usr/bin/grafite 2>/dev/null | sed 's/^shlibs:Depends=//')
# Debian and Ubuntu name the same libraries with and without "t64": both names are accepted.
libs=$(printf '%s' "$libs" | sed -E 's/(libqt6[a-z0-9-]*6|libssl3)(t64)?( \([^)]*\))?/\1t64\3 | \1\3/g')
# The QML modules and the SQLite driver are loaded at run time, so they have to be listed by hand.
libs="$libs, libqt6sql6-sqlite, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-templates, qml6-module-qtquick-window, qml6-module-qtqml-workerscript"

pro=
[ ! -f "$root/pro/CMakeLists.txt" ] || pro='
 .
 Grafite Pro, turned on with a licence key, adds fourteen features, such as
 save backups, a full screen mode for controllers, a phone remote, play
 statistics, a wishlist and smart collections. Everything else is free.'

mkdir -p "$work/pkg/DEBIAN" "$work/pkg/usr/share/doc/grafite"
cp "$root/LICENSE" "$work/pkg/usr/share/doc/grafite/copyright"
cat > "$work/pkg/DEBIAN/control" <<CONTROL
Package: grafite
Version: $version
Architecture: $arch
Maintainer: ${GRAFITE_MAINTAINER:-Grafite <grafite@localhost>}
Installed-Size: $(du -sk "$work/pkg/usr" | cut -f1)
Depends: $libs
Recommends: python3 (>= 3.10), libglib2.0-bin, qt6-gtk-platformtheme | qt6-xdgdesktopportal-platformtheme, qt6-wayland
Suggests: steam-installer, wine, gamemode, mangohud, gamescope, winetricks
Section: games
Priority: optional
Description: All your games in one place
 Grafite gathers the games installed with Steam, those in the applications
 menu and those downloaded elsewhere in one library, and starts Linux,
 Windows (through Proton or Wine) and emulated games.
 .
 It also installs, updates and removes the games owned on Epic Games, GOG
 and Amazon Games. The free programs that talk to those stores are
 downloaded on request and need Python 3.$pro
CONTROL
(cd "$work/pkg" && find usr -type f -exec md5sum {} + > DEBIAN/md5sums)
find "$work/pkg" -type d -exec chmod 755 {} +
find "$work/pkg/usr/share" -type f -exec chmod 644 {} +

deb="$out/grafite_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$work/pkg" "$deb" >/dev/null
echo "$deb"
