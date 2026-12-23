# SPDX-License-Identifier: GPL-2.0-only
# Shared environment for the Project Wisdom build scripts. Source, do not run.
#
# On Windows the scripts re-execute themselves inside a portable, user-mode
# Cygwin (no administrator rights, no WSL). On Linux the native tools are used.

set -euo pipefail

WISDOM_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)
WISDOM_HOST=$(uname -s)

case $WISDOM_HOST in
MINGW*|MSYS*)
	: "${WISDOM_TOOLCHAIN:=$HOME/wisdom-toolchain}"
	cygbash=$WISDOM_TOOLCHAIN/cygwin/bin/bash.exe
	if [ ! -x "$cygbash" ]; then
		echo "error: $cygbash not found; see docs/BUILD.md" >&2
		exit 1
	fi
	self=$(cygpath -m "$(cd "$(dirname "$0")" && pwd -P)/$(basename "$0")")
	export WISDOM_TOOLCHAIN_WIN
	WISDOM_TOOLCHAIN_WIN=$(cygpath -m "$WISDOM_TOOLCHAIN")
	# Git Bash exports its own PATH/TMP; start the Cygwin shell clean.
	exec env -u TMP -u TEMP -u SHELL -u MAKEFLAGS \
		"$cygbash" --noprofile --norc "$self" "$@"
	;;
CYGWIN*)
	export PATH=/usr/bin:/bin:/usr/sbin HOME=/home/wisdom TMPDIR=/tmp
	mkdir -p "$HOME"
	if [ -n "${WISDOM_TOOLCHAIN_WIN:-}" ]; then
		WISDOM_TOOLCHAIN=$(cygpath -u "$WISDOM_TOOLCHAIN_WIN")
	else
		WISDOM_TOOLCHAIN=$(cygpath -u "$(cygpath -m /)/..")
	fi
	WISDOM_ROOT=$(cd "$WISDOM_ROOT" && pwd -P)
	;;
*)
	: "${WISDOM_TOOLCHAIN:=$HOME/wisdom-toolchain}"
	;;
esac

export LC_ALL=C WISDOM_ROOT WISDOM_HOST WISDOM_TOOLCHAIN

LINUX_SRC=${LINUX_SRC:-$WISDOM_ROOT/upstream/linux}
UNILOADER_SRC=${UNILOADER_SRC:-$WISDOM_ROOT/upstream/uniloader}
BUILD=${BUILD:-$WISDOM_ROOT/build}
JOBS=${JOBS:-$(nproc)}

# Pinned revisions. Change them only together with docs/UPSTREAM-STATUS.md.
LINUX_URL=https://github.com/MachuraHarry/linux-exynos7885
LINUX_REV=57b3b26809588cbf791cb6a1cd8d3db70b2c1fd7
UNILOADER_URL=https://github.com/ivoszbg/uniLoader
UNILOADER_REV=b562da46f625979f91ef2cd30242d90721d0d185
BUSYBOX_URL=https://dl-cdn.alpinelinux.org/alpine/v3.25/main/aarch64/busybox-static-1.38.0-r13.apk
BUSYBOX_SHA256=7b67f19e3bda637873475a1e7073c6f5e380ec34e12065865c58b9e308afdbcb

# Reproducible output: no user or host name ends up in the images.
export KBUILD_BUILD_USER=wisdom KBUILD_BUILD_HOST=wisdom
export KBUILD_BUILD_TIMESTAMP=${KBUILD_BUILD_TIMESTAMP:-"2026-12-13 00:00:00 UTC"}

say() { printf '== %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

# NTFS needs per-directory case sensitivity (xt_DSCP.c / xt_dscp.c).
case_sensitive_dir() {
	mkdir -p "$1"
	[ "${WISDOM_HOST#CYGWIN}" = "$WISDOM_HOST" ] && return 0
	[ -e "$1/.case-ok" ] && return 0
	"$(cygpath -u "$SYSTEMROOT")/System32/fsutil.exe" file setCaseSensitiveInfo \
		"$(cygpath -w "$1")" enable >/dev/null || die "cannot enable case sensitivity on $1"
	: > "$1/.case-ok"
}

kmake() { # kmake <objdir> <targets...>
	local o=$1 host=(); shift
	case $WISDOM_HOST in
	CYGWIN*) host=(HOSTCC="bash $WISDOM_ROOT/scripts/lib/cygwin-hostcc.sh"
		  LD="$WISDOM_ROOT/scripts/lib/cygwin-ld.sh") ;;
	esac
	make -C "$LINUX_SRC" O="$o" ARCH=arm64 LLVM=1 -j"$JOBS" "${host[@]}" "$@"
}
