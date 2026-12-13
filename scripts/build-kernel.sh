#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Build Image and one DTB.  usage: build-kernel.sh [wisdom|t510] [make targets]
. "$(dirname "$0")/lib/env.sh"

flavour=${1:-wisdom}; shift || true
obj=$BUILD/linux-$flavour
case_sensitive_dir "$BUILD"
mkdir -p "$obj" "$BUILD/out" "$BUILD/logs"

case $flavour in
t510)	cfg=$WISDOM_ROOT/configs/reference-t510.config; ;;
wisdom)	cfg=$WISDOM_ROOT/configs/wisdom_defconfig; ;;
*)	die "unknown flavour $flavour" ;;
esac

if ! cmp -s "$cfg" "$obj/.config.in"; then
	cp "$cfg" "$obj/.config"
	cp "$cfg" "$obj/.config.in"
fi
if [ "$flavour" = wisdom ]; then
	initramfs=$BUILD/out/initramfs.cpio.gz
	bash "$WISDOM_ROOT/scripts/build-initramfs.sh"
	"$LINUX_SRC/scripts/config" --file "$obj/.config" \
		--set-str INITRAMFS_SOURCE "$initramfs"
fi
# Always: a changed tool version can reveal new symbols and kconfig would stop
# to ask about them.
kmake "$obj" olddefconfig >"$BUILD/logs/config-$flavour.log" 2>&1 ||
	die "olddefconfig failed, see $BUILD/logs/config-$flavour.log"
# kconfig drops symbols with unmet dependencies without a word.
missing=$(grep -E '^CONFIG_[A-Za-z0-9_]+=' "$cfg" | grep -vxFf "$obj/.config" || true)
if [ -n "$missing" ]; then
	printf '%s\n' "$missing" >&2
	[ "$flavour" = wisdom ] && die "the options above did not survive olddefconfig"
fi
[ $# -gt 0 ] || set -- Image dtbs $([ "$flavour" = wisdom ] && echo modules)
log=$BUILD/logs/linux-$flavour.log
say "building $flavour: $* (log: $log)"
if ! kmake "$obj" "$@" >"$log" 2>&1 </dev/null; then
	grep -nE 'error|Error|\*\*\*' "$log" | head -40 >&2
	die "kernel build failed, see $log"
fi
grep -E 'warning: ' "$log" | grep -v 'Wchar-subscripts' | sort | uniq -c | head -40 || true
[ -f "$obj/arch/arm64/boot/Image" ] && cp "$obj/arch/arm64/boot/Image" "$BUILD/out/Image-$flavour"
say done
