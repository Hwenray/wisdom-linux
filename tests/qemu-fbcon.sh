#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Check which way the wisdom command line turns the framebuffer console, by
# drawing on a simple-framebuffer of the SM-P205's size at its real address.
# Writes the picture to build/logs/fbcon.ppm, as seen in portrait.
. "$(dirname "$0")/../scripts/lib/env.sh"
q=$(ls "$WISDOM_TOOLCHAIN/qemu/qemu-system-aarch64.exe" 2>/dev/null || command -v qemu-system-aarch64 || true)
[ -n "$q" ] || { say "SKIP: no qemu-system-aarch64"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
t=$BUILD/qemu-fbcon; log=$BUILD/logs/qemu-fbcon.log
rm -rf "$t"; mkdir -p "$t" "$BUILD/logs"
dtc=$BUILD/linux-wisdom/scripts/dtc/dtc
dtb=$BUILD/linux-wisdom/arch/arm64/boot/dts/exynos/exynos7885-wisdom.dtb
rot=$("$dtc" -q -I dtb -O dts "$dtb" | grep -o 'fbcon=[^" ]*' | head -1)
machine=(-M virt,gic-version=2 -cpu cortex-a53 -smp 2 -m 3072)
"$q" "${machine[@]}" -machine dumpdtb="$(native "$t/virt.dtb")" -nographic >/dev/null 2>&1
{ "$dtc" -q -I dtb -O dts "$t/virt.dtb"
  cat <<'D'
/ {
	reserved-memory {
		#address-cells = <2>; #size-cells = <2>; ranges;
		fb@ec000000 { reg = <0 0xec000000 0 0x1400000>; no-map; };
	};
	chosen {
		#address-cells = <2>; #size-cells = <2>; ranges;
		framebuffer@ec000000 {
			compatible = "simple-framebuffer";
			reg = <0 0xec000000 0 9216000>;
			width = <1200>; height = <1920>; stride = <4800>;
			format = "x8r8g8b8";
		};
	};
};
D
} | "$dtc" -q -I dts -O dtb -o "$t/fb.dtb" -
{ sleep "${BOOT_WAIT:-45}"; echo "pmemsave 0xec000000 9216000 \"$(native "$t/fb.raw")\""; sleep 3; echo quit; } |
timeout 120 "$q" "${machine[@]}" -display none -no-reboot -serial file:"$(native "$log")" -monitor stdio \
	-kernel "$(native "$BUILD/out/Image-wisdom")" -dtb "$(native "$t/fb.dtb")" \
	-append "console=ttyAMA0 console=tty0 ignore_loglevel $rot" >/dev/null 2>&1 || true
python3 -I - "$(native "$t/fb.raw")" "$(native "$BUILD/logs/fbcon.ppm")" "$rot" <<'P'
import sys
d = open(sys.argv[1], "rb").read()
W, H = 1200, 1920
out = bytearray(W * H * 3)
out[0::3], out[1::3], out[2::3] = d[2::4], d[1::4], d[0::4]
open(sys.argv[2], "wb").write(b"P6 %d %d 255\n" % (W, H) + out)
lit = [i for i in range(0, len(d), 4) if max(d[i:i + 3]) > 100]
# Text starts at the top left as read: turned clockwise, that is the panel's
# top right, with its lines running down.
right = sum((i // 4) % W >= W // 2 for i in lit)
ok = sys.argv[3] == "fbcon=rotate:1" and len(lit) > 1000 and right > len(lit) * .6
print(("PASS" if ok else "FAIL") + ": fbcon: %s, %d lit pixels, %d%% in the right half" % (sys.argv[3], len(lit), 100 * right // max(1, len(lit))))
sys.exit(not ok)
P
