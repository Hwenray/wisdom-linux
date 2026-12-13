#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Build ztOS's Wi-Fi/Bluetooth modules (GPL-2.0, Galaxy M20) unmodified against
# the wisdom kernel: zrn-wlbt boots the firmware, scsc_wlan and scsc_bt use it.
. "$(dirname "$0")/lib/env.sh"
REV=9c61302
src=$WISDOM_ROOT/research/ztos/ztOS
[ "$(git -C "$src" -c safe.directory='*' rev-parse --short=7 HEAD)" = $REV ] || die "$src is not at $REV"
m=$BUILD/ext/wlbt; rm -rf "$m"; mkdir -p "$m"
git -C "$src" -c safe.directory='*' -c core.autocrlf=false archive HEAD devices/m20lte/drivers | tar -x -C "$m" --strip-components=3
printf '%s\n' '# before the kernel'"'"'s own include/scsc' 'NOSTDINC_FLAGS += -I$(src)/scsc-wlan/include' \
	'obj-m += zrn-wlbt.o scsc-wlan/ scsc-bt/' > "$m/Kbuild"
for p in "$WISDOM_ROOT"/patches/wlbt/*.patch; do [ -f "$p" ] && patch -d "$m" -p1 -s < "$p"; done
# The kernel's own SCSC driver shares option names; only these modules' count.
{
	sed -nE 's/^(CONFIG_(SCSC|SLSI)_[A-Z0-9_]+)=.*/#undef \1\n#undef \1_MODULE/p' "$BUILD/linux-wisdom/.config"
	cat "$m"/scsc-*/Kbuild | grep -oE -- '-DCONFIG_[^ ]+' | sort -u | sed -E 's/^-D//; s/\\"/"/g; /=/!s/$/=1/; s/^([^=]+)=(.*)/#undef \1\n#define \1 \2/'
} > "$m/wisdom-config.h"
sed -i -E 's/ -DCONFIG_[^ ]+//g; s/-DCONFIG_[^ ]+//g' "$m"/scsc-*/Kbuild
echo 'subdir-ccflags-y += -include $(src)/wisdom-config.h' >> "$m/Kbuild"
kmake "$BUILD/linux-wisdom" M="$m" modules >"$BUILD/logs/wlbt.log" 2>&1 ||
	{ grep -E 'error:|ERROR:|undefined' "$BUILD/logs/wlbt.log" | sort -u | head -40; die "build failed, see $BUILD/logs/wlbt.log"; }
o=$BUILD/out/wlbt; mkdir -p "$o"
for f in zrn-wlbt.ko scsc-wlan/scsc_wlan.ko scsc-bt/scsc_bt.ko; do
	llvm-strip -g "$m/$f" -o "$o/${f##*/}"; say "${f##*/}: $(stat -c %s "$o/${f##*/}") bytes"
done
