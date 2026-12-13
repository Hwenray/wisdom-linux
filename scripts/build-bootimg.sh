#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Assemble uniLoader + Image (with its initramfs) + DTB into an Android boot image.
# usage: build-bootimg.sh [wisdom|wisdom-sd]
#
# Building does not prove that the image is right for your tablet: read
# docs/FIRST-BOOT.md before anything is written. This script never talks to a
# device.
. "$(dirname "$0")/lib/env.sh"

board=${1:-wisdom}
out=$BUILD/out
obj=$BUILD/uniloader-$board
cfg=$WISDOM_ROOT/configs/uniloader-wisdom_defconfig
image=$out/Image-wisdom
dtb=$BUILD/linux-wisdom/arch/arm64/boot/dts/exynos/exynos7885-$board.dtb
for f in "$image" "$dtb"; do [ -f "$f" ] || die "missing $f"; done

# uniLoader's O= builds are broken, so build in a throw-away copy of its sources.
rm -rf "$obj"; mkdir -p "$obj"
git -C "$UNILOADER_SRC" archive "$UNILOADER_REV" | tar -xf - -C "$obj"
mkdir -p "$obj/blob"
cp "$cfg" "$obj/configs/wisdom_defconfig"
cp "$image" "$obj/blob/Image"
cp "$dtb" "$obj/blob/dtb"
# The initramfs is linked into the kernel. uniLoader still wants a ramdisk and
# announces it in the DTB, so give it a valid archive with no files.
printf '070701%088d0000000B00000000TRAILER!!!\0\0\0\0' 0 > "$obj/blob/ramdisk"

host=()
case $WISDOM_HOST in
CYGWIN*) host=(HOSTCC="bash $WISDOM_ROOT/scripts/lib/cygwin-hostcc.sh"
	       LD="$WISDOM_ROOT/scripts/lib/cygwin-ld.sh") ;;
esac
um() { make -C "$obj" ARCH=aarch64 LLVM=1 "${host[@]}" "$@"; }
log=$BUILD/logs/uniloader-$board.log
# The linker script races with the link when built in parallel.
{
	um wisdom_defconfig && um arch/aarch64/linker.lds && um
} >"$log" 2>&1 </dev/null || { tail -20 "$log" >&2; die "uniLoader build failed, see $log"; }

python3 -I "$WISDOM_ROOT/scripts/bootimg.py" "$obj/uniLoader" \
	"$out/boot-$board-UNVALIDATED.img"
