<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Installers and launchers</sub>

# Installers and launchers

**Double-click a setup, and it runs.** What it installs becomes a Mac app. Steam and its games work the same way.

> [!IMPORTANT]
> **Mast is in early development. Expect bugs, crashes and games that don't run yet.** [When something doesn't work](trouble.md) helps.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/installer-app-dark.svg">
  <img src="../assets/docs/installer-app-light.svg" width="100%" alt="Setup.exe is opened from Finder by Mast.app, in a new container. A shortcut that it puts in the Start menu or on the desktop becomes a Mac app in ~/Applications/Mast with the program's icon. Started, it runs in the same container. Moved to the Trash, it asks whether to uninstall.">
</picture>

## Launchers

| Launcher | How far |
| --- | --- |
| **Steam** | ● Installs, updates, signs in, shows the library and starts games |
| **Rockstar Games** | ◐ Signs in and shows its main window |
| **Ubisoft Connect, Battle.net, Epic Games** | ◐ Install, and show their login. Nobody has signed in yet |

Steam is at its library page in 8 to 10 seconds.

## What games bring along

Before a game's first start, Steam runs the setups that the game needs. These run through by themselves:

- Visual C++ 2008, 2010, 2013, and 2015 to 2022
- DirectX of June 2010, and its web setup
- XNA Framework 4.0
- PhysX: the setups of 2008 that older games bring along, and NVIDIA's current 9.26, with their windows and without
- .NET 10 Desktop, and the WebView2 runtime

Opened by yourself, setups of DirectX, Visual C++, .NET and PhysX install once for all your programs: [Good to know](containers.md#good-to-know).

## How setups are run

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/installer-dark.svg">
  <img src="../assets/docs/installer-light.svg" width="100%" alt="From a setup to an installed program. A .msi is run by msiexec.exe, Mast's own, with tables, dialogs, custom actions, cabinets, services and rollback. A .exe with .msi inside runs itself and then msiexec, and the signatures of Microsoft's packages are checked. An .inf is run by rundll32 and setupapi, with file queues, registry and services. A .NET one by Mono through mscoree.dll, with the assembly cache. When Steam starts a game it runs the game's redistributables first; all end with 0, and the game starts.">
</picture>

## Not there

- Windows drivers, and so programs that need one, such as kernel anti-cheat.
- Patches for the Windows Installer (`.msp`).

More: [Full Mast Specification, Installers](specification.md#13-installers).

---

← [Windows and the desktop](windows.md) · [Docs](../README.md#docs) · Next: [Kinds of programs](programs.md) →
