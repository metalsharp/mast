<sub>[Mast](../README.md) / [Docs](../README.md#docs) / When something doesn't work</sub>

# When something doesn't work

**Four things to try, from quick to thorough.**

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** What you
> [report](https://github.com/metalsharp/mast/issues/new/choose) gets looked at.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/trouble-dark.svg">
  <img src="../assets/docs/trouble-light.svg" width="100%" alt="What to do when a program fails, in four steps. Look, before it runs: mast check lists what the program needs and Mast lacks. Read, after it stopped: a crash report is in ~/Library/Logs/Mast, and says where it stopped, the calls that led there and what was missing. Watch, while it runs: mast trace writes every call to Windows to a file, mast debug has the Mac's lldb on the program, mast record keeps a run to play again. Try something else: another engine, or the options of a game.">
</picture>

**The command `mast`** is inside the app. Paste this into Terminal once, and the commands below work in that window:

```sh
alias mast=/Applications/Mast.app/Contents/Frameworks/mast.framework/Helpers/mast
```

## A game doesn't start

1. Start it **through its launcher**, with the launcher open and signed in. Many games end at once without it.
2. See whether it is on the [list of games](games.md).
3. Try another graphics engine for one start, here VKD3D / DXVK / D7VK:

   ```sh
   MAST_BRIDGES=DXVK mast run game.exe
   ```

   For a game in Steam, [set it in the game's options](launching.md#options-of-a-game-and-which-engine-draws-it).

## It crashed

The report is in `~/Library/Logs/Mast`. In Finder, press ⇧⌘G and paste that path. It is plain text: what happened, where, and what the
program asked for that Mast doesn't have. **Nothing is sent anywhere.** Your name isn't in it.

## Tools to look deeper

| Command | What it does |
| --- | --- |
| `mast check game.exe` | Lists what the program needs, and what is missing |
| `mast trace FOLDER game.exe` | Writes each call to Windows into files in FOLDER |
| `mast trace --only 'Create*,Reg*' FOLDER game.exe` | Only the calls named. Better for games, as a full trace is slow |
| `mast record --to bug.tape game.exe` | Records a run |
| `mast replay bug.tape` | Plays it again, with the same failure at the same place |
| `mast debug game.exe` | Lets the Mac's `lldb` debug the Windows program |

> [!WARNING]
> A tape can have private things in it: what the program read, and what was typed. Look before you give one to somebody.

## A game's engine and Steam's own settings

- **The Metal HUD** shows frames per second: `set MTL_HUD_ENABLED=1` in [a game's options](launching.md#options-of-a-game-and-which-engine-draws-it).
- **`last-game.conf`** beside `choices.conf` says which engine the last game asked for, and which it got.

More: [Full Mast Specification, When something fails](specification.md#17-when-something-fails).

---

← [Games and programs](games.md) · [Docs](../README.md#docs) · Next: [What a program may do](safety.md) →
