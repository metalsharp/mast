<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Building and testing by command</sub>

# Building and testing by command

`tools/dev` builds Mast, tests it and tries programs with it. It is made for coding agents and for people in a hurry: short
commands, short answers, and an exit code that is 0 only if all went well.

| At a glance | |
| --- | --- |
| **Start with** | `tools/dev status`: what is built, whether it is older than the sources, what is missing |
| **After a change** | `tools/dev check`, `build quick`, `test --changed`: about four minutes together |
| **For programs** | `--json` before the command gives one JSON object |
| **It never** | signs in, sends or publishes anything, or touches your containers, apps, clipboard and settings |

**On this page:** [The way of a change](#the-way-of-a-change) · [Builds](#builds) · [Tests](#tests) · [Trying a program](#trying-a-program) · [Scripts](#scripts-for-windows) · [Rules](#rules)

## The way of a change

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/agents-change-dark.svg">
  <img src="../assets/docs/agents-change-light.svg" width="100%" alt="The way of a change. Edit, then tools/dev check in 12 seconds, build quick in 1 to 3 minutes, and test --changed. For a change that is finished: build full, about 50 minutes as a job with Rattle, and test --all --with main, every suite in about 7 minutes. Nothing is published by any of this.">
</picture>

```sh
tools/dev status              # is the package up to date?
tools/dev check               # 12 seconds: the rules, the types, the signature table
tools/dev build quick         # under two minutes on a quiet Mac
tools/dev test --changed      # the suites for the files that differ from origin/main
tools/dev test --last-failed  # after the fix
```

`check` names the file and the line of a mistake in `runtime/src` or `cpu/src`. The copies it names, `xmldom.rs` for example, have
the lines of the `.rt` files.

## Builds

| Command | What it makes | How long |
| --- | --- | --- |
| `build quick` | `build/dev/quick`, with the core compiled by rustc. For tests | 1 to 3 minutes |
| `build release` | `build/mast.framework` with that same core, for [a release](releasing.md) | 2 to 4 minutes |
| `build host` | `build/mast.framework`, from the last full build with `host/`, `bridges/` and `resources/` as they are now | 1 to 2 minutes |
| `build full` | The same, with the core compiled by Rattle. A job | About 50 minutes |
| `build resume` | Goes on with a full build that was stopped | The rest |
| `build rosetta` | `build/intel`: [the build for Rosetta 2](rosetta.md). Anyone can make it, with the Mac's own ad-hoc signature | 1 to 3 minutes |

A [developer archive](../CONTRIBUTING.md#start-in-minutes) brings what all but `build full` need, so that a new checkout is ready in minutes.

Rattle is stricter than rustc: what the quick build takes, the full one may refuse. So a change to `runtime/` or `cpu/` is finished only
after a full build and the suites with it, `tools/dev test --all --with main`. Releases since 1.1.0 may have rustc's core, so a change can be in
one before Rattle took it: the next full build may ask for changes then.

A full build works on a copy of the sources, so editing goes on meanwhile. It is stopped when under 8 % of the Mac's memory is
free, because a Mac without memory restarts. Do nothing else that is heavy beside it.

One step takes 18 GB for two minutes, which a Mac of 16 GB has only as swap: leave 12 GB free on the internal disk, even when the
checkout is on another one.

```sh
tools/dev build full          # says the job's name
tools/dev jobs
tools/dev log                 # the last job's last lines
tools/dev wait --seconds 600  # ends with 0 once the job has ended well
tools/dev stop
```

A package has to be signed. Put `MAST_IDENTITY` and `MAST_PROFILE` into the environment or into `build/signing.env`, a shell
file that git doesn't see. Engines that aren't in `bridges/` are taken from `build/engines`, a folder or a link to one.

How a release is signed and notarized: [Making a release](releasing.md).

## Tests

```sh
tools/dev test --list                  # every suite, and which ones want more than this command gives them
tools/dev test msi setups              # by name, side by side
tools/dev test processes/mods.sh       # or by file, from tests/
tools/dev test --all --with main       # all of them, with the package in build/
tools/dev test --with rosetta intel    # what only the build for Rosetta 2 has
```

A suite that fails shows its last telling lines; the whole log is in `build/dev/logs`. Suites that show windows run one at a time.
Every suite gets no sound, no question on the screen, and the US's locale and keyboard.

## Trying a program

```sh
tools/dev compile try.c                      # says the path of the .exe; --bits 32, --arm64, -l user32
tools/dev run build/dev/programs/try-x86_64.exe one two
tools/dev run --trace 'Reg*,CreateFileW' game.exe      # which calls it makes, and what they gave
tools/dev look game.exe                      # the same, with a picture of each window after two seconds
tools/dev crash                              # where mast-host itself crashed last
mast record --to b.tape game.exe              # a run that can be replayed: mast replay [--trace] b.tape
mast debug game.exe                          # the Mac's lldb on the Windows program
```

`run` gives the program a container under `build/dev/run`, kept until `--fresh`. Its exit code is 0 if the program's was; the
program's own is on the last line and in the JSON. The program sees neither the shell's variables (`--env NAME=VALUE`) nor
the Mac's folders: files that it needs go beside it. Questions are answered with no and shown as `it asked`.

`--sandbox` and `--no-network` are those of [`mast run`](technical.md#the-command), and right for a program that nobody knows.

## Scripts for windows

`look --script FILE` does these steps before the pictures. The real mouse and keyboard don't reach the program meanwhile.

| Step | What it does |
| --- | --- |
| `wait MS` | Waits |
| `window TITLE` | Waits up to 20 s for a window with TITLE in its title. Keys and clicks go to it from then on |
| `click X Y`, `dclick`, `rclick` | A click at a point of the window's content, from its top left |
| `drag X Y X Y`, `wheel X Y N` | The left button held from one point to the other; N notches of the wheel |
| `type TEXT`, `key ctrl+s` | Text, with `\n` for Return; a key with its modifiers |
| `key cmd+s`, `key opt+left` | A key as the Mac's keyboard sends it, which may become [another](launching.md#mac-shortcuts) |
| `menu TITLE` | An item of the program's menu in the Mac's menu bar |
| `screen PATH`, `scene PATH` | A picture of the window as the Mac shows it; of all the program's windows |
| `until PATH TEXT` | Waits up to 20 s for a line in a file |

The rest are listed above `script_counts` in `host/ui.m`.

## Rules

- **Clean room.** Read [CLEANROOM.md](../CLEANROOM.md) before writing code of the core. No source of Wine, ReactOS or Microsoft, and no page that
  quotes it.
- **Every exported function has a row** in `signatures/` with its source. `tools/dev check` renews
  [PROVENANCE.md](../PROVENANCE.md)'s tables.
- **The core is written in Rattle**, `runtime/src` and `cpu/src`. What faces the Mac is in `host/` and `bridges/`.
- **Other people's programs stay whole**: no patches, and nothing that gets around a protection.
- **What gets into `main`** comes by a pull request that the owner reviews: [Contributing](../CONTRIBUTING.md).
- **Releases** are the owner's to publish.

---

← [Building Mast](technical.md) · [Docs](../README.md#docs) · Next: [The build for Rosetta 2](rosetta.md) →
