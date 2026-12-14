#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
g++ -std=c++17 -Wall -Wextra -fPIC -Isrc tests/requests.cpp \
    $(pkg-config --cflags --libs Qt6Network) -o "$tmp/requests"
"$tmp/requests"

# Keep the test install and caches out of the current desktop session.
export HOME="$tmp/home"
export XDG_DATA_HOME="$HOME/.local/share"
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
mkdir -p "$HOME/.local/bin"
printf 'preserve me\n' > "$HOME/.local/bin/okular"
if ./install.py --no-refresh > "$tmp/conflict.log" 2>&1; then
    echo 'Installer replaced an unrelated launcher' >&2
    exit 1
fi
grep -qx 'preserve me' "$HOME/.local/bin/okular"
rm "$HOME/.local/bin/okular"
./install.py --no-refresh
test -x "$HOME/.local/bin/okular"
test -f "$HOME/.local/lib/okular-translate/plugins/generic/libokulartmt.so"
for file in "$XDG_DATA_HOME"/applications/*okular*.desktop; do
    grep -Fq "$HOME/.local/bin/okular" "$file"
    if command -v desktop-file-validate >/dev/null; then
        desktop-file-validate "$file"
    fi
done
./install.py --no-refresh --uninstall
test ! -e "$HOME/.local/bin/okular"
test ! -e "$HOME/.local/lib/okular-translate"
test ! -e "$XDG_DATA_HOME/applications/org.kde.okular.desktop"
echo 'Temporary install and uninstall tests passed.'
