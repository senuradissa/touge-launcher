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
echo "Done: dist/PSP/GAME/TougeLauncher/EBOOT.PBP"
