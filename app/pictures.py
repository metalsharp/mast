#!/usr/bin/env python3
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""Draws the app's pages into PNG files with a made-up library, without showing a window: a look at each page, theme and language while
the Mac is used for something else. The app must be a debug build (CONFIG=debug bash app/build.sh).

  app/pictures.py FOLDER [PAGE...] [--dark] [--theme blue] [--language de] [--size 1020x720] [--new]"""
import argparse, concurrent.futures, json, os, pathlib, shutil, struct, subprocess, sys

APP = pathlib.Path(__file__).resolve().parent.parent / "build/app/Mast.app/Contents/MacOS/Mast"
GAMES = [("9000101", "Frostline"), ("9000102", "Kitebound"), ("1245620", "ELDEN RING"), ("9000104", "Low Orbit"), ("9000105", "The Quiet Harbour"), ("9000106", "Paper Lanterns")]
LAUNCHERS = {"steam": "Program Files (x86)/Steam/steam.exe", "epic": "Program Files/Epic Games/Launcher/Portal/Binaries/Win64/EpicGamesLauncher.exe"}
# A page's name, the section it is in, and what is done there: a game to open, or another state of Main.swift's.
PAGES = {"welcome": ("games", ""), "games": ("games", ""), "grid": ("games", ""), "epic": ("games", ""), "ubisoft": ("games", ""), "ubisoft-fetched": ("games", "fetched"), "other": ("games", ""),
         "other-folder": ("games", "folder"), "other-options": ("games", "folder options"), "other-wide": ("games", "folder wide"), "other-programs": ("games", "own-kite"), "other-gone": ("games", "own-gone"),
         "games-looking": ("games", "looking"), "games-starting": ("games", "starting"), "games-signin": ("games", "waiting"), "games-trouble": ("games", "trouble"),
         "game": ("games", "1245620"), **{"game-" + g: ("games", "1245620") for g in ("graphics", "mullion", "screen", "system", "start", "this", "dlls", "variables", "caches")},
         "big": ("games", "big right,right"), "big-options": ("games", "big right,options,down"), "big-menu": ("games", "big menu,down"), "big-epic": ("games", "big next,next"),
         "big-starting": ("games", "big down,starting"), "big-trouble": ("games", "big trouble"), "big-none": ("games", "big"),
         "graphics": ("graphics", ""), "graphics-open": ("graphics", "folds"), "engines": ("engines", ""), "toolkit": ("toolkit", ""), "vr": ("vr", ""),
         "updates": ("updates", ""), **{"updates-" + u: ("updates", u) for u in ("newest", "found", "loading", "ready", "held", "installing", "updated", "none", "unsigned", "space")},
         "storage": ("storage", ""), "logs": ("logs", ""), "logs-watch": ("logs", "watch"), "settings": ("settings", ""), "settings-open": ("settings", "folds"),
         "linux": ("games", "own-linux"), "settings-linux": ("settings", "")}
# The pages of a person who has only just begun: no launcher, no engine of Apple's.
NEW = {"welcome", "ubisoft", "ubisoft-fetched"}
# The pages with more games, as many as a person has.
MANY = [(str(9000200 + n), name) for n, name in enumerate(("Salt and Sail", "Night Tram", "Glasshouse", "Copper Sky", "Wolves of Ashford", "Tidewater", "Last Signal", "Moss Kingdom", "Rail Baron 1899", "Drift Season", "A Very Long Name of a Game: The Definitive Anniversary Edition", "Zero Harbour"))]

def put(path, text=""):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)

def stand(root, page, o):
    """The folders of a person who has Steam and Epic, and a drive with games."""
    shutil.rmtree(root, ignore_errors=True)
    drive = root / "Volumes/Games/SteamLibrary/steamapps"
    put(drive.parent / "libraryfolder.vdf", '"libraryfolder"\n{\n}\n')
    for number, name in ([] if page == "big-none" else GAMES + MANY if page.startswith("big") else GAMES):
        put(drive / f"appmanifest_{number}.acf", f'"AppState"\n{{\n"appid" "{number}"\n"name" "{name}"\n"StateFlags" "4"\n"installdir" "{name}"\n"SizeOnDisk" "{(int(number) % 97 + 3) << 29}"\n}}\n')
        put(drive / f"common/{name}/{name}.exe", "MZ")
    support = root / "Support"
    if page != "welcome":
        for path in LAUNCHERS.values(): put(support / "Containers/made-up" / path, "MZ")
        # Steam has the library on the drive, as F:.
        put(support / "Containers/made-up/.mast.grants", f"F\t\t{drive.parent}\n")
        put(support / "Containers/made-up/Program Files (x86)/Steam/config/libraryfolders.vdf", '"libraryfolders"\n{\n"1"\n{\n"path" "F:\\\\SteamLibrary"\n}\n}\n')
        put(support / "Containers/made-up-too/Users/User/AppData/Local/Notes/notes.ini", "x")
        put(support / "Containers/empty/.mast.registry")
        for name, folder in (("Notes", "made-up-too"), ("setup.exe", "empty")): subprocess.run(["/usr/bin/xattr", "-w", "framework.mast.name", name, support / "Containers" / folder], check=True)
    # A folder with several programs that is no game yet, one that is, and one whose drive is away.
    for path in ("Launcher.exe", "bin/Harbour.exe", "tools/Settings.exe", "_Redist/VC_redist.x64.exe", "unins000.exe"): put(root / "Volumes/Games/Harbour Tales" / path, "MZ" * (4000000 if path.startswith("bin") else 300000))
    for path in ("Launcher.exe", "bin/Kite.exe", "tools/Settings.exe"): put(root / "Volumes/Games/Kite Racer" / path, "MZ")
    framework = root / "mast.framework"
    put(framework / "Helpers/mast", "#!/bin/sh\n[ \"$1\" = version ] && echo mast 0.1\n[ \"$1 $2\" = \"folders check\" ] && case \"$3\" in */Volumes/Games) echo wide;; *) echo yes;; esac\nexit 0\n")
    (framework / "Helpers/mast").chmod(0o755)
    for bridge in ("Mullion", "DXVK", "MetalVulkan", "WineMetalGL", "D3DMetal"): put(framework / "Bridges" / bridge / "x")
    for file in ("features", "games.conf"): shutil.copy(APP.parents[5] / "resources" / file, (framework / "Resources").mkdir(exist_ok=True) or framework / "Resources")
    if page not in NEW and not o.new:
        toolkit = support / "D3DMetal/D3DMetal.framework/Versions/A"
        # The first eight bytes of a program for arm64 are all that is read of it.
        put(toolkit / "x"); (toolkit / "D3DMetal").write_bytes(struct.pack("<8I", 0xFEEDFACF, 0x0100000C, 0, 6, 0, 0, 0, 0))
        put(toolkit / "Resources/Info.plist", '<?xml version="1.0"?><plist version="1.0"><dict><key>CFBundleShortVersionString</key><string>4.0</string></dict></plist>')
        put(support / "MetalVR/bin/metalvrd", "#!/bin/sh\n"); (support / "MetalVR/bin/metalvrd").chmod(0o755)
        put(support / "MetalVR/lib/metalvr/VERSION", "MetalVR 0.4.0 (made up)")
    if page.startswith("logs"):
        put(support / "Logs/Watched/2026-12-27 06.30.00/Frostline.exe-4711.txt", "mast: LoadLibrary: no d3dx9_43.dll\nmast: the process ends with 0xC0000135\n")
        put(support / "Logs/2026-12-26-194523-Kitebound.exe-862.mast.crash", "Mast's report of a program that stopped\n")
        put(support / "Logs/ELDEN RING.exe-display.log", "06:30:00.120 a window of 1920x1080\n")
    settings = {"framework": str(framework), "started": page != "welcome", "openingAnimation": False, "automaticUpdates": False, "loadPictures": False, "appearance": "dark" if o.dark else "light", "theme": o.theme,
                "language": o.language, "layout": "grid" if page == "grid" else "list", "shelf": page.split("-")[0] if page.split("-")[0] in ("epic", "ubisoft", "other") else "steam", "vr": {"on": False, "headset": o.headset, "client": ""}}
    if page.startswith("other-") or page in ("big", "big-options", "big-menu"):
        shared = {"container": "0123456789abcdef0123456789abcdef", "programs": [{"path": "Launcher.exe"}, {"path": "bin/Kite.exe", "arguments": "-windowed"}, {"path": "tools/Settings.exe"}]}
        settings["own"] = [{"id": "own-" + i, "name": n, "folder": str(root / "Volumes" / f), "program": "Launcher.exe", "number": "", "shared": shared} for i, n, f in (("kite", "Kite Racer", "Games/Kite Racer"), ("gone", "Paper Fleet", "Backup/Paper Fleet"))]
    if "linux" in page:
        put(framework / "Helpers/mast-linux.app/Contents/MacOS/mast-linux"); (framework / "Helpers/mast-linux.app/Contents/MacOS/mast-linux").chmod(0o755)
        put(root / "Volumes/Games/tools/tally", "\x7fELF")
        settings |= {"linux": True, "linuxRoot": str(root / "Volumes/Games/debian") if page == "linux" else None, "shelf": "other", "games": {"own-linux": {"linux": True}},
                     "own": [{"id": "own-linux", "name": "tally", "folder": str(root / "Volumes/Games/tools"), "program": "tally", "number": ""}]}
    put(support / "App/settings.json", json.dumps(settings))
    return support

def draw(page, o):
    section, script = PAGES[page]
    root = pathlib.Path(o.folder).resolve() / ".stands" / page
    support, picture = stand(root, page, o), pathlib.Path(o.folder).resolve() / f"{page}.png"
    environment = dict(os.environ, MAST_BUNDLES=str(root / "Applications"), MAST_CONTAINERS=str(support / "Containers"), MAST_APP_SUPPORT=str(support), MAST_APP_VOLUMES=str(root / "Volumes"), MAST_APP_SECTION=section, MAST_APP_SCRIPT=script, MAST_APP_PICTURE=str(picture),
                       MAST_APP_WAIT=str(o.wait), MAST_APP_SIZE=o.size)
    picture.unlink(missing_ok=True)
    if page.startswith("game-"): environment["MAST_APP_GROUP"] = page[5:]
    result = subprocess.run([APP], env=environment, capture_output=True, text=True, timeout=90)
    return page, result.returncode == 0 and picture.exists(), result.stderr[-300:]

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("folder"); p.add_argument("pages", nargs="*", metavar="PAGE", help=" ".join(PAGES))
p.add_argument("--dark", action="store_true"); p.add_argument("--theme", default="mast"); p.add_argument("--language", default="en")
p.add_argument("--size", default="1180x800"); p.add_argument("--wait", type=float, default=5); p.add_argument("--headset", default="quest-3")
p.add_argument("--new", action="store_true", help="a person who has neither D3DMetal nor MetalVR yet")
o = p.parse_args()
os.makedirs(o.folder, exist_ok=True)
with concurrent.futures.ThreadPoolExecutor(3) as pool:
    results = list(pool.map(lambda page: draw(page, o), o.pages or PAGES))
shutil.rmtree(pathlib.Path(o.folder).resolve() / ".stands", ignore_errors=True)
for page, good, error in results: print(page if good else f"{page}: failed {error}")
sys.exit(not all(r[1] for r in results))
