#!/bin/sh
# $1 = images directory
set -e
board=$(dirname "$0")
cp "$1/sun50i-h700-anbernic-rg35xx-pro.dtb" "$1/rg35xxpro.dtb"
# Packed, both are quicker to read from the card. The bootloader needs 0.7 s to unpack a zstd kernel and
# 0.2 s for lz4 (only with independent blocks, -BI); Linux unpacks a zstd system as fast as a gzip one.
lz4 -9 -BI -B7 -q -f "$1/Image" "$1/Image.lz4"
cp "$1/rootfs.cpio.zst" "$1/system.zst"
cp "$board/extlinux.conf" "$1/"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/root"
genimage --rootpath "$tmp/root" --tmppath "$tmp/work" --inputpath "$1" --outputpath "$1" --config "$board/genimage.cfg"
gzip -9 -n -f -k "$1/kidgloves-rg35xxpro.img"
