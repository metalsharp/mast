<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Making a release</sub>

# Making a release

A release is built on a Mac, and signed and notarized by GitHub: `.github/workflows/release.yml`. The workflow publishes nothing.

1. **Build** the package and the app: see [Building and testing by command](agents.md). Run the suites with it.
2. **Pack it**, and note the number that `shasum` prints:

   ```sh
   ditto -c -k --keepParent build/app/Mast.app build/dist/Mast-build.zip
   shasum -a 256 build/dist/Mast-build.zip
   ```

3. **Make a draft** with it:

   ```sh
   gh release create v0.2.0 build/dist/Mast-build.zip --draft --title "Mast 0.2.0" --notes-file NOTES.md
   ```

4. **Sign it.** The workflow checks the number, signs every part with Apple's timestamp, has Apple notarize it, and puts `Mast.zip` in the place
   of `Mast-build.zip`:

   ```sh
   gh workflow run release.yml -f tag=v0.2.0 -f sha256=THE_NUMBER
   ```

5. **Try the `Mast.zip`** of the draft on a Mac that never had Mast, then publish the draft on GitHub.

## What it needs

Six secrets of the repository, which `tools/release-secrets.sh` asks for, checks and sets. Run it again when the certificate, the profile or the
password for notarizing changes. **Whoever may write to the repository can use them**, so keep that list short.

`tools/release-sign.sh` does the signing, and works on any Mac with the certificate. It leaves Apple's Metal Shader Converter as Apple
signed it, and stops at anything else that the build didn't sign.
