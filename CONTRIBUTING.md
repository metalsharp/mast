<sub>[Mast](README.md) / [Docs](README.md#docs) / Contributing</sub>

# Contributing

**Mast is in early development, and help is welcome:** reports, games you tried, code, translations and docs.

| You want to | Do this |
| --- | --- |
| **Report a problem** | [Open an issue](https://github.com/metalsharp/mast/issues/new/choose). [When something doesn't work](docs/trouble.md) says where the report file is; look through it for names before you attach it |
| **Say how a game runs** | The same, with the form for games: the engine, your Mac, and how far it came |
| **Report a hole in security** | [In private](SECURITY.md) |
| **Change something** | Read on. For something large, open an issue first, so that nobody works for nothing |

## Three rules

1. **Clean room.** Read [CLEANROOM.md](CLEANROOM.md) before you write code of the core (`runtime/`, `cpu/`, `signatures/`, `host/`, `bridges/`). It comes from
   Microsoft's public documentation, public standards, and what programs do when they run. If you have worked on Wine, ReactOS or a project
   based on them, or read Microsoft's source, you are welcome in everything else: the app, tests, docs, tools and the graphics engines.
2. **Programs stay whole.** Mast runs them as they are. A change that patches a program or gets around a protection can't be taken.
3. **Your work, under Mast's licence.** What you send is yours to give, and comes under [AGPL-3.0 only](LICENSE), as the rest is. Code by others keeps
   its licence and gets a row in [Third-party licensing](third_party_licensing.md).

Work with a language model is held to the same rules, and the person who sends it answers for it.

## Start in minutes

```sh
git clone --recurse-submodules https://github.com/metalsharp/mast
cd mast
```

Each release has an archive for developers with what takes long to build. Take the one for you, check out the commit that its
`build/DEVELOPER.txt` names, unpack it in the checkout, and get the [Blood](docs/blood.md) compiler:

```sh
tar -xzmf Mast-VERSION-dev-x86_64.tar.gz     # -m: newer than the checkout's files, so nothing is made again
tools/blood.sh
```

| | `Mast-VERSION-dev-x86_64.tar.gz` | `Mast-VERSION-dev-arm64.tar.gz` |
| --- | --- | --- |
| **Makes** | [The build for Rosetta 2](docs/rosetta.md) | The main build |
| **Needs** | macOS 15 or later, Xcode's command-line tools, Rust with its target `x86_64-apple-darwin` | macOS 27, Xcode's command-line tools, Rust, and a certificate and a profile of your own from Apple's developer programme |
| **First command** | `tools/dev build rosetta` | `tools/dev build quick` |
| **Good for** | Windows' functions, windows, sound, launching, most games | All of it, and the translator |

Everything from nothing, with the core compiled by Rattle: [Building Mast](docs/technical.md).

## A change, step by step

```sh
git switch -c what-it-does
tools/dev check               # seconds, after every edit
tools/dev build quick         # or: build rosetta
tools/dev test --changed      # the suites for what you changed
```

- **A Windows function** has a row in `signatures/` with the page it was written from, and a test. [Signature table](signatures/README.md) says how.
- **A fix** comes with a test that fails without it, where one can be written.
- **Docs** say what Mast is and does, in short sentences, with pictures for light and dark.
- **Commit messages** say what is different for whoever uses Mast.

More of `tools/dev`: [Building and testing by command](docs/agents.md).

## The pull request

Open it against `main`. The owner, [@aaf2tbz](https://github.com/aaf2tbz), reviews every one, and it is merged after their approval. A new push needs
a new look. The first time you write code of the core, add a signed file to `attestations/` with
[this text](CLEANROOM.md#the-attestation).

---

[Docs](README.md#docs) · Next: [Building Mast](docs/technical.md) →
