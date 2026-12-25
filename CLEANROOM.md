<sub>[Mast](README.md) / [Docs](README.md#docs) / Clean-room rules</sub>

# Clean-room rules

Mast's core has no code that derives from Wine, ReactOS, Microsoft or any other implementation of Windows. These
rules make that statement one that can be defended. They bind everyone who writes core code, and every tool.

| At a glance | |
| --- | --- |
| **Who** | Everyone who writes core code, people and language models alike |
| **May use** | Microsoft's public documentation, public standards, and what programs do when they run |
| **May not use** | Wine, ReactOS, Microsoft's source or its disassembled programs, or anything made from them |
| **What is kept** | A row in [PROVENANCE.md](PROVENANCE.md) for every function, attestations, and scans |
| **Still to come** | The review by a person and the scan, when the project is finished |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/docs/cleanroom-fence-dark.svg">
  <img src="assets/docs/cleanroom-fence-light.svg" width="100%" alt="Two groups with a fence between them. The core group writes the loader, the translator, the runtime and the Windows API, and has not worked on Wine or ReactOS. The bridge group ports the graphics engines, whose code faces Wine, and writes no core API code. Only mbi.h, which is Mast's own, crosses the fence. Below: what may be used, such as Microsoft's public pages and standards, and what may not, such as Wine, ReactOS, Microsoft's source and the text of the SDK's headers.">
</picture>

**On this page:** [Sources](#sources) · [How the work is done](#how-the-work-is-done) · [What was seen by accident](#what-was-seen-by-accident) · [The attestation](#the-attestation)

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
- The first eight bytes of ntdll's KiUserExceptionDispatcher, `cld` and a load of a function's address relative to the instruction, as
  a fact for interoperability: Overwatch's loader reads them and ends if they differ. That it reads them was seen by watching the
  loader's reads of Mast's own ntdll; what it wants there was known before to the language model that wrote it, from public descriptions
  of Windows, which themselves come from its machine code. The owner let this one form in on 24 December 2026. What follows it
  is Mast's own.
- The identifiers of the interfaces for spatial sound (`ISpatialAudioClient` and those that it leads to, in `bridges/audio/wasapi.hpp`) and
  the type library's of UI Automation: numbers that programs ask for, which Microsoft's pages don't print. The language model that wrote them
  knew them before. The interfaces' methods are from Microsoft's pages.
- What other programs do when they run, without decompiling them beyond what the law on interoperability permits
  where the developer is.

### What it may not come from

- Wine, Proton, CrossOver, ReactOS and what derives from them, as source or decompiled.
- Microsoft's source, leaked or licensed, and disassembly of its programs.
- The text of Microsoft's SDK headers. Mast's headers are written from the documentation.
- Answers, patches and snippets that come from any of these.

## How the work is done

1. **Two groups.** Whoever ports a graphics bridge works with code that faces Wine, and writes no core API code.
   Whoever has worked on Wine, ReactOS or a project based on them is in the bridge group. Core API authors attest
   that they have not, with the text below.
2. **Provenance.** Every exported function has a row in [PROVENANCE.md](PROVENANCE.md): the pages it was written
   from, and the tests that check it. A change without its row is not merged.
3. **Facts, not expression.** Numbers of system services, layouts, error codes and behaviour are facts, and may
   be recorded. The code is always Mast's own.
4. **Machines.** A language model may have learned from what is forbidden here. What it writes is not trusted: a
   person reviews it against the documentation, and it is scanned like the rest.
5. **Scans.** Someone outside the core group compares each change with Wine and ReactOS by a tool, and reports
   that there is a match, never the source. What matches is written anew from the documentation.
6. **Bridges are apart.** They are in repositories and libraries of their own, with their own licences. Core code
   includes no header of a bridge but `mbi.h`, which is Mast's.
7. **Records.** Attestations, provenance and scans are kept as long as the project lives.

The compiler, the proof checker and the processor model are no Windows code. Their rule is only that whatever is
taken from elsewhere keeps its licence and its notices.

> [!IMPORTANT]
> The owner decided on 20 December 2026 that the reviews and scans of rules 4 and 5 happen when the project is finished.
> Until then PROVENANCE.md lists what waits for them.

## What was seen by accident

Rule 7 keeps these too, so that the review can look at the code in question.

| Date | What | The code | What it rests on instead |
| --- | --- | --- | --- |
| 24 December 2026 | A web search about the order of window messages answered with a summary that paraphrased an old document of Wine's. No page of it was opened | The first WM_SIZE of an overlapped window, `F_FIRST_SIZE` in `runtime/src/window.rt` | The idea was written down before the search. A game's dialog needs it, as a trace of its calls shows, and Microsoft's page on WM_WINDOWPOSCHANGED |
| 24 December 2026 | A web search about Microsoft's install engine, inseng.dll, answered with a summary that named an interface file of Wine's and some of its functions, from a mirror. No page of it was opened | The install engine of DirectX's web setup | Whoever saw the summary doesn't write it. Another author does, who hasn't seen it, from what the setup asks for as it runs |

## The attestation

Each core API author adds a signed file to `attestations/` with this text:

> I have read CLEANROOM.md. I have not contributed to Wine, ReactOS or a project based on them, and I have not
> read their source or Microsoft's unpublished source for what I write here. Everything I submit comes from the
> permitted sources, and I name them in PROVENANCE.md.

---

← [Differences from Windows](docs/deviations.md) · [Docs](README.md#docs) · Next: [Provenance](PROVENANCE.md) →
