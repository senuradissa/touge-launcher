# Touge Launcher

A game launcher for the PSP, with two looks to choose from:

- **Touge**, a mountain-pass theme: a car driving along as you choose, a cup of
  water for the battery meter, and a downhill run when a game starts.
- **Shelf**, a row of games over their own artwork, plus a library with
  favourites and play history.

Both play your own MP3 files, from the `MUSIC` folder at the top level of the
Memory Stick. Folders inside it are shown as folders.

Stay on a game for a second and the video in its icon plays, with its sound unless
music is playing.

Early days. It runs from the Memory Stick and does not write to the PSP's
internal flash. In its own folder it saves `settings.txt`, `history.txt` with
favourites and when games were started, and `sessions.txt` with how long they were
played. Time asleep during a game counts too, so sessions over six hours are left
out, and so are those that end by switching the PSP off. A CPU speed you choose
for a game becomes a line in ARK's own `PSP/SAVEDATA/ARK_01234/SETTINGS.TXT`; the
file from before the last change is kept next to it as `SETTINGS.OLD`.

## Needs

- A PSP with ARK-5 custom firmware (developed on a PSP-1000, 6.60)
- To build: the [pspdev](https://github.com/pspdev/pspdev) toolchain

## Build

    ./build.sh

Copy the `PSP` folder from `dist` to the top level of the Memory Stick, then
open Touge Launcher from Game > Memory Stick.

The images in `assets` and `ICON0.PNG` are made by `python art/render.py`, which
needs Microsoft Edge or Chrome. The sounds and the rev counter's curve are made by
`python art/sounds.py`.

## Start it with the PSP

ARK-5 can open a launcher of your choice at power-on, and return to it when you
quit a game. The build also makes `dist-default` for this. It holds everything,
so use it instead of `dist`, also for updates.

1. Keep a copy of `PSP/SAVEDATA/ARK_01234/VBOOT.PBP` from the Memory Stick.
2. Copy the `PSP` folder from `dist-default` to the Memory Stick.
3. In the PSP menu, turn on Autoboot Launcher in ARK's settings.

To get the PSP menu back, hold Select while the PSP starts.

## The garage

`garage/garage.bat` makes a web page on the computer about a PSP connected with
USB: its games with their artwork, what was played, the CPU speeds, and what fills
the Memory Stick. It needs only Python, and never writes to the PSP.

The page goes in `Documents/PSP Garage`, along with a zip of the saves each time
they change. The last 20 are kept. Games installed to the Memory Stick (saves over
100 MB) are left out. To bring a save back, copy its folder from a zip to
`PSP/SAVEDATA`.

## Controls

- Left / Right: choose (hold to go faster)
- L / R: switch between games, apps and music, or between lists
- Music: Up / Down choose, X opens a folder, plays or pauses, O goes back, Left / Right skip, Square shuffles
- X: start (X again skips the animation, O goes back)
- Start > Show frame rate, or L and R together: show frames per second, and the
  milliseconds taken by the program + the graphics chip
- Square, or Start > CPU speed: choose how fast the processor runs for a game
- Select: dark or light background
- Start: menu (USB, settings, game details, the normal PSP menu)
- Triangle (Shelf): open the library; Square there marks a favourite

## Plan

- [x] App that starts on the PSP
- [x] List the games on the Memory Stick
- [x] Launch a game through ARK
- [x] Touge home screen
- [x] Launch animation
- [x] Second style with a library
- [x] Sounds, music and rev counter
- [x] Icon videos

## Credits

The car artwork is drawn from a reference photo, "Osaka Auto Messe 2023 (64) -
Toyota AE86 H2 Concept.jpg" by Tokumeigakarinoaoshima on Wikimedia Commons,
CC BY-SA 4.0.

This is an unofficial fan project. No game files or anime artwork are included.
