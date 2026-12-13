#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Boot the wisdom Image, with its built-in initramfs, on QEMU's "virt" machine.
#
# This checks the kernel configuration, the initramfs and the shell. It says
# nothing about Exynos drivers or the SM-P205 device tree.
. "$(dirname "$0")/../scripts/lib/env.sh"
q=$(ls "$WISDOM_TOOLCHAIN/qemu/qemu-system-aarch64.exe" 2>/dev/null || command -v qemu-system-aarch64 || true)
[ -n "$q" ] || { say "SKIP: no qemu-system-aarch64"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
log=$BUILD/logs/qemu-boot.log
mkdir -p "$BUILD/logs"

# Commands typed into the shell; the arithmetic keeps the echo of the command
# itself from matching the expected answer.
{ sleep "${BOOT_WAIT:-45}"
  printf 'shell\n'; sleep 1; printf 'echo shell-$((40 + 2))-ok\n'; sleep 2
  printf 'uname -a; cat /proc/cmdline; ls /dev | wc -l\n'; sleep 3
  printf 'poweroff -f\n'; sleep 5; } |
timeout 150 "$q" -M virt,gic-version=2 -cpu cortex-a53 -smp 8 -m 1024 -nographic -no-reboot \
	-kernel "$(native "$BUILD/out/Image-wisdom")" \
	-append "console=ttyAMA0 ignore_loglevel" >"$log" 2>&1 || true
fail=0
for want in "Linux version" "Brought up 1 node, 8 CPUs" "wisdom-init: userspace reached" "shell-42-ok"; do
	if grep -qa "$want" "$log"; then echo "PASS: $want"; else echo "FAIL: $want"; fail=1; fi
done
if grep -qaE 'Kernel panic|Unable to handle|BUG:|WARNING:' "$log"; then echo "FAIL: kernel reported a fault"; fail=1; fi
exit $fail
