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
- The poll of sockets through Windows' AFD driver, which Microsoft doesn't document: `\Device\Afd`, the code of IOCTL_AFD_POLL,
  the layout of AFD_POLL_INFO and the bits of its events, as the open source of wepoll (BSD) and libuv (MIT) has them and as programs
  that use them were seen to call it (the Glyph launcher's libzmq). wepoll and libuv are neither Wine nor ReactOS, though their
  definitions may first have been worked out from ReactOS's. The owner allowed it on 31 December 2026 (`winsock::afd_poll`).
- What two programs of Microsoft's need of Windows, which the language model that wrote the code found by reading parts of their machine code: Edge's WebView2
  91 (`msedge.dll`), as Forza Horizon 5 brings it, and Forza Horizon 5, whose studio is Microsoft's. That was against the rule below, and it
  told Avery so before any of it was kept. What came of it is why three things are there: the providers of performance counters
  (`runtime/src/perflib.rt`), the size of a large page (`k_base::GetLargePageMinimum` and the same number in the memory that Windows shares with programs)
  and `rtl::RtlGetCurrentDirectory_U`. No code of either program is in Mast, and what the functions do is written from Microsoft's pages where there are
  any. The owner let these three in on 1 January 2027. It is no leave to read more: the rule stands.
- Logitech's published descriptions of its wheels, for force feedback on them (`bridges/input/logitech.cpp`): "Logitech Force Feedback Protocol
  V1.6" of 17 December 2020 (opensource.logitech.com), written for open source drivers, and what its repository Logitech/cpg-docs has on HID++ 2.0,
  with the product numbers of two newer wheels from the public list of USB IDs (linux-usb.org). The owner allowed Logitech's document on
  1 January 2027. No driver for these wheels was read, Linux' and SDL's among them. The documents aren't in the repository.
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
