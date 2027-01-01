#!/bin/sh
# $1 = target directory. Everything here ends up in memory, so keep it small.
set -e
rm -rf "$1"/etc/init.d "$1"/usr/lib/udev "$1"/usr/share/bash-completion "$1"/etc/network
rm -f "$1"/usr/lib/libstdc++.so*-gdb.py
git -C "$BR2_EXTERNAL_KIDGLOVES_PATH" describe --always --dirty 2>/dev/null > "$1/etc/kidgloves-version" \
	|| echo unknown > "$1/etc/kidgloves-version"
