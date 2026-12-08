---
name: release
description: Make an OpenCol release (vX.Y.Z) from any machine. The CHANGELOG, the release notes in docs/releases/, the README, the tag, and what GitHub Actions then builds and publishes (every package, the GitHub release, the website). Use when asked to release, ship, tag or publish a version of OpenCol, or to check that a release went out.
---

# Releasing OpenCol

A release is **a commit and a tag**. The tag triggers `.github/workflows/release.yml`, which
builds every package, publishes the GitHub release and tells the website. So the steps are the
same on any machine (Mac, Linux, Windows, an agent's checkout): nothing here needs a Mac,
Docker or the game. The writing rules are in `AGENTS.md`, *Releases*. Follow them.

## 1. Choose the version

- Read `CHANGELOG.md` → *By release* for the last version, and `git log vLAST..origin/main`
  for what's new.
- New features or rule options → bump the minor version (0.14.0 → 0.15.0). Only fixes → bump
  the patch version (0.15.0 → 0.15.1).
- Below, `VERSION` is `X.Y.Z` with no `v`, and the tag is `vX.Y.Z`.
- If the person asking hasn't named the version, propose one and say why.

## 2. The release commit (on a branch, as a pull request)

1. **CHANGELOG.md**
   - Change every `(next)` to the release. Use the short form the file already uses:
     `(0.15)` for a minor release, `(0.15.1)` for a patch release.
   - Do the same in the *Before and after* rows.
   - Add the release's line at the top of *By release*:
     `- **X.Y.Z** (YYYY-MM-DD): one or two lines.` Use the day you tag it.
2. **docs/releases/vX.Y.Z.md**: the GitHub release's notes, word for word.
   - Start from the template in `AGENTS.md` → *Releases*. The last release's file in
     `docs/releases/` is a worked example.
   - Pin every picture and link to `vX.Y.Z`.
   - End with the CHANGELOG link.
   - The *Download* part names every package: the `.zip` files for Windows and macOS, and the
     `.tar.gz` for Linux (unpack it into the game's folder; glibc 2.29 or later).
   - Say what to do when coming from the last release.
3. **README.md / docs/GUIDE.md**: only what the release changes. A new setting, menu item or
   rule option updates the GUIDE. A big feature may add one line to *What is different*.
4. Run the check until it passes. It needs only Python 3 and checks the CHANGELOG and the
   notes:
   ```sh
   python3 tools/release_check.py X.Y.Z
   ```
5. Commit with the message `Release X.Y.Z`. Open the pull request, and let it be merged as any
   other.

## 3. Tag it: this is the release

Once the release commit is on `main`, run this. It's the one step that publishes, so confirm
with the person asking before you push the tag.
```sh
git fetch origin && git checkout origin/main
python3 tools/release_check.py X.Y.Z          # once more, on main
git tag -a vX.Y.Z -m "OpenCol X.Y.Z" && git push origin vX.Y.Z
```

## 4. What happens by itself

The `release` workflow, started by the tag:
1. Runs `tools/release_check.py X.Y.Z --tagged` on the tag. It stops here if anything is
   missing.
2. Builds the packages with `tools/release.sh`: macOS and Windows on a Mac runner, Linux in its
   container on a Linux runner.
3. Publishes the GitHub release *OpenCol X.Y.Z*:
   - the notes from `docs/releases/vX.Y.Z.md`;
   - `opencol-X.Y.Z-macos.zip`, `-windows-x64.zip`, `-windows-x86.zip` and
     `-linux-x64.tar.gz`;
   - `SHA256SUMS.txt`.
4. Sends `opencol-release` to OpenCol/OpenCol.github.io (the `SITE_DISPATCH_TOKEN` secret).
   The website then shows:
   - the new version and its download buttons;
   - `/changelog/X.Y.Z/`;
   - the CHANGELOG and the rules page.

   Without the secret, the website updates in its morning build.

Nothing in OpenCol.github.io is edited for a release. Its `snapshot/` folder is frozen: it
keeps the releases from before the repository was public. Don't regenerate it.

You don't have to wait for the workflow. Report the tag and the workflow run
(`gh run list -R OpenCol/OpenCol --workflow release.yml -L 1`). If it fails:
- fix the cause;
- if the fix is in the paperwork, move the tag to a new release commit;
- then run it again: *Actions → release → Run workflow* with the tag, or
  `gh workflow run release.yml -R OpenCol/OpenCol -f tag=vX.Y.Z`.

A run again replaces the packages and the notes.

## Building packages yourself

`tools/release.sh` is what the runners run. Use it to try packages out before a release:
- macOS and Windows build only on a Mac.
- Linux builds wherever Docker runs.
- `RELEASE_CHECK=0` skips the release check, for packages that aren't a release:

```sh
RELEASE_CHECK=0 tools/release.sh X.Y.Z-test                         # on a Mac with Docker: all three
RELEASE_CHECK=0 RELEASE_TARGETS=linux tools/release.sh X.Y.Z-test   # on Linux
```

The packages and `SHA256SUMS.txt` end up in `build/release/`.
