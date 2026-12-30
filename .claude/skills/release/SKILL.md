---
name: release
description: Release a new version of kidglOveS - tag main with a semantic version, build the SD card image and create a GitHub release with the image attached. Use when asked to release, cut or publish a version.
argument-hint: "[major|minor|patch|X.Y.Z]"
---

# Release kidglOveS

A release is always what is on `origin/main`, never the working tree. The script
`.claude/skills/release/release.sh` does the tagging, building and publishing.

## 1. Check that it can work

- The build needs Linux, the usual Buildroot tools, about an hour and access to
  buildroot.org and the package sources. Publishing needs `gh` with write access to the repository.
- `qemu-system-aarch64` should be installed, so that the finished image gets tested.

If something is missing, say so now rather than an hour in.

A Claude Code cloud session can build but not publish: it may only push branches, not tags. Say so
at the start and release [on GitHub](#on-github) instead.

## 2. Choose the version

    git fetch origin main --tags
    git tag --list 'v*' --sort=-v:refname
    git log --no-merges <last tag>..origin/main

If nothing changed since the last tag, stop and say so. If a version or a size (major, minor,
patch) was asked for, use it. Otherwise:

- **major**: a card or saves from the last version stop working, or something was removed.
- **minor**: something new for kids or grown-ups.
- **patch**: only fixes.

Below 1.0.0, a breaking change raises the minor version. The first release is v0.1.0. Going to
1.0.0 is the user's decision. For a trial version use a suffix such as `v0.2.0-rc.1`; it is
marked as a pre-release on GitHub.

## 3. Write the notes

Write them to `build/release/notes.md` (`build/` is ignored by git). Say what changed for the people using it, in the
plain style of the README, not as a list of commits. For the first release, describe what it is.
End with:

- How to install: write `kidgloves-rg35xxpro.img.gz` to a spare microSD card, which **erases the
  card**, with a link to `docs/first-test.md` at the tag.
- Any warning in the README's status section that still applies.
- That Snes9x, Genesis Plus GX and PicoDrive are included and may not be used commercially, so the image
  may be shared for free but not sold.

Show the user the version, the commit and the notes, and ask for a go-ahead for publishing. A release is public and
people may download it at once. Skip the question only if they already approved exactly this.

## 4. Build

    .claude/skills/release/release.sh build vX.Y.Z

Run it in the background; it takes about an hour. It tags `origin/main` on this computer only, builds from
a clean checkout, checks that the image carries the version, and tests it in QEMU. If it fails it
removes the tag again and nothing has been published. Fix the cause on `main` first; don't
work around a failed check.

If it warned that the image was not tested, tell the user and ask before going on.

## 5. Publish

    .claude/skills/release/release.sh publish vX.Y.Z build/release/notes.md

It pushes the tag and creates the release with the image and its SHA-256 checksum. If the tag
was pushed but the release failed, run the same command again. Never move or reuse a tag that is on GitHub:
if a release turns out to be bad, make a new patch release.

Finish with the link to the release, and whether the image was tested.

## On GitHub

The Release workflow (`.github/workflows/release.yml`) runs the same script for steps 4 and 5 on
GitHub, so it needs no Linux computer:

1. Do steps 1 to 3, but put the notes in `docs/releases/vX.Y.Z.md` and get them onto `main` with a
   pull request.
2. The user opens Actions > Release > Run workflow, leaves the branch on `main`, enters the version and
   ticks **Publish it**. Without the tick it only builds and tests, and needs no notes; the image is then
   attached to the run.

It releases what is on `main` at that moment, and publishes nothing if the build or the QEMU test fails.
If only the publish job failed, use "Re-run failed jobs".
