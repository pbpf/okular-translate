#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Install or remove only this user's Okular Translate files."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

SOURCE = Path(__file__).resolve().parent
PREFIX = Path.home() / ".local"
APPS = Path(os.getenv("XDG_DATA_HOME") or PREFIX / "share") / "applications"
SYSTEM = Path("/usr/share/applications")
BIN = PREFIX / "bin" / "okular"
LIB = PREFIX / "lib" / "okular-translate"
MANIFEST = LIB / "manifest.json"
PLUGIN = Path("plugins/generic/libokulartmt.so")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def write(path, data, mode):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        tmp = Path(temp.name)
        temp.write(data)
    try:
        tmp.chmod(mode)
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


def desktop_files():
    """Inherit all translations, MIME types and URL placeholders from the host."""
    if not APPS.is_absolute() or any(c in str(BIN) for c in '\n\r"$`\\%'):
        sys.exit("Unsupported XDG_DATA_HOME or home directory name.")
    executable = f'"{BIN}"' if ' ' in str(BIN) else str(BIN)
    main = SYSTEM / "org.kde.okular.desktop"
    if not main.is_file():
        sys.exit(f"Missing {main}. Install the native Qt 6 Okular package first.")
    entries = [main, *sorted(SYSTEM.glob("okularApplication_*.desktop"))]
    legacy = SYSTEM / "okular.desktop"
    if legacy.exists():
        entries.append(legacy)
    result = {}
    for src in entries:
        entry = src.read_text(encoding="utf-8")
        entry, count = re.subn(r'^Exec=(?:/usr/bin/)?okular(?=[ \t]|$)', lambda _: 'Exec=' + executable,
                               entry, flags=re.MULTILINE)
        if not count:
            sys.exit(f"Unrecognized Exec in {src}. No desktop entries were installed.")
        entry = re.sub(r'^TryExec=(?:/usr/bin/)?okular$', lambda _: 'TryExec=' + str(BIN),
                       entry, flags=re.MULTILINE)
        entry = re.sub(r'^DBusActivatable=true$', 'DBusActivatable=false', entry, flags=re.MULTILINE)
        result[APPS / src.name] = entry.encode()
    # Older mimeapps.list files can still refer to the pre-KF desktop ID.
    pdf = APPS / "okularApplication_pdf.desktop"
    if pdf in result and not legacy.exists():
        result[APPS / legacy.name] = result[pdf]
    return result


def refresh():
    for cmd in (["update-desktop-database", str(APPS)], ["kbuildsycoca6", "--noincremental"]):
        if shutil.which(cmd[0]) and subprocess.run(cmd, check=False).returncode:
            print("Cache refresh failed. Try again in your desktop session:", *cmd, file=sys.stderr)


def owned_files():
    if not MANIFEST.exists():
        return {}
    if MANIFEST.is_symlink():
        sys.exit(f"Unexpected symlink at {MANIFEST}")
    records = json.loads(MANIFEST.read_text(encoding="utf-8"))
    owned = {}
    for name, checksum in records.items():
        path = Path(name)
        if path not in (BIN, LIB / PLUGIN, LIB / 'okular-translate') and not (
            path.parent == APPS and re.fullmatch(r'(org\.kde\.okular|okular|okularApplication_[\w-]+)\.desktop', path.name)
        ):
            sys.exit(f"Unexpected path in manifest: {path}. Check XDG_DATA_HOME.")
        owned[path] = checksum
    return owned


def verify(paths, known):
    for path in sorted(paths):
        if path.is_symlink() or (path.exists() and (
            not path.is_file() or path not in known or digest(path.read_bytes()) != known[path]
        )):
            sys.exit(f"Refusing to replace an existing or modified file: {path}\n"
                     "Move it to a safe location first, then rerun the command.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--uninstall", action="store_true", help="remove managed files and refresh desktop caches")
    parser.add_argument("--no-refresh", action="store_true", help="skip desktop cache updates")
    args = parser.parse_args()
    if os.geteuid() == 0:
        sys.exit("Run as your desktop user, without sudo.")
    known = owned_files()
    if args.uninstall:
        if not known:
            print("No managed installation found.")
            return
        verify(known, known)
        for path in known:
            path.unlink(missing_ok=True)
        MANIFEST.unlink()
        for directory in [(LIB / PLUGIN).parent, LIB / "plugins", LIB]:
            if directory.is_dir() and not any(directory.iterdir()):
                directory.rmdir()
        print("Removed Okular Translate. Any private environment file was kept.")
    else:
        if not os.access("/usr/bin/okular", os.X_OK):
            sys.exit("Missing /usr/bin/okular.")
        entries = desktop_files()
        planned = {LIB / PLUGIN, LIB / "okular-translate", BIN, *entries}
        verify(planned | known.keys(), known)
        subprocess.run([str(SOURCE / "build.sh")], check=True)
        # Keep the launcher next to the plugin, just as in a source checkout.
        files = {LIB / PLUGIN: (SOURCE / PLUGIN).read_bytes(),
                 LIB / "okular-translate": (SOURCE / "okular-translate").read_bytes(),
                 BIN: b'#!/bin/sh\nexec "$HOME/.local/lib/okular-translate/okular-translate" "$@"\n',
                 **entries}
        for path, data in files.items():
            write(path, data, 0o644 if path in entries else 0o755)
        for path in known.keys() - planned:
            path.unlink(missing_ok=True)
        record = {str(p): digest(data) for p, data in files.items()}
        write(MANIFEST, (json.dumps(record, indent=2) + "\n").encode(), 0o600)
        print(f"Installed {BIN} and {len(entries)} desktop entries in {APPS}")
    if not args.no_refresh:
        refresh()


if __name__ == "__main__":
    main()
