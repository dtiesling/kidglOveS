#!/bin/sh
# $1 = images directory
set -e
board=$(dirname "$0")
cp "$1/rootfs.cpio.zst" "$1/system.zst"
cp "$board/boot.ini" "$board/screen.txt" "$1/"
mkdir -p "$1/screens"
for dtb in "$1"/rk3326-kidgloves-r36s-screen?.dtb; do cp "$dtb" "$1/screens/${dtb##*-}"; done
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/root"
genimage --rootpath "$tmp/root" --tmppath "$tmp/work" --inputpath "$1" --outputpath "$1" --config "$board/genimage.cfg"
gzip -9 -n -f -k "$1/kidgloves-r36s.img"
