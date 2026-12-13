#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Check the switch from the initramfs to a system on a card: a disk with a
# small stand-in root must be started, a missing one must leave the shell.
. "$(dirname "$0")/../scripts/lib/env.sh"
q=$(ls "$WISDOM_TOOLCHAIN/qemu/qemu-system-aarch64.exe" 2>/dev/null || command -v qemu-system-aarch64 || true)
[ -n "$q" ] || { say "SKIP: no qemu-system-aarch64"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
w=$BUILD/rootfs-test; rm -rf "$w"; mkdir -p "$w"; cd "$w"
dd if=/dev/zero of=disk.img bs=1M count=32 2>/dev/null
# run <name> <extra cmdline> <file with commands, typed slowly after 45 s>
run() {
	{ sleep 45; while IFS= read -r l; do printf '%s\n' "$l"; sleep 2; done < "$3"; sleep 10; } |
	timeout 120 "$q" -M virt,gic-version=2 -cpu cortex-a53 -smp 4 -m 1024 -nographic -no-reboot \
		-drive file=disk.img,format=raw,if=none,id=d -device virtio-blk-device,drive=d \
		-kernel "$(native "$BUILD/out/Image-wisdom")" -append "console=ttyAMA0 ignore_loglevel $2" > "$1.log" 2>&1 || true
}
cat > make.txt <<'M'
shell
mkfs.vfat /dev/vda
mkdir /r; mount -t vfat /dev/vda /r
cd /r; mkdir dev proc sys run sbin bin
cp /bin/busybox bin/sh
echo '#!/bin/sh' > sbin/init
echo 'echo second-root pid $$. >/dev/kmsg' >> sbin/init
echo 'while :; do read x; done' >> sbin/init
cd /; umount /r; sync; echo made-$((40 + 2))
poweroff -f
M
run empty wisdom.root=/dev/vda make.txt
run full wisdom.root=/dev/vda /dev/null
fail=0
check() { if grep -qaE "$2" "$1.log"; then echo "PASS: rootfs: $3"; else echo "FAIL: rootfs: $3"; fail=1; fi; }
check empty 'cannot mount /dev/vda; staying' "blank disk keeps the shell"
check empty 'made-42' "shell works after the failed attempt"
check full 'starting the system on /dev/vda' "stand-in system found"
check full 'second-root pid 1\.' "stand-in system runs as PID 1"
grep -qa 'Kernel panic' ./*.log && { echo "FAIL: rootfs: panic"; fail=1; }
exit $fail
