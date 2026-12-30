# Touge Launcher

A game launcher for the PSP with a mountain-pass theme: a panda two-tone home
screen, a cup of water for the battery meter, and a downhill run through the
hairpins when a game starts.

Early days. It runs from the Memory Stick and does not write to the PSP's
internal flash. The only file it saves is `settings.txt` in its own folder.

## Needs

- A PSP with ARK-5 custom firmware (developed on a PSP-1000, 6.60)
- To build: the [pspdev](https://github.com/pspdev/pspdev) toolchain

## Build

    ./build.sh

Copy the `PSP` folder from `dist` to the top level of the Memory Stick, then
open Touge Launcher from Game > Memory Stick.

The images in `assets` and `ICON0.PNG` are made by `python art/render.py`, which
needs Microsoft Edge or Chrome.

## Start it with the PSP

ARK-5 can open a launcher of your choice at power-on, and return to it when you
quit a game. The build also makes `dist-default` for this. It needs the normal
install as well.

1. Keep a copy of `PSP/SAVEDATA/ARK_01234/VBOOT.PBP` from the Memory Stick.
2. Copy the `PSP` folder from `dist-default` to the Memory Stick.
3. In the PSP menu, turn on Autoboot Launcher in ARK's settings.

To get the PSP menu back, hold Select while the PSP starts.

## Controls

- Left / Right: choose (hold to go faster)
- L / R: switch between games and apps
- X: start (X again skips the animation, O goes back)
- Select: night or panda colours (remembered in `settings.txt`)
- Start: menu (USB, colours, the normal PSP menu)
- Square: details about how the game starts

## Plan

- [x] App that starts on the PSP
- [x] List the games on the Memory Stick
- [x] Launch a game through ARK
- [x] Touge home screen
- [x] Launch animation
- [ ] Sounds, music and rev counter

## Credits

The car artwork is drawn from a reference photo, "Osaka Auto Messe 2023 (64) -
Toyota AE86 H2 Concept.jpg" by Tokumeigakarinoaoshima on Wikimedia Commons,
CC BY-SA 4.0.

This is an unofficial fan project. No game files or anime artwork are included.
