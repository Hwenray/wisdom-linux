#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Failed boots must reset by themselves, ask for recovery and leave a log that
# the stock 4.4 kernel can read. Uses the SM-P205's ramoops zone, and plain RAM
# in place of the PMU register that selects the boot mode.
. "$(dirname "$0")/../scripts/lib/env.sh"
q=$(ls "$WISDOM_TOOLCHAIN/qemu/qemu-system-aarch64.exe" 2>/dev/null || command -v qemu-system-aarch64 || true)
[ -n "$q" ] || { say "SKIP: no qemu-system-aarch64"; exit 0; }
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
w=$BUILD/ramoops-test; rm -rf "$w"; mkdir -p "$w"; cd "$w"
m=(-M virt,gic-version=2 -cpu cortex-a53 -smp 8 -m 3072)
"$q" "${m[@]}" -machine dumpdtb=virt.dtb -nographic >/dev/null 2>&1
dtc=$BUILD/linux-wisdom/scripts/dtc/dtc
"$dtc" -q -I dtb -O dts virt.dtb | sed '/^\tchosen {/i\
	reserved-memory { #address-cells = <2>; #size-cells = <2>; ranges;\
		ramoops@91500000 { compatible = "ramoops"; reg = <0 0x91500000 0 0x8000>;\
			record-size = <0x4000>; console-size = <0x4000>; no-map; };\
		pmu@91600000 { reg = <0 0x91600000 0 0x1000>; no-map; }; };\
	pmu@91600000 { compatible = "syscon", "simple-mfd"; reg = <0 0x91600000 0 0x1000>;\
		reboot-mode { compatible = "syscon-reboot-mode"; offset = <0x80c>;\
			mode-normal = <0x12345674>; mode-unexpected = <0x12345674>; }; };' |
	"$dtc" -q -I dts -O dtb -o test.dtb -
# run <name> <extra cmdline> <input after 40 s>.  The VM pauses at its reset, so
# that the dump is the memory the next boot finds.
run() {
	{ sleep 40; printf "$3"; sleep 45; printf '\001c'; sleep 1
	  printf 'info status\npmemsave 0x91500000 0x8000 %s.bin\npmemsave 0x9160080c 4 %s.mode\n' "$1" "$1"
	  sleep 3; printf 'quit\n'; } |
	timeout 120 "$q" "${m[@]}" -nographic -action reboot=shutdown,shutdown=pause \
		-kernel "$(native "$BUILD/out/Image-wisdom")" -dtb test.dtb \
		-append "console=ttyAMA0 ignore_loglevel $2" > "$1.log" 2>&1 || true
}
run deadman wisdom.deadman=50 ''
run panic '' 'shell\necho c > /proc/sysrq-trigger\n'
python3 -I - <<'P'
import struct,sys
bad=0
def check(ok,msg):
    global bad; bad+=not ok; print("PASS:" if ok else "FAIL:",msg)
for name,want in (("deadman",b"no shell opened; rebooting to recovery"),("panic",b"Kernel panic - not syncing: sysrq triggered crash")):
    z=open(name+".bin","rb").read(); log=open(name+".log","rb").read()
    check(b"paused (shutdown)" in log, name+": system reset by itself")
    check(open(name+".mode","rb").read()==struct.pack("<I",0x12345674), name+": boot mode set to recovery")
    sig,start,size=struct.unpack("<3I",z[0x4000:0x400c]); data=z[0x400c:0x8000]
    check(sig==0x43474244 and size<=len(data) and start<=size, name+": console header where the stock kernel has pmsg")
    text=data[:size] if size<len(data) else data[start:]+data[:start]
    check(want in text, name+": reason is in the retained console")
    if name=="panic":
        check(struct.unpack("<I",z[:4])[0]==0x43474244 and b"Panic#" in z[:0x4000] and want in z[:0x4000], "panic: dmesg record at the stock dmesg offset")
sys.exit(bad!=0)
P
