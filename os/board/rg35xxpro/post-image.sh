#!/bin/sh
# $1 = images directory
set -e
board=$(dirname "$0")
cp "$1/sun50i-h700-anbernic-rg35xx-pro.dtb" "$1/rg35xxpro.dtb"
cp "$1/rootfs.cpio.gz" "$1/system.gz"
cp "$board/extlinux.conf" "$1/"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/root"
genimage --rootpath "$tmp/root" --tmppath "$tmp/work" --inputpath "$1" --outputpath "$1" --config "$board/genimage.cfg"
gzip -9 -n -f -k "$1/kidgloves-rg35xxpro.img"
