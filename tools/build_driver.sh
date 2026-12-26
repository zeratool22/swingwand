#!/bin/bash
# Build and test the SteamVR driver, then copy it to dist/. Run from Git Bash.
# The build happens in a short temporary path because MSVC tools stop at 260 characters.
set -e
root=$(cd "$(dirname "$0")/.." && pwd)
work=${SWINGWAND_BUILD:-$(cygpath -u "$USERPROFILE")/AppData/Local/Temp/swb}
mkdir -p "$work"
rm -rf "${work:?}/driver" "${work:?}/dist"
cp -r "$root/driver" "$work/driver"
cmake -S "$work/driver" -B "$work/build" -A x64 > "$work/configure.log" || { cat "$work/configure.log"; exit 1; }
cmake --build "$work/build" --config Release -- -m -v:m -nologo -noWarn:MSB8029
"$work/build/Release/unit_tests.exe"
rm -rf "${root:?}/dist/swingwand"
mkdir -p "$root/dist"
cp -r "$work/dist/swingwand" "$root/dist/"
