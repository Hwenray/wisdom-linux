#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Build overlays/*.dtso and the modules of modules/ against the wisdom kernel,
# and check every overlay against the device tree that is booted.
. "$(dirname "$0")/lib/env.sh"
k=$BUILD/linux-wisdom; l=$LINUX_SRC; o=$BUILD/out/overlays; mkdir -p "$o"
base=$k/arch/arm64/boot/dts/exynos/exynos7885-wisdom-sd.dtb
for f in "$WISDOM_ROOT"/overlays/*.dtso; do
	n=$(basename "$f" .dtso)
	clang -E -nostdinc -undef -D__DTS__ -x assembler-with-cpp -I "$l/include" \
		-I "$l/scripts/dtc/include-prefixes" -I "$l/arch/arm64/boot/dts/exynos" "$f" |
		"$k/scripts/dtc/dtc" -@ -I dts -O dtb -o "$o/$n.dtbo" - || die "$n: dtc failed"
	"$k/scripts/dtc/fdtoverlay" -i "$base" -o /dev/null "$o/$n.dtbo" || die "$n: does not apply"
	say "$n.dtbo: $(stat -c %s "$o/$n.dtbo") bytes"
done
for n in wisdom-overlay wisdom-pen wisdom-sound wisdom-battery wisdom-light wisdom-dvfs wisdom-charger; do
	m=$BUILD/ext/$n; rm -rf "$m"; mkdir -p "$m"; cp "$WISDOM_ROOT/modules/$n"/* "$m/"
	kmake "$k" M="$m" modules >"$BUILD/logs/ext-$n.log" 2>&1 || { tail -20 "$BUILD/logs/ext-$n.log"; die "$n: build failed"; }
	llvm-strip -g "$m"/*.ko && cp "$m"/*.ko "$BUILD/out/"
	say "$n: $(cd "$m" && echo *.ko)"
done
