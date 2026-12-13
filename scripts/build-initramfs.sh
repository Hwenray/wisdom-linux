#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Build the first-boot initramfs (pinned static BusyBox plus initramfs/).
. "$(dirname "$0")/lib/env.sh"

dl=$BUILD/downloads; apk=$dl/${BUSYBOX_URL##*/}
mkdir -p "$dl" "$BUILD/out"
[ -f "$apk" ] || curl -fsSL -o "$apk" "$BUSYBOX_URL"
echo "$BUSYBOX_SHA256 *$apk" | sha256sum -c --quiet - || die "BusyBox hash mismatch"
tar -xzf "$apk" -C "$dl" --warning=no-unknown-keyword bin/busybox.static
for f in "$WISDOM_ROOT"/initramfs/init "$WISDOM_ROOT"/initramfs/bin/*; do
	bash -n "$f" || die "syntax error in $f"
done
python3 -I "$WISDOM_ROOT/scripts/mkinitramfs.py" "$WISDOM_ROOT/initramfs" \
	"$dl/bin/busybox.static" "$BUILD/out/initramfs.cpio.gz"
