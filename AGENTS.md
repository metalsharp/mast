# For coding agents

Mast runs Windows programs on Apple silicon. Everything goes through one command:

```sh
tools/dev status              # what is built, what is missing
tools/dev check               # seconds, after every edit
tools/dev build quick         # a package for tests, in minutes
tools/dev test --changed      # the suites for what you changed
```

Read [docs/agents.md](docs/agents.md) for the rest of it, and [CLEANROOM.md](CLEANROOM.md) **before you write any code of the core**: no source of
Wine, ReactOS or Microsoft may be read for it. `docs/technical.md` says what is where.
