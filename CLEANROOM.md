# Clean-room rules

Mast's core has no code that derives from Wine, ReactOS, Microsoft or any other implementation of Windows. These
rules make that statement one that can be defended. They bind everyone who writes core code, and every tool.

## What core API code may come from

- Microsoft's public documentation, and its published open specifications of formats and protocols.
- Public standards: the PE format, RFCs, ECMA and ISO standards, Unicode's data files, and Arm's and Intel's
  architecture manuals.
- What Mast's own test programs show of Windows from outside, if a Windows PC becomes available.
- Published tables of system service numbers, as facts, with the table cited.
- What other programs do when they run, without decompiling them beyond what the law on interoperability permits
  where the developer is.

## What it may not come from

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

The owner decided on 20 December 2026 that the reviews and scans of rules 4 and 5 happen when the project is finished.
Until then PROVENANCE.md lists what waits for them.

## The attestation

Each core API author adds a signed file to `attestations/` with this text:

> I have read CLEANROOM.md. I have not contributed to Wine, ReactOS or a project based on them, and I have not
> read their source or Microsoft's unpublished source for what I write here. Everything I submit comes from the
> permitted sources, and I name them in PROVENANCE.md.
