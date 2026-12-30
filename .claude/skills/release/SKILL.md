---
name: release
description: Release a new version of kidglOveS - commit the release notes, tag main with a semantic version, and let GitHub Actions build, test and publish the SD card image. Use when asked to release, cut or publish a version.
argument-hint: "[major|minor|patch|X.Y.Z]"
---

# Release kidglOveS

A release is always what is on `origin/main`, never the working tree. The script
`.claude/skills/release/release.sh` commits the notes and pushes the tag. The tag starts the Release workflow
(`.github/workflows/release.yml`), which builds the image, tests it in QEMU and publishes it.

## 1. Check that it can work

- Tagging needs git with write access to `main` and to tags. A Claude Code cloud session doesn't have
  that: it may only push branches. Do steps 2 and 3 there, then give the user the notes and the command
  from step 4 to run on their own computer.
- A tag can't be taken back, so the image should be known to build. If anything under `os/` or `launcher/`
  changed since the last build that passed, suggest a trial first: Actions > Release > Run workflow, on
  `main`. It builds and tests, and publishes nothing.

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

Write them to `build/release/notes.md` (`build/` is ignored by git; step 4 commits them). Say what changed for the people using it, in the
plain style of the README, not as a list of commits. For the first release, describe what it is.
End with:

- How to install: write `kidgloves-rg35xxpro.img.gz` to a spare microSD card, which **erases the
  card**, with a link to `docs/first-test.md` at the tag.
- Any warning in the README's status section that still applies.
- That Snes9x, Genesis Plus GX and PicoDrive are included and may not be used commercially, so the image
  may be shared for free but not sold.

Show the user the version, the commit and the notes, and ask for a go-ahead for publishing. Tagging publishes
the release without asking again, and people may download it at once. Skip the question only if they already approved exactly this.

## 4. Commit the notes and tag

    .claude/skills/release/release.sh tag vX.Y.Z build/release/notes.md

It commits the notes to `main` as `docs/releases/vX.Y.Z.md`, tags that commit and pushes both together. It
works in a checkout of its own, so uncommitted work stays as it is. If `main` moved since step 2, the push
is refused and nothing has happened: look at what is new, and ask again if it changes the release.

## 5. Watch it being published

    gh run list --workflow release.yml
    gh run watch <run id> --exit-status

Run the second one in the background; it can take an hour. Nothing is published unless the image builds,
carries the version and passes the QEMU test. If it fails:

- because of the network or GitHub: `gh run rerun <run id> --failed`.
- because of the code: fix it on `main` and release the next version. Never move or reuse a tag that is on
  GitHub, and don't work around a failed check.

If a release turns out to be bad, make a new patch release.

Finish with the link to the release, and that the image was tested in QEMU but not on a handheld.
