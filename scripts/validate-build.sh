#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Run every offline check.  Never talks to the tablet.
. "$(dirname "$0")/lib/env.sh"
rc=0
if [ -f "$WISDOM_ROOT/sha256-manifest.txt" ]; then
	(cd "$WISDOM_ROOT" && sed -n '/  dump\//{s/  [0-9]*$//;p}' sha256-manifest.txt | sha256sum -c --quiet -) &&
		say "dumps unchanged" || rc=1
else
	say "no sha256-manifest.txt (device dumps are not distributed); dump check skipped"
fi
for b in wisdom wisdom-sd; do
	[ -f "$BUILD/out/boot-$b-UNVALIDATED.img" ] || continue
	say "artifacts: $b"
	python3 -I "$WISDOM_ROOT/tests/check_artifacts.py" $b || rc=1
done
say "QEMU virt boot"
bash "$WISDOM_ROOT/tests/qemu-boot.sh" || rc=1
bash "$WISDOM_ROOT/tests/qemu-chain.sh" || rc=1
bash "$WISDOM_ROOT/tests/qemu-ramoops.sh" || rc=1
bash "$WISDOM_ROOT/tests/qemu-fbcon.sh" || rc=1
bash "$WISDOM_ROOT/tests/qemu-rootfs.sh" || rc=1
(cd "$BUILD/out" && rm -f SHA256SUMS && find . -type f -printf "%P\0" | sort -z | xargs -0 sha256sum -- > ../SHA256SUMS && mv ../SHA256SUMS .)
[ $rc = 0 ] && say "all offline checks passed; hardware boot remains unvalidated" || say "FAILED"
exit $rc
