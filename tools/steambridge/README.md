# steambridge: a game in one container talks to the Steam client in another

A game that Mast runs with the Linux switch on starts directly, in its own container. Steam runs in another container, so the
game's `steamclient64.dll` cannot see Steam's named objects. `steambridge.exe` carries Steam's IPC between the two over a
localhost TCP connection, without knowing any Steam interface:

    steambridge.exe host <port> [--once]
        in Steam's container, beside the real Steam; --once: for one game, it ends when that game has ended
    steambridge.exe fake <host:port> [--user <ActiveUser>] [--appid <id>] -- <program> [args]
        in the game's own container; starts the program and serves until every process it started has exited

Mast's app runs both for a game of Steam's with **Linux mode** on (see `docs/steam-bridge.md`), from
`Resources/steambridge.exe` in the framework. `tools/steambridge/build.sh` builds it (x86-64 MinGW) and `host/build.sh` copies
it there.

## How it works

- **fake** poses as `steam.exe` in the game's container:
  - `HKCU\Software\Valve\Steam\ActiveProcess` names it.
  - It creates `Steam3Master_SharedMem{File,Lock,Connect}` and answers each client handshake the way Steam does (its own pipes
    and event, duplicated into the client).
  - It starts the program as a child in a job object, and serves until that job is empty.
- **host** does the client handshake with the real `steam.exe` for each TCP connection (with `steamclient64.dll` loaded, as
  Steam answers only such a process) and relays the pipe bytes both ways. It reads the signed-in account from Steam's
  registry for the fake's control connection, and says whether Steam is running at all.

## What it takes

- **Pids in the hello.** The client's first message names its pid and thread; host rewrites them with its own, which are live in
  Steam's container.
- **Signals as given.** The relay watches the writer's event on each side and passes every signal over the socket, in order
  with the bytes; it never sets an event by itself.
- **A handshake that waits.** Steam can take seconds to answer, and a client that dies in it keeps the master lock; host waits
  up to 30 s and finishes a request it finds half done.
- **Launcher process trees.** Easy Anti-Cheat's launcher starts the game and exits: the job object keeps the bridge serving
  until everything that it started has ended.
- **`steam_appid.txt`.** The EOS bootstrapper starts the game without the environment the fake gives it (`SteamAppId`), so
  `SteamAPI_RestartAppIfNecessary` would hand the game back to Steam. The app writes `steam_appid.txt` beside the game's program.

## Where it came from

MetalSharp-Wine's `tools/steambridge`, by the same author, under the same licence, with its wording changed for Mast's
containers and the `Z:` path changed for the container's own Windows paths. It is not from Wine, Proton, CrossOver or ReactOS.
