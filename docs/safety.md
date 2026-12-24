<sub>[Mast](../README.md) / [Docs](../README.md#docs) / What a program may do</sub>

# What a program may do on your Mac

**A Windows program sees its own files and those you give it, and nothing else.** Two switches limit it further.

<a href="../assets/docs/sandbox-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/sandbox-dark.svg">
  <img src="../assets/docs/sandbox-light.svg" width="100%" alt="What a program may reach, by default and with the sandbox. Its container and folder: both times. Folders the user picked: in the sandbox those picked before it started. Other files of the user: refused by Mast, and in the sandbox by macOS too. Keychain, other apps and Apple events: refused by macOS in the sandbox. Network, windows, sound, controllers and Metal: allowed in both.">
</picture></a>

## The first start

Before a downloaded program runs for the first time, Mast asks once. It says where the program came from, and who signed it.

## Two switches

| Switch | What it does | For one start | Always, for a game |
| --- | --- | --- | --- |
| **No network** | The program and all it starts can't reach the internet | `mast run --no-network` | `network off` |
| **Sandbox** | macOS itself keeps the program from your other files, the Keychain and other apps | `mast run --sandbox` | `sandbox on` |

The last column goes into [the game's options](launching.md#options-of-a-game-and-which-engine-draws-it).

## Why the sandbox isn't always on

Some things that ordinary programs do don't work inside it:

- installers that become Mac apps, and links that open in your browser;
- programs that make a certificate of their own;
- a launcher's games on another disk;
- the first start of each program is slower.

So use it for programs that you don't trust.

> [!WARNING]
> Without the sandbox, Mast's own rules keep ordinary programs to their files. They aren't a wall against a program that is written to break out.

## What Mast itself does

- It sends nothing: no analytics, no account, no licence check.
- It installs no service that keeps running.

More: [Full Mast Specification, Security and privacy](specification.md#16-security-and-privacy).

---

← [When something doesn't work](trouble.md) · [Docs](../README.md#docs) · Next: [VoiceOver](voiceover.md) →
