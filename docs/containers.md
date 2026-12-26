<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Files and settings</sub>

# Where a program's files are

**Each Windows program gets a folder of its own, its container.** It sees a normal `C:` drive there, made at its first start.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/layers-dark.svg">
  <img src="../assets/docs/layers-light.svg" width="100%" alt="C: is made of two layers. The container has the program's installs, settings, saves and registry changes and is read and written. The system layer has C:\Windows, stub DLLs, fonts and the first registry, and is only read. Reading asks the container first; writing always goes to it; a deletion leaves a mark; each registry change is a record at the end of a log. D: is the program's folder, E: the folder it was started in, and F: to Y: are folders that the user picked.">
</picture>

## Find a program's files

In the menu with the program's name, choose **Show Files in Finder**. Or in Finder, press ⇧⌘G and paste:

```
~/Library/Application Support/Mast/Containers
```

| You look for | It is in the container under |
| --- | --- |
| Steam | `Program Files (x86)/Steam`, with games in `steamapps/common` |
| Most programs | `Program Files` or `Program Files (x86)` |
| Saved games and settings | `Users/User/Documents`, `Saved Games` or `AppData` |

A container's name is a long number. [The command `mast`](trouble.md) lists them with their programs, and says where one is:

```sh
mast containers
mast containers path ID
```

## The drives a program sees

| Drive | What it is |
| --- | --- |
| `C:` | Its container, with Windows' own files below it |
| `D:` | The folder that the program is in. For one in a folder of programs, as `Game/Binaries/Win64`, it is the game's folder over that |
| `E:` | The folder that it was started in |
| `F:` to `Y:` | Folders you picked in a file dialog. The program keeps access to them |

Your other files aren't visible to it.

## Good to know

- **A launcher and its games share one container.** What Steam installs is in Steam's.
- **A mod manager or mod launcher goes into its game's container.** Its installer looks for the game there. In the app, open the game's page: **Install into this game's
  container** is below **For mods and problems**. The page **Storage** has **Install into it** beside every container. In Terminal:
  `mast run --container ID Setup.exe`, with the ID that `mast containers` shows.
- **Updating Mast changes nothing in it.** Programs, logins and saved games stay.
- **Deleting a container deletes all that is in it**, games and saves too. The program then starts afresh.
- **Many containers are normal.** Each installer or program that you open by itself gets one, so ten make ten. The app's page **Storage** lists them
  with their sizes, and moves one, or all empty ones, to the Trash.
- **DirectX, Visual C++, .NET, PhysX and OpenAL setups that you open by themselves help every program.** They share one container, `shared`. Each other
  program sees what is in its `Windows`, `Program Files` and `ProgramData` and in its registry for the whole machine, from its next start, and can't change it: what a
  program writes stays in its own container.
- **Only setups signed by their maker get there by themselves.** For one that Mast can't verify, as OpenAL's old one, it asks you.
- **A setup that a game or launcher runs** installs into that one's container. If the shared one has it already, it finds that and adds next to nothing.
- **Windows itself isn't in it.** That part is read-only and comes with Mast.

More: [Full Mast Specification, Containers](specification.md#3-containers).

---

← [Starting programs](launching.md) · [Docs](../README.md#docs) · Next: [Games and programs](games.md) →
