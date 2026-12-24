<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Files and settings</sub>

# Where a program's files are

**Each Windows program gets a folder of its own, its container.** It sees a normal `C:` drive there. Nothing has to be set up.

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
| `D:` | The folder that the program is in |
| `E:` | The folder that it was started in |
| `F:` to `Y:` | Folders you picked in a file dialog. The program keeps access to them |

Your other files aren't visible to it.

## Good to know

- **A launcher and its games share one container.** What Steam installs is in Steam's.
- **Updating Mast changes nothing in it.** Programs, logins and saved games stay.
- **Deleting a container deletes all that is in it**, games and saves too. The program then starts afresh.
- **Many containers are normal.** Each installer or program that you open by itself gets one, so ten make ten. The app's page **Storage** lists them
  with their sizes, and moves one, or all empty ones, to the Trash.
- **A DirectX or Visual C++ setup that you open by itself helps no other program**, as it installs into its own container. Games bring theirs along, and the
  launcher runs it in the right one.
- **Windows itself isn't in it.** That part is read-only and comes with Mast.

More: [Full Mast Specification, Containers](specification.md#3-containers).

---

← [Starting programs](launching.md) · [Docs](../README.md#docs) · Next: [Games and programs](games.md) →
