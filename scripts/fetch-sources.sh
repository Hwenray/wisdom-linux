#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Fetch the pinned kernel and uniLoader, and apply patches/linux to the kernel.
. "$(dirname "$0")/lib/env.sh"
export GIT_TERMINAL_PROMPT=0

fetch() { # fetch <dir> <url> <revision>
	[ -d "$1/.git" ] && { say "$1 exists, left as is"; return 0; }
	case_sensitive_dir "$1"
	git -C "$1" init -q -b pinned
	git -C "$1" config core.autocrlf false
	git -C "$1" config core.ignorecase false
	git -C "$1" config core.filemode false
	git -C "$1" config core.protectNTFS false
	git -C "$1" config user.name "Project Wisdom"
	git -C "$1" config user.email wisdom@localhost
	echo /.case-ok >> "$1/.git/info/exclude"
	git -C "$1" remote add origin "$2"
	git -C "$1" fetch -q --depth 1 origin "$3"
	git -C "$1" checkout -q -f -B wisdom FETCH_HEAD
	new=1
}

new=0; fetch "$LINUX_SRC" "$LINUX_URL" "$LINUX_REV"
if [ $new = 1 ]; then
	git -C "$LINUX_SRC" am -q "$WISDOM_ROOT"/patches/linux/*.patch
fi
fetch "$UNILOADER_SRC" "$UNILOADER_URL" "$UNILOADER_REV"
say "kernel:    $(git -C "$LINUX_SRC" log -1 --format='%h %s')"
say "uniLoader: $(git -C "$UNILOADER_SRC" log -1 --format='%h %s')"
