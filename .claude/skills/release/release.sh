#!/bin/bash
# Builds and publishes a release of kidglOveS. See SKILL.md.
#   release.sh build   vX.Y.Z               tag origin/main (locally) and build the image from that tag
#   release.sh publish vX.Y.Z notes.md      push the tag and create the GitHub release with the image
set -euo pipefail

die() { echo "release: $*" >&2; exit 1; }

cmd=${1:-} tag=${2:-}
num='(0|[1-9][0-9]*)'
id='(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)'
[[ $tag =~ ^v$num\.$num\.$num(-$id(\.$id)*)?$ ]] || die "'$tag' is not a semantic version like v1.2.3 or v1.2.3-rc.1"

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"
work=$root/build
src=$work/release/src
out=$work/release/output
dist=$work/release/$tag
image=kidgloves-rg35xxpro.img.gz

on_github() { # is the tag there already?
	local refs
	refs=$(git ls-remote origin "refs/tags/$tag") || die "can't reach origin"
	[ -n "$refs" ]
}

build() {
	git fetch --tags origin
	git fetch origin main
	if on_github; then die "$tag is already on GitHub"; fi
	if git rev-parse -q --verify "refs/tags/$tag" >/dev/null; then
		die "$tag already exists here but not on GitHub. If it is left over, remove it: git tag -d $tag"
	fi

	# A clean checkout and an empty output folder: Buildroot does not notice changed patches or
	# configuration in an old one. The downloads and the Buildroot source are shared with 'make'.
	if [ -e "$src" ]; then git worktree remove --force "$src"; fi
	git worktree prune
	rm -rf "$out" "$dist"

	# The tag comes first because the image gets its version from 'git describe', which only
	# sees annotated tags. It stays on this computer until 'publish'.
	git tag -a "$tag" -m "kidglOveS $tag" "$(git rev-parse FETCH_HEAD)"
	trap 'git tag -d "$tag"; echo "release: failed, nothing was published" >&2' EXIT
	git worktree add --detach "$src" "$tag"

	make -C "$src" WORK="$work" OUT="$out" image
	version=$(cat "$out/target/etc/kidgloves-version")
	[ "$version" = "$tag" ] || die "the image says it is version '$version', not $tag"
	gzip -t "$out/images/$image"

	if command -v qemu-system-aarch64 >/dev/null; then
		make -C "$src" WORK="$work" OUT="$out" qemu
	else
		echo "release: WARNING: qemu-system-aarch64 is not installed, so the image was NOT tested" >&2
	fi

	mkdir -p "$dist"
	cp "$out/images/$image" "$dist/"
	(cd "$dist" && sha256sum "$image" > "$image.sha256")
	trap - EXIT
	git worktree remove --force "$src"
	echo "release: $tag is built, not published yet:"
	ls -lh "$dist"
}

publish() {
	local notes=${1:-} flags=()
	[ -s "$notes" ] || die "no release notes in '$notes'"
	git rev-parse -q --verify "refs/tags/$tag" >/dev/null || die "no tag $tag here; run 'build' first"
	(cd "$dist" && sha256sum -c "$image.sha256") || die "no intact image in $dist; run 'build' first"
	case $tag in *-*) flags+=(--prerelease) ;; esac

	# Pushing a tag that is there already does nothing, so this can be run again if the next step fails.
	git push origin "refs/tags/$tag"
	gh release create "$tag" --verify-tag --title "kidglOveS $tag" --notes-file "$notes" \
		${flags[@]+"${flags[@]}"} "$dist/$image" "$dist/$image.sha256"
}

case $cmd in
	build) build ;;
	publish) publish "${3:-}" ;;
	*) die "use 'build' or 'publish'" ;;
esac
