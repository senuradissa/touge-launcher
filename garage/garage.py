"""Makes a web page about the games on a connected PSP, and backs up its saves.

    python garage.py [folder of the PSP] [folder for the page]

Only reads from the PSP. The page ends up in Documents/PSP Garage.
"""
import datetime
import hashlib
import json
import os
import shutil
import string
import struct
import sys
import webbrowser
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).parent
SECTOR = 2048
KEEP_BACKUPS = 20
INSTALLED = 100_000_000      # bytes; larger "saves" are parts of a game, which it can install again
PNG = b"\x89PNG\r\n\x1a\n"


class Disc:
    """Reads files out of a disc image: .iso, or .cso which is packed in blocks."""

    def __init__(self, path):
        self.file = open(path, "rb")
        head = self.file.read(24)
        self.index = None
        if head[:4] == b"CISO":
            total, self.block, _, self.align = struct.unpack("<QIBB", head[8:22])
            count = total // self.block + 1
            self.index = struct.unpack(f"<{count}I", self.file.read(count * 4))
        elif head[:4] in (b"ZISO", b"JISO", b"DAX\0"):
            raise ValueError("this kind of packed disc is not supported")

    def close(self):
        self.file.close()

    def read(self, offset, size):
        if self.index is None:
            self.file.seek(offset)
            return self.file.read(size)
        first, last = offset // self.block, (offset + size - 1) // self.block
        data = b"".join(self.unpack(n) for n in range(first, last + 1))
        return data[offset - first * self.block:][:size]

    def unpack(self, n):
        start, end = ((i & 0x7FFFFFFF) << self.align for i in self.index[n:n + 2])
        self.file.seek(start)
        data = self.file.read(end - start)
        if self.index[n] >> 31:     # stored as it is
            return data[:self.block]
        return zlib.decompressobj(-15).decompress(data, self.block)

    def folder(self, sector, size):
        """Name -> (sector, size) of everything in a folder."""
        data, found, at = self.read(sector * SECTOR, size), {}, 0
        while at < len(data):
            length = data[at]
            if not length:          # the rest of this sector is empty
                at = (at // SECTOR + 1) * SECTOR
                continue
            name = data[at + 33:at + 33 + data[at + 32]].split(b";")[0].decode("latin1").upper()
            found[name] = struct.unpack_from("<I4xI", data, at + 2)
            at += length
        return found

    def game_files(self):
        root = self.folder(*struct.unpack("<I4xI", self.read(16 * SECTOR + 158, 12)))
        return self.folder(*root["PSP_GAME"])


def read_sfo(data):
    """The values in a PARAM.SFO, which describes a game or a save."""
    values = {}
    if data[:4] != b"\0PSF":
        return values
    keys, texts, count = struct.unpack_from("<III", data, 8)
    for i in range(count):
        key, kind, size, _, at = struct.unpack_from("<HHIII", data, 20 + i * 16)
        name = data[keys + key:data.index(b"\0", keys + key)].decode("ascii", "replace")
        raw = data[texts + at:texts + at + size]
        values[name] = (struct.unpack("<I", raw)[0] if kind == 0x0404 and size == 4
                        else raw.split(b"\0")[0].decode("utf-8", "replace"))
    return values


def tidy(text):
    return " ".join(str(text).split())


def disc_game(path):
    disc = Disc(path)
    try:
        files = disc.game_files()
        read = lambda name: disc.read(files[name][0] * SECTOR, files[name][1]) if name in files else b""
        sfo = read_sfo(read("PARAM.SFO"))
        return sfo, read("ICON0.PNG"), read("PIC1.PNG")
    finally:
        disc.close()


def eboot_game(path):
    """The same from an EBOOT.PBP, which is eight files after each other."""
    with open(path, "rb") as f:
        head = f.read(40)
        if head[:4] != b"\0PBP":
            raise ValueError("not a PBP")
        places = struct.unpack("<8I", head[8:])

        def read(i):
            f.seek(places[i])
            return f.read(max(0, places[i + 1] - places[i]))
        return read_sfo(read(0)), read(1), read(4)


def folder_size(path):
    total = 0
    for folder, _, names in os.walk(path):
        for name in names:
            try:
                total += os.path.getsize(os.path.join(folder, name))
            except OSError:
                pass
    return total


def find_games(psp, art):
    games = []

    def add(path, kind, sfo, icon, picture, size):
        key = hashlib.sha1(path.relative_to(psp).as_posix().lower().encode()).hexdigest()[:12]
        game = dict(path="ms0:/" + path.relative_to(psp).as_posix(), kind=kind, size=size,
                    title=tidy(sfo.get("TITLE") or (path.stem if kind == "PSP" else path.parent.name)),
                    code=str(sfo.get("DISC_ID", "")).replace("-", ""), icon="", picture="")
        for field, data in ("icon", icon), ("picture", picture):
            if data.startswith(PNG):
                game[field] = f"art/{key}-{field}.png"
                (art.parent / game[field]).write_bytes(data)
        games.append(game)

    discs = sorted((psp / "ISO").rglob("*")) if (psp / "ISO").exists() else []
    for path in discs:
        if path.suffix.lower() not in (".iso", ".cso", ".zso", ".jso", ".dax") or path.name.startswith("."):
            continue
        if "video" in [p.lower() for p in path.relative_to(psp).parts[1:-1]]:
            continue
        try:
            found = disc_game(path)
        except Exception as error:      # still list a disc that can't be read
            print(f"  Could not read {path.name}: {error}")
            found = {}, b"", b""
        add(path, "PSP", *found, path.stat().st_size)

    for path in sorted((psp / "PSP/GAME").glob("*/EBOOT.PBP")):
        try:
            found = eboot_game(path)
        except Exception:
            continue
        kind = {"MG": "App", "EG": "Store", "ME": "PS1"}.get(found[0].get("CATEGORY"))
        if kind and path.parent.name.lower() not in ("update", "tougelauncher"):
            add(path, kind, *found, folder_size(path.parent))
    return games


def add_history(psp, games):
    """Starts, last played and favourites, as the launcher keeps them."""
    lines = {}
    try:
        text = (psp / "PSP/GAME/TougeLauncher/history.txt").read_text("utf-8", "replace")
    except OSError:
        text = ""
    for line in text.splitlines():
        parts = line.split(" ", 3)
        if len(parts) == 4:
            lines[parts[3].lower()] = parts
    for game in games:
        started, last, favourite, _ = lines.get(game["path"].lower(), ("0", "0", "0", ""))
        game["started"] = int(started)
        game["favourite"] = favourite == "1"
        game["last"] = (f"{last[:4]}-{last[4:6]}-{last[6:8]}T{last[8:10]}:{last[10:12]}"
                        if len(last) == 12 else "")


def add_sessions(psp, games):
    """Time played, a line for each session: when it started, seconds, path. The
    launcher writes a negative number when it could not tell how long it was."""
    for game in games:
        game["sessions"] = []
    try:
        text = (psp / "PSP/GAME/TougeLauncher/sessions.txt").read_text("utf-8", "replace")
    except OSError:
        text = ""
    paths = {game["path"].lower(): game for game in games}
    for line in text.splitlines():
        parts = line.split(" ", 2)
        game = paths.get(parts[-1].lower())
        if len(parts) == 3 and game and len(parts[0]) == 12 and parts[1].isdigit() and int(parts[1]):
            when = parts[0]
            game["sessions"].append(dict(start=f"{when[:4]}-{when[4:6]}-{when[6:8]}T{when[8:10]}:{when[10:12]}",
                                         seconds=int(parts[1])))


def add_speeds(psp, games):
    """CPU speeds are lines such as "ULUS10041, cpuclock:333, on" in ARK's settings."""
    speeds = {}
    try:
        text = (psp / "PSP/SAVEDATA/ARK_01234/SETTINGS.TXT").read_text("utf-8", "replace")
    except OSError:
        text = ""
    for line in text.splitlines():
        parts = [p.strip().lower() for p in line.split(",")]
        if len(parts) == 3 and parts[1].startswith("cpuclock:") and parts[1][9:].isdigit():
            speeds[parts[0]] = int(parts[1][9:]) if parts[2] == "on" else 0
    for game in games:
        game["mhz"] = speeds.get(game["code"].lower()) or speeds.get(game["path"].lower()) or 0


def add_saves(psp, games):
    """Save folders are named after the game's code. Returns the ones left over."""
    others = []
    for game in games:
        game["saves"] = []
    root = psp / "PSP/SAVEDATA"
    for folder in sorted(root.iterdir()) if root.exists() else []:
        try:
            sfo = read_sfo((folder / "PARAM.SFO").read_bytes())
            times = [f.stat().st_mtime for f in folder.iterdir() if f.is_file()]
        except (OSError, ValueError, struct.error):
            continue
        save = dict(name=tidy(sfo.get("SAVEDATA_TITLE") or folder.name), game=tidy(sfo.get("TITLE", "")),
                    detail=tidy(sfo.get("SAVEDATA_DETAIL", "")), size=folder_size(folder),
                    installed=folder_size(folder) > INSTALLED,
                    time=datetime.datetime.fromtimestamp(max(times)).isoformat("T", "minutes"))
        owners = [g for g in games if g["code"] and folder.name.upper().startswith(g["code"].upper())]
        for game in owners:
            game["saves"].append(save)
        if not owners:
            others.append(save)
    for game in games:
        game["saves"].sort(key=lambda s: s["time"], reverse=True)
    return others


def storage(psp):
    use = shutil.disk_usage(psp)
    parts = [("Games", folder_size(psp / "ISO") + folder_size(psp / "PSP/GAME")),
             ("Music", folder_size(psp / "MUSIC") + folder_size(psp / "PSP/MUSIC")),
             ("Saves", folder_size(psp / "PSP/SAVEDATA")),
             ("Videos", folder_size(psp / "VIDEO"))]
    parts.append(("Other", max(0, use.used - sum(size for _, size in parts))))
    return dict(total=use.total, free=use.free, parts=[dict(name=n, size=s) for n, s in parts])


def back_up_saves(psp, folder):
    """Zips all saves but not installed games, unless nothing changed since the last zip."""
    root = psp / "PSP/SAVEDATA"
    files = {}
    for save in sorted(root.iterdir()) if root.exists() else []:
        if save.is_dir() and folder_size(save) <= INSTALLED:
            files.update((f.relative_to(root).as_posix(), f.read_bytes())
                         for f in sorted(save.rglob("*")) if f.is_file())
    folder.mkdir(exist_ok=True)
    zips = sorted(folder.glob("saves *.zip"))
    if not files:
        return zips, False
    if zips:
        try:
            with zipfile.ZipFile(zips[-1]) as z:
                same = {i.filename: i.CRC for i in z.infolist()} == {n: zlib.crc32(d) for n, d in files.items()}
        except zipfile.BadZipFile:
            same = False
        if same:
            return zips, False
    path = folder / f"saves {datetime.datetime.now():%Y-%m-%d %H%M%S}.zip"
    part = path.with_suffix(".part")    # a name that is only right once it is finished
    with zipfile.ZipFile(part, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    with zipfile.ZipFile(part) as z:
        if z.testzip() is not None:
            raise OSError("the backup of the saves could not be read back")
    part.rename(path)
    zips.append(path)
    for old in zips[:-KEEP_BACKUPS]:
        old.unlink()
    return zips[-KEEP_BACKUPS:], True


def find_psp():
    for letter in string.ascii_uppercase[3:]:
        drive = Path(f"{letter}:/")
        try:
            if (drive / "PSP/GAME").is_dir():
                return drive
        except OSError:
            pass
    return None


def main():
    psp = Path(sys.argv[1]) if len(sys.argv) > 1 else find_psp()
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path.home() / "Documents/PSP Garage"
    page = out / "index.html"
    if not psp:
        print("No PSP found. Connect it with USB, and choose Connect USB in the launcher.")
        if page.exists():
            print("Opening the page from last time.")
            webbrowser.open(page.as_uri())
        return 1

    (out / "art").mkdir(parents=True, exist_ok=True)
    print("Backing up the saves")
    zips, new = back_up_saves(psp, out / "saves")
    print("  Saved a new copy" if new else "  Nothing changed since the last copy")
    print("Reading the games")
    games = find_games(psp, out / "art")
    add_history(psp, games)
    add_sessions(psp, games)
    add_speeds(psp, games)
    others = add_saves(psp, games)
    print(f"  Found {len(games)}")
    print("Measuring the Memory Stick")
    data = dict(made=datetime.datetime.now().isoformat("T", "minutes"), games=games, others=others,
                storage=storage(psp), songs=sum(1 for d in ("MUSIC", "PSP/MUSIC") for f in (psp / d).rglob("*")
                                                if f.suffix.lower() == ".mp3"),
                backups=len(zips), backup=zips[-1].stem[6:16] if zips else "")

    used = {g[f] for g in games for f in ("icon", "picture")}
    for old in (out / "art").glob("*-*.png"):
        if f"art/{old.name}" not in used:
            old.unlink()
    # A script file, because a page opened from a folder may not read other files.
    (out / "data.js").write_text("const PSP = " + json.dumps(data, ensure_ascii=False) + ";\n", "utf-8")
    shutil.copyfile(HERE / "garage.html", page)
    print("Done. You can unplug the PSP after ejecting it.")
    if len(sys.argv) < 4:
        webbrowser.open(page.as_uri())
    return 0


if __name__ == "__main__":
    sys.exit(main())
