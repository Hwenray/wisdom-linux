#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Run the uniLoader -> kernel hand-over on QEMU at the SM-P205's addresses.
#
# QEMU "virt" has RAM at 0x40000000, so with 3 GiB the real load address
# (0x80080000) and all uniLoader targets exist. uniLoader is built with its own
# "virt" board, because the gta3xl board writes to an Exynos display register.
. "$(dirname "$0")/../scripts/lib/env.sh"
q=$(ls "$WISDOM_TOOLCHAIN/qemu/qemu-system-aarch64.exe" 2>/dev/null || command -v qemu-system-aarch64 || true)
[ -n "$q" ] || { say "SKIP: no qemu-system-aarch64"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
obj=$BUILD/uniloader-virt; log=$BUILD/logs/qemu-chain.log
machine=(-M virt,gic-version=2 -cpu cortex-a53 -smp 8 -m 3072)
rm -rf "$obj"; mkdir -p "$obj"
git -C "$UNILOADER_SRC" archive "$UNILOADER_REV" | tar -xf - -C "$obj"
mkdir -p "$obj/blob"
"$q" "${machine[@]}" -machine dumpdtb="$(native "$obj/virt.dtb")" -nographic >/dev/null 2>&1
# Drop the padding QEMU adds and name the console for the kernel.
dtc=$BUILD/linux-wisdom/scripts/dtc/dtc
"$dtc" -q -I dtb -O dts "$obj/virt.dtb" |
	sed '/^\tchosen {/a\		bootargs = "console=ttyAMA0 ignore_loglevel";' |
	"$dtc" -q -I dts -O dtb -o "$obj/blob/dtb" -
cp "$BUILD/out/Image-wisdom" "$obj/blob/Image"
cp "$BUILD/uniloader-wisdom/blob/ramdisk" "$obj/blob/ramdisk"
# Same addresses and options as the tablet, other board.
{ grep -vE 'EXYNOS|SAMSUNG' "$WISDOM_ROOT/configs/uniloader-wisdom_defconfig"
  grep -vE 'TEXT_BASE|PAYLOAD_ENTRY|RAMDISK_ENTRY|POSITION|HEADER_IMG|GZIP' "$obj/configs/virt_defconfig"
} > "$obj/configs/chain_defconfig"
host=()
case $WISDOM_HOST in
CYGWIN*) host=(HOSTCC="bash $WISDOM_ROOT/scripts/lib/cygwin-hostcc.sh"
	       LD="$WISDOM_ROOT/scripts/lib/cygwin-ld.sh") ;;
esac
um() { make -C "$obj" ARCH=aarch64 LLVM=1 "${host[@]}" "$@"; }
{ um chain_defconfig && um arch/aarch64/linker.lds && um; } >"$BUILD/logs/uniloader-virt.log" 2>&1 </dev/null ||
	die "uniLoader build failed, see $BUILD/logs/uniloader-virt.log"

{ sleep "${BOOT_WAIT:-45}"; printf 'shell\n'; sleep 1; printf 'echo shell-$((40 + 2))-ok\n'; sleep 3; printf 'poweroff -f\n'; sleep 5; } |
timeout 150 "$q" "${machine[@]}" -nographic -no-reboot \
	-device loader,file="$(native "$obj/uniLoader")",addr=0x80080000,cpu-num=0,force-raw=on >"$log" 2>&1 || true
fail=0
for want in "welcome to uniLoader" "Booting kernel" "Linux version" "Brought up 1 node, 8 CPUs" "userspace reached" "shell-42-ok"; do
	if grep -qa "$want" "$log"; then echo "PASS: chain: $want"; else echo "FAIL: chain: $want"; fail=1; fi
done
exit $fail
