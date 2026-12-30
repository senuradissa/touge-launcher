#!/bin/bash
# Builds dist/PSP/GAME/TougeLauncher/EBOOT.PBP. Needs the pspdev toolchain.
set -e
export PSPDEV="${PSPDEV:-/usr/local/pspdev}"
export PATH="$PATH:$PSPDEV/bin"
cd "$(dirname "$0")"
psp-cmake -S . -B build
cmake --build build
mkdir -p dist/PSP/GAME/TougeLauncher
cp build/EBOOT.PBP dist/PSP/GAME/TougeLauncher/
cp -r assets dist/PSP/GAME/TougeLauncher/
# The same again, plus a copy under the name ARK starts at power-on. Kept apart
# from the normal install, because copying it replaces ARK's own menu.
mkdir -p dist-default/PSP/SAVEDATA/ARK_01234
cp -r dist/PSP/GAME dist-default/PSP/
cp build/EBOOT.PBP dist-default/PSP/SAVEDATA/ARK_01234/VBOOT.PBP
echo "Done: dist/PSP/GAME/TougeLauncher/EBOOT.PBP"
