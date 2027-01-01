---
name: release
description: Release a new version of kidglOveS - open a pull request with the release notes; merging it makes GitHub Actions tag main, then build, test and publish the SD card image. Works in a cloud session. Use when asked to release, cut or publish a version.
argument-hint: "[major|minor|patch|X.Y.Z]"
---

# Release kidglOveS

A release is always what is on `origin/main`, never the working tree. Your part is a pull request with the
release notes; the user's part is merging it. GitHub Actions does the rest:

1. `.github/workflows/tag.yml` sees the new notes on `main` and tags `main` with their version.
2. `.github/workflows/release.yml` builds an image for each handheld from the tag, tests them in QEMU, makes the updaters for a Mac and Windows
   with these images inside, and publishes it all.

So this works from anywhere, also from a Claude Code cloud session, which may push branches but not tags. Don't
push a tag or create a release yourself. Where `gh run` and `gh pr` are refused, use `gh api`.

## 1. Check that the image builds

A tag can't be taken back, so a version whose build fails is used up. Look for a Release run on `main` that passed:

    gh api 'repos/{owner}/{repo}/actions/workflows/release.yml/runs?status=success&per_page=5' --jq '.workflow_runs[] | {head_sha, html_url}'

If `os/`, `launcher/`, `tests/` or the `Makefile` changed since its commit, or there is none, ask the user to do a
trial first: Actions > Release > Run workflow, on `main`. It builds and tests, and publishes nothing.

A change to `os/` or the `Makefile` starts that trial by itself when it reaches `main`. It also keeps the finished
system in GitHub's cache, so that a release only has to build the launcher. If that trial is still running, wait for it.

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

Write them to `docs/releases/vX.Y.Z.md`, on a new branch from `origin/main`. Say what changed for the people using it, in the
plain style of the README, not as a list of commits. For the first release, describe what it is.
End with:

- How to install: write `kidgloves-rg35xxpro-vX.Y.Z.img.gz`, or `kidgloves-r36s-vX.Y.Z.img.gz` for the R36S, to a spare microSD card, which **erases the
  card**, with a link to `docs/first-test.md` at the tag.
- How to update: the updaters for a Mac and Windows, which are published with the images, keep games and saves. Link to the README's
  "Update" section at the tag. They do not replace the bootloader. If the new system doesn't start with the one of an earlier
  version (look for changes to `uboot.config`, the `uboot` patches, `r36s-bootloader` or `genimage.cfg`), say that those cards
  have to be written as a whole, which erases them.
- Any warning in the README's status section that still applies.
- That Snes9x, Genesis Plus GX and PicoDrive are included and may not be used commercially, so the image
  may be shared for free but not sold.

## 4. Open the pull request

Commit only the notes, push the branch and open a pull request to `main` called "Release vX.Y.Z". Put in it the
commit of `main` it is based on, what is in the release, and this warning: **merging publishes the release**,
without asking again, and people may download it at once.

Show the user the version, the commit and the notes with the link. Merging is their go-ahead, so leave it to them.
What gets released is `main` right after the merge. If something else is merged first, update the notes.

## 5. Check that it was published

After the merge the build takes a few minutes, or about a quarter of an hour if the system has to be built too. Check back then rather than waiting:

    gh api 'repos/{owner}/{repo}/actions/runs?per_page=5' --jq '.workflow_runs[] | {id, name, head_branch, status, conclusion, html_url}'
    gh api repos/{owner}/{repo}/releases/tags/vX.Y.Z --jq '{html_url, prerelease, assets: [.assets[].name]}'

Nothing is published unless the images for all handhelds build, carry the version and pass the QEMU test. If it fails:

- because of the network or GitHub: have the failed jobs run again. If the tag is there but no Release run, start
  Release by hand on the tag instead of on `main`; that publishes.
- because of the code: fix it on `main` and release the next version. Never move or reuse a tag that is on
  GitHub, and don't work around a failed check.

If a release turns out to be bad, make a new patch release.

Finish with the link to the release, and that the image was tested in QEMU but not on a handheld.
