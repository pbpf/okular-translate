#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")"
mkdir -p plugins/generic
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
moc="$(pkg-config --variable=libexecdir Qt6Core)/moc"
"$moc" $(pkg-config --cflags Qt6Widgets Qt6Network) src/selection.cpp -o "$build/selection.moc"
g++ -std=c++17 -Wall -Wextra -fvisibility=hidden -O2 -shared -fPIC -I"$build" src/selection.cpp \
    $(pkg-config --cflags --libs Qt6Widgets Qt6Network) -o "$build/libokulartmt.so"
install -m 755 "$build/libokulartmt.so" "plugins/generic/.libokulartmt.tmp-$$"
mv -f "plugins/generic/.libokulartmt.tmp-$$" plugins/generic/libokulartmt.so
