<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Making a release</sub>

# Making a release

**One release has two builds, each as a disk image, and an archive for developers of each.** They are built on a Mac, and GitHub signs and
notarizes them: `.github/workflows/release.yml`. The owner looks at the draft and publishes it.

| File | For |
| --- | --- |
| `Mast-VERSION-arm64.dmg` | Apple silicon with macOS 27 or later |
| `Mast-VERSION-x86_64.dmg` | Apple silicon with macOS 15 or later, with [Rosetta 2](rosetta.md) |
| `Mast-VERSION-dev-arm64.tar.gz` | [Working on Mast](../CONTRIBUTING.md#start-in-minutes), with a certificate |
| `Mast-VERSION-dev-x86_64.tar.gz` | Working on Mast with free tools alone |

Each has a `.sha256` beside it. Mast's own updates look for these names.

## The steps

1. **Build.** `tools/dev build full` for the main build, then its suites: `tools/dev test --all --with main`. The other one, from the same
   commit: `tools/dev build rosetta` and `tools/dev test --with rosetta intel`.
2. **Pack.** It takes the version and `MAST_IDENTITY`, makes the four files in `build/dist/VERSION`, and prints the number for step 4. It stops if a
   change isn't committed or the full build is older than the core's sources:

   ```sh
   tools/release-pack.sh 0.2.0
   ```

3. **Make a draft** with them:

   ```sh
   gh release create v0.2.0 build/dist/0.2.0/* --draft --title "Mast 0.2.0" --notes-file NOTES.md
   ```

4. **Sign.** The workflow checks every file against that number. It signs each part of both apps with Apple's timestamp, has Apple notarize the
   apps and the disk images, attaches the tickets, and puts the images in the place of the two `Mast-build` files:

   ```sh
   gh workflow run release.yml -f tag=v0.2.0 -f sha256=THE_NUMBER
   ```

5. **Try both images** of the draft on a Mac that never had Mast, then publish the draft on GitHub.
6. **Homebrew follows by itself** within six hours: [metalsharp/homebrew-tap](https://github.com/metalsharp/homebrew-tap) looks for a new release and
   writes its cask. `gh workflow run update.yml -R metalsharp/homebrew-tap` does it at once. It takes versions like 1.2.3, not test versions.

`tools/release-image.sh build/app/Mast.app try.dmg` makes an unsigned image for a look at it.

## What it needs

Six secrets of the repository, which `tools/release-secrets.sh` asks for, checks and sets. Run it again when the certificate, the profile or the
password for notarizing changes. The workflow runs from `main` alone, in the environment `release`, where the owner says yes to each run once
`tools/protect-main.sh` has set that.

`tools/release-sign.sh` does the signing, and works on any Mac with the certificate. It leaves Apple's Metal Shader Converter as Apple
signed it, and stops at anything else that the build didn't sign. The build for Rosetta 2 has the hardened runtime with the three rights in
`host/intel/release.entitlements`, which need no profile.

---

← [The build for Rosetta 2](rosetta.md) · [Docs](../README.md#docs) · Next: [Blood](blood.md) →
