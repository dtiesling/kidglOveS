#!/bin/bash
# Releases kidglOveS. See SKILL.md.
#   release.sh tag     vX.Y.Z notes.md      commit the notes to main, if they aren't there, and tag main on GitHub
# .github/workflows/tag.yml runs it. The tag gets .github/workflows/release.yml going, which runs the other two:
#   release.sh build   vX.Y.Z BOARD         build the image for rg35xxpro or r36s from the tag and test it in QEMU
#   release.sh publish vX.Y.Z               create the GitHub release with the images and the updaters
# The workflow also asks for
#   release.sh key     vX.Y.Z BOARD         print a name for all the tag's image is made of, except the launcher
set -euo pipefail

die() { echo "release: $*" >&2; exit 1; }

cmd=${1:-} tag=${2:-}
num='(0|[1-9][0-9]*)'
id='(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)'
[[ $tag =~ ^v$num\.$num\.$num(-$id(\.$id)*)?$ ]] || die "'$tag' is not a semantic version like v1.2.3 or v1.2.3-rc.1"

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
work=$root/build
src=$work/release/src
dist=$work/release/$tag
boards=(rg35xxpro r36s)
notes=docs/releases/$tag.md

use_board() {
	board=$1
	[[ " ${boards[*]} " == *" $board "* ]] || die "'$board' is not one of: ${boards[*]}"
	out=$work/release/output-$board
	image=kidgloves-$board.img.gz                  # as the build calls it
	asset=kidgloves-$board-$tag.img.gz             # as people download it
}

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

# Everything that goes into the image, except the launcher and the version
key() { echo "$board-$(git -C "$root" ls-tree "$tag" -- os Makefile .claude/skills/release/release.sh | sha256sum | cut -d' ' -f1)"; }

# Leaves what the next build needs to put only a new launcher in: the installed packages, the marks that say
# they are done, and the part of the kernel source that tells its version.
slim() {
	local dir
	rm -rf "${out:?}/host" "${out:?}/target" "${out:?}/images/${image%.gz}"
	for dir in "$out"/build/*/; do
		case $dir in
			*/build/linux-[0-9]*)
				find "$dir" -mindepth 1 -maxdepth 1 -type d ! -name arch ! -name include ! -name scripts -exec rm -rf {} +
				find "$dir" -type f \( -name '*.[oa]' -o -name '*vmlinux*' \) -delete ;;
			*) find "$dir" -mindepth 1 -maxdepth 1 ! -name '.*' -exec rm -rf {} + ;;
		esac
	done
}

build() {
	local key
	cd "$root"
	has_tag || die "no tag $tag here"
	[ "$(git cat-file -t "refs/tags/$tag")" = tag ] || die "$tag is not an annotated tag"
	command -v qemu-system-aarch64 >/dev/null || die "qemu-system-aarch64 is not installed, so the image can't be tested"

	# A clean checkout and an empty output folder: Buildroot does not notice changed patches or
	# configuration in an old one. The downloads, the Buildroot source and ccache are shared with 'make'.
	# Only if nothing but the launcher can differ from the last build that passed, the rest of that is kept.
	rm -f "$dist/$asset" "$dist/$asset.sha256"
	checkout "$tag"
	key=$(key)
	if [ "$(cat "$out/made-from" 2>/dev/null)" = "$key" ]; then
		echo "release: only the launcher has to be built"
		rm -rf "$out/made-from" "$out/target" "$out/per-package/kidgloves" "$out"/build/kidgloves-*
		# These are the same as last time, but newer files would have the kernel and U-Boot built again.
		find "$src/os" -name '*.config' -exec touch -d 2000-01-01 {} +
	else
		rm -rf "$out"
	fi

	make -C "$src" WORK="$work" OUT="$out" BOARD="$board" image
	version=$(cat "$out/target/etc/kidgloves-version")
	[ "$version" = "$tag" ] || die "the image says it is version '$version', not $tag"
	gzip -t "$out/images/$image"
	make -C "$src" WORK="$work" OUT="$out" BOARD="$board" qemu

	mkdir -p "$dist"
	cp "$out/images/$image" "$dist/$asset"
	(cd "$dist" && sha256sum "$asset" > "$asset.sha256")
	git worktree remove --force "$src"
	slim
	echo "$key" > "$out/made-from"
	echo "release: $tag for $board is built and tested, not published yet:"
	ls -lh "$dist"
}

publish() {
	local flags=() files=() b
	cd "$root"
	[ -s "$notes" ] || die "no release notes in $notes"
	for b in "${boards[@]}"; do
		use_board "$b"
		(cd "$dist" && sha256sum -c "$asset.sha256") || die "no intact image for $b in $dist; run 'build' first"
		files+=("$dist/$asset" "$dist/$asset.sha256")
	done
	for b in "kidgloves-updater-mac-$tag.zip" "kidgloves-updater-windows-$tag.exe"; do
		[ -s "$dist/$b" ] || die "no $b in $dist"
		files+=("$dist/$b")
	done
	files+=(tools/updater/update_card.py)
	case $tag in *-*) flags+=(--prerelease) ;; esac
	gh release create "$tag" --verify-tag --title "kidglOveS $tag" --notes-file "$notes" \
		${flags[@]+"${flags[@]}"} "${files[@]}"
}

case $cmd in
	tag) tag "${3:-}" ;;
	build) use_board "${3:-}"; build ;;
	key) use_board "${3:-}"; has_tag || die "no tag $tag here"; key ;;
	publish) publish ;;
	*) die "use 'tag', 'build' or 'publish'" ;;
esac
