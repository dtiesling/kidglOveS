#!/bin/bash
# Releases kidglOveS. See SKILL.md.
#   release.sh tag     vX.Y.Z notes.md      commit the notes to main, if they aren't there, and tag main on GitHub
# .github/workflows/tag.yml runs it. The tag gets .github/workflows/release.yml going, which runs the other two:
#   release.sh build   vX.Y.Z               build the image from the tag and test it in QEMU
#   release.sh publish vX.Y.Z               create the GitHub release with the image
set -euo pipefail

die() { echo "release: $*" >&2; exit 1; }

cmd=${1:-} tag=${2:-}
num='(0|[1-9][0-9]*)'
id='(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)'
[[ $tag =~ ^v$num\.$num\.$num(-$id(\.$id)*)?$ ]] || die "'$tag' is not a semantic version like v1.2.3 or v1.2.3-rc.1"

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
work=$root/build
src=$work/release/src
out=$work/release/output
dist=$work/release/$tag
image=kidgloves-rg35xxpro.img.gz                  # as the build calls it
asset=kidgloves-rg35xxpro-$tag.img.gz              # as people download it
notes=docs/releases/$tag.md

has_tag() { git rev-parse -q --verify "refs/tags/$tag" >/dev/null; }

checkout() { # a clean checkout in $src, whatever the working tree looks like
	if [ -e "$src" ]; then git worktree remove --force "$src"; fi
	git worktree prune
	git worktree add --detach "$src" "$1"
}

tag() {
	local file=${1:-} refs
	[ -s "$file" ] || die "no release notes in '$file'"
	file=$(realpath "$file")
	cd "$root"
	refs=$(git ls-remote origin "refs/tags/$tag") || die "can't reach origin"
	[ -z "$refs" ] || die "$tag is already on GitHub"
	if has_tag; then die "$tag already exists here but not on GitHub. If it is left over, remove it: git tag -d $tag"; fi

	# origin/main is not fetched again here: if main has moved since the user approved the
	# release, the push fails and nothing has happened.
	checkout origin/main
	trap 'git tag -d "$tag" 2>/dev/null; git worktree remove --force "$src"; echo "release: failed, nothing was pushed" >&2' EXIT
	mkdir -p "$src/docs/releases"
	cp "$file" "$src/$notes"
	git -C "$src" add "$notes"
	if ! git -C "$src" diff --cached --quiet; then git -C "$src" commit -m "Add the release notes for $tag"; fi
	# The image gets its version from 'git describe', which only sees annotated tags.
	git -C "$src" tag -a "$tag" -m "kidglOveS $tag"
	git -C "$src" push --atomic origin HEAD:refs/heads/main "refs/tags/$tag"
	trap - EXIT
	git worktree remove --force "$src"
	echo "release: $tag is on GitHub, which now builds, tests and publishes it"
}

build() {
	cd "$root"
	has_tag || die "no tag $tag here"
	[ "$(git cat-file -t "refs/tags/$tag")" = tag ] || die "$tag is not an annotated tag"
	command -v qemu-system-aarch64 >/dev/null || die "qemu-system-aarch64 is not installed, so the image can't be tested"

	# A clean checkout and an empty output folder: Buildroot does not notice changed patches or
	# configuration in an old one. The downloads and the Buildroot source are shared with 'make'.
	rm -rf "$out" "$dist"
	checkout "$tag"

	make -C "$src" WORK="$work" OUT="$out" image
	version=$(cat "$out/target/etc/kidgloves-version")
	[ "$version" = "$tag" ] || die "the image says it is version '$version', not $tag"
	gzip -t "$out/images/$image"
	make -C "$src" WORK="$work" OUT="$out" qemu

	mkdir -p "$dist"
	cp "$out/images/$image" "$dist/$asset"
	(cd "$dist" && sha256sum "$asset" > "$asset.sha256")
	git worktree remove --force "$src"
	echo "release: $tag is built and tested, not published yet:"
	ls -lh "$dist"
}

publish() {
	local flags=()
	cd "$root"
	[ -s "$notes" ] || die "no release notes in $notes"
	(cd "$dist" && sha256sum -c "$asset.sha256") || die "no intact image in $dist; run 'build' first"
	case $tag in *-*) flags+=(--prerelease) ;; esac
	gh release create "$tag" --verify-tag --title "kidglOveS $tag" --notes-file "$notes" \
		${flags[@]+"${flags[@]}"} "$dist/$asset" "$dist/$asset.sha256"
}

case $cmd in
	tag) tag "${3:-}" ;;
	build) build ;;
	publish) publish ;;
	*) die "use 'tag', 'build' or 'publish'" ;;
esac
