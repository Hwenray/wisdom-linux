#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Build the SM-P205 device trees and check them against the bindings.
. "$(dirname "$0")/lib/env.sh"

boards="exynos7885-wisdom exynos7885-wisdom-sd"
bash "$WISDOM_ROOT/scripts/build-kernel.sh" wisdom $(printf 'exynos/%s.dtb ' $boards)

v=$(ls "$WISDOM_TOOLCHAIN"/dtvenv/{Scripts/dt-validate.exe,bin/dt-validate} 2>/dev/null | head -1 || true)
[ -n "$v" ] || { say "dtschema not installed, binding checks skipped"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -w "$1"; else echo "$1"; fi; }
export PYTHONPATH PYTHONUTF8=1
PYTHONPATH=$(native "$WISDOM_ROOT/scripts/lib/pyfdt")
schema=$BUILD/processed-schema.json
bindings=$LINUX_SRC/Documentation/devicetree/bindings
if [ ! -f "$schema" ] || [ -n "$(find "$bindings" -name '*.yaml' -newer "$schema" -print -quit)" ]; then
	say "processing binding schemas"
	(cd "$bindings" && "${v/dt-validate/dt-mk-schema}" -j -o "$(native "$schema")" .)
fi
for b in $boards; do
	log=$BUILD/logs/dt-validate-$b.log
	"$v" -s "$(native "$schema")" \
		"$(native "$BUILD/linux-wisdom/arch/arm64/boot/dts/exynos/$b.dtb")" >"$log" 2>&1 || true
	say "$b: $(grep -c 'from schema' "$log" || true) binding finding(s), see $log"
	grep -v 'from schema' "$log" | sed 's/^.*\.dtb: //' | cut -c1-160 | head -20 || true
done
