<sub>[Mast](../README.md) / [Docs](../README.md#docs) / The Steam bridge</sub>

# The Steam bridge

A game that runs with the Linux switch on ([Windows programs with a Linux half](windows-on-linux.md)) starts directly, not through
Steam. If it is a game of Steam's and its folder has only Windows files, its Steam client still needs Steam, which runs in another
container. `steambridge.exe` carries Steam's IPC between the two over `127.0.0.1`.

It is a Windows program that Mast runs: `Resources/steambridge.exe` in the framework, built from `tools/steambridge/steambridge.c`.

## The two sides

| Side | Where it runs | What it does |
| --- | --- | --- |
| `host` | In Steam's container, beside the real Steam | For each TCP connection it does the client handshake with `steam.exe` through `Steam3Master_SharedMem{File,Lock,Connect}` and relays the pipe bytes both ways |
| `fake` | In the game's own container | Poses as `steam.exe` there: `HKCU\Software\Valve\Steam\ActiveProcess` names it, the master objects are created here, and each handshake from the game's `steamclient64.dll` is answered the way Steam answers it. It starts the game as its child and serves until every process that it started has ended |

The game's container is not Steam's, so the fake's objects are the only ones the game finds. Its Steam client talks to the fake; the
fake relays to the host; the host talks to Steam.

## What the app does

With **Linux mode** on for a game of Steam's that has only Windows files, **Play**:

1. starts Steam if it isn't running, and waits until somebody is signed in;
2. picks the program to start: the one chosen on the game's page if it is one for Windows, else the anti-cheat's launcher if the game
   has one (`start_protected_game.exe`, or an `.exe` with `EAC` in its name), else the likeliest in the game's folder;
3. gives the game's container a drive for the library that the game is in (as a folder picked in a file panel gets one), so the game
   sees its files, as `F:\SteamLibrary\steamapps\common\...`;
4. writes `steam_appid.txt` beside the game's program, so that `SteamAPI_RestartAppIfNecessary` doesn't hand the game back to Steam;
5. starts `steambridge.exe host <port> --once` in Steam's container;
6. starts `steambridge.exe fake 127.0.0.1:<port> --appid <id> -- <the game's Windows path> [arguments]` in the game's container, with
   the Linux switch's choices, so the game and the processes it starts have a Linux half.

The host ends when the game does, or when the app ends it. Both sides write to `~/Library/Logs/Mast/steambridge.log`.

## By hand

```sh
mast run --container <Steam's container> Resources/steambridge.exe host 40000 --once
mast run --container <the game's container> Resources/steambridge.exe fake 127.0.0.1:40000 --appid 252950 -- \
    "F:\SteamLibrary\steamapps\common\rocketleague\Binaries\Win64\RocketLeague_EAC.exe"
```

`steambridge.exe` with no arguments says its usage.

## Where it came from

`tools/steambridge/steambridge.c` is MetalSharp-Wine's `tools/steambridge`, by the same author, with its wording changed for
Mast's containers and the `Z:` path changed for the container's own Windows paths. It is not from Wine, Proton, CrossOver or
ReactOS.
