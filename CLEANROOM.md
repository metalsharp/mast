<sub>[Mast](README.md) / [Docs](README.md#docs) / Clean-room rules</sub>

# Clean-room rules

Mast's core has no code that derives from Wine, ReactOS, Microsoft or any other implementation of Windows. These
rules make that statement one that can be defended. They bind everyone who writes core code, and every tool.

**What counts is where the code comes from, not who writes it.** People who work on Wine, Proton or ReactOS are welcome in all of Mast.

| At a glance | |
| --- | --- |
| **Who** | Everyone who writes core code, people and language models alike |
| **If you work on Wine** | You can write any part of Mast. None of the code may come from Wine |
| **May use** | Microsoft's public documentation, public standards, and what programs do when they run |
| **May not use** | Wine, ReactOS, Microsoft's source or its disassembled programs, or anything made from them |
| **What is kept** | A row in [PROVENANCE.md](PROVENANCE.md) for every function, attestations, and scans |
| **Still to come** | The review by a person and the scan, when the project is finished |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/docs/cleanroom-fence-dark.svg">
  <img src="assets/docs/cleanroom-fence-light.svg" width="100%" alt="What Mast's code may come from, and what not. Everyone may write every part, also people who work on Wine or ReactOS. What may be used, such as Microsoft's public pages and standards, and what may not, such as Wine, ReactOS, Microsoft's source and the text of the SDK's headers.">
</picture>

**On this page:** [Who may write code](#who-may-write-code) · [Sources](#sources) · [How the work is done](#how-the-work-is-done) · [The attestation](#the-attestation)

## Who may write code

**Everyone, in every part of Mast.** Also if you work on Wine, Proton, CrossOver or ReactOS, and also on the same part that you know from there.
The rule is about the code, not about you:

- **No code comes from them.** Nothing is copied, translated, reworded or rebuilt from their source, in any part of the core.
- **Write from the [permitted sources](#sources)**, and name the page in the function's row. If all you have for something is how Wine does it, find
  out what Windows does, from its pages or from a program that shows it, and start there.
- **Work here doesn't bind you elsewhere.** You can go on with Wine or Proton, before, after and at the same time.

The same goes for Microsoft's source, leaked or licensed. Whoever has read that leaves Windows' functions to others.

## Sources

### What core API code may come from

- Microsoft's public documentation, and its published open specifications of formats and protocols.
- Public standards: the PE format, RFCs, ECMA and ISO standards, Unicode's data files, and Arm's and Intel's
  architecture manuals.
- What Mast's own test programs show of Windows from outside, if a Windows PC becomes available.
- Published tables of system service numbers, as facts, with the table cited.
- Microsoft's published metadata of the Windows Runtime, the `.winmd` files of its NuGet package Microsoft.Windows.SDK.Contracts:
  the names, identifiers, order and types of interfaces and the values of enumerations alone, which are facts and no code. The owner allowed it
  on 24 December 2026. The files are neither in the repository nor in the package.
- The same of Microsoft's published metadata of the older interfaces, the `.winmd` files of its NuGet package
  Microsoft.Windows.SDK.Win32Metadata, on the same terms: names, identifiers, order and types, and values of enumerations. Microsoft's pages
  list an interface's methods by the alphabet, and programs call them by their place. The owner allowed it on 26 December 2026.
  What the methods do is written from the pages.
- The first eight bytes of ntdll's KiUserExceptionDispatcher, `cld` and a load of a function's address relative to the instruction, as
  a fact for interoperability: Overwatch's loader reads them and ends if they differ. That it reads them was seen by watching the
  loader's reads of Mast's own ntdll; what it wants there was known before to the language model that wrote it, from public descriptions
  of Windows, which themselves come from its machine code. The owner let this one form in on 24 December 2026. What follows it
  is Mast's own.
- The identifiers of the interfaces for spatial sound (`ISpatialAudioClient` and those that it leads to, in `bridges/audio/wasapi.hpp`) and
  the type library's of UI Automation: numbers that programs ask for, which Microsoft's pages don't print. The language model that wrote them
  knew them before. The interfaces' methods are from Microsoft's pages.
- The names Wine's Linux-side libraries export and the variables Wine sets for programs, as facts of what a program asks: `wine_get_version`,
  `wine_get_build_id` and `wine_get_host_version`, and `WINEPREFIX`, `WINELOADER`, `WINESERVER` and `WINEARCH`. The owner asked on
  30 December 2026 that Mast's Linux engine answer as Wine, since programs such as Easy Anti-Cheat ask before they take their Linux path.
  Mast is not Wine, no Wine code is used, and what follows these names is Mast's own. On the same day the owner asked that Windows programs
  which run with the Linux switch on get the same answer: their `ntdll.dll` exports the three functions, and no other program's does.
  Later that day the owner agreed to `wine_get_unix_file_name` in their `kernel32.dll`, which Easy Anti-Cheat's launcher has the name of: its
  name, its DLL, that it takes a Windows path and gives a Linux one in a block of the process's heap. The language model that wrote it knew
  these before. The code is Mast's own.
- `ntdll.dll`'s `__wine_set_unix_env` and `__wine_get_unix_env`, which set a variable of the Unix environment from two ANSI strings (a
  null value removes it) and copy one into a block of the process's (with its size; variable not found and buffer too small are
  errors):
  the owner agreed on 31 December 2026 that his MetalSharp-Wine repository's patches that port Valve's Wine
  (`patches/wine/0142-proton-s-easyanticheat-and-battleye-support` and `0159-ntdll-proton-s-exports-for-the-anti-cheat-runtimes`)
  may be read as reference for Rocket League's in-game EOS anti-cheat link. From them come this name and the fact that the
  Easy Anti-Cheat EOS bootstrapper's environment is synced into the Unix one with it (and the names `__wine_unix_call` and
  `wine_nt_to_unix_file_name` of the anti-cheat runtimes' bridges, which Mast does not need). No Wine source was read; the code is
  Mast's own. A program without the Linux half has none of it.
- The Steam bridge, `tools/steambridge/steambridge.c`, is the owner's own work from his MetalSharp-Wine repository's
  `tools/steambridge`, under the same licence. The owner asked on 30 December 2026 that Mast's app use the same bridge for a game of
  Steam's that has the Linux switch on: the game starts directly and reaches Steam, in another container, over `127.0.0.1`. It is not
  from Wine, Proton, CrossOver or ReactOS; its wording is Mast's, and its path for the program is the container's own.
- What other programs do when they run, without decompiling them beyond what the law on interoperability permits
  where the developer is.

### What it may not come from

- Wine, Proton, CrossOver, ReactOS and what derives from them, as source or decompiled.
- Microsoft's source, leaked or licensed, and disassembly of its programs.
- The text of Microsoft's SDK headers. Mast's headers are written from the documentation.
- Answers, patches and snippets that come from any of these.

## How the work is done

1. **The code counts.** Everyone may write every part. Whoever sends a change says that none of it comes from Wine, ReactOS or
   Microsoft's source, once for Windows' functions with the text below, and with each pull request.
2. **Provenance.** Every exported function has a row in [PROVENANCE.md](PROVENANCE.md): the pages it was written
   from, and the tests that check it. A change without its row is not merged.
3. **Facts, not expression.** Numbers of system services, layouts, error codes and behaviour are facts, and may
   be recorded. The code is always Mast's own.
4. **Machines.** A language model may have learned from what is forbidden here. What it writes is not trusted: a
   person reviews it against the documentation, and it is scanned like the rest.
5. **Scans.** Someone other than its author compares each change with Wine and ReactOS by a tool, and reports
   that there is a match, never the source. What matches is written anew from the documentation.
6. **Bridges are apart.** They are in repositories and libraries of their own, with their own licences. Core code
   includes no header of a bridge but `mbi.h`, which is Mast's.
7. **Records.** Attestations, provenance and scans are kept as long as the project lives.

The compiler, the proof checker and the processor model are no Windows code. Their rule is only that whatever is
taken from elsewhere keeps its licence and its notices.

> [!IMPORTANT]
> The owner decided on 20 December 2026 that the reviews and scans of rules 4 and 5 happen when the project is finished.
> Until then PROVENANCE.md lists what waits for them.

## The attestation

Whoever writes Windows' functions (`runtime/`, `signatures/`, `bridges/`) adds a signed file to `attestations/`, once, with this text:

> I have read CLEANROOM.md. Nothing that I submit is copied or derived from the source of Wine, Proton, CrossOver, ReactOS or a
> project based on them, or from Microsoft's unpublished source. Everything comes from the permitted sources, and I name them in
> PROVENANCE.md.

Files that were signed with an earlier text stay good.

---

← [Differences from Windows](docs/deviations.md) · [Docs](README.md#docs) · Next: [Provenance](PROVENANCE.md) →
