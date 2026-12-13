#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# device-collect.sh — read-only hardware audit for Samsung SM-P205 (wisdom), Exynos 7904
# Usage (on device): su -c 'sh /data/local/tmp/wisdom-audit/device-collect.sh'
# Writes one bundle: /data/local/tmp/wisdom-audit/collect.txt
# Only reads files. Never writes sysfs, never touches /dev/mem.

OUT=/data/local/tmp/wisdom-audit/collect.txt
mkdir -p /data/local/tmp/wisdom-audit
: > "$OUT"

say() { echo "" >> "$OUT"; echo "===== $1 =====" >> "$OUT"; }
run() { echo "\$ $1" >> "$OUT"; timeout 10 sh -c "$1" >> "$OUT" 2>&1; }
lsdir() { echo "\$ ls $1" >> "$OUT"; timeout 10 ls -1 "$1" >> "$OUT" 2>&1; }

say "IDENTITY"
run "date"
run "uname -a"
run "getprop"

say "CMDLINE"
run "cat /proc/cmdline"

say "CPUINFO"
run "cat /proc/cpuinfo"

say "CPU SYSFS"
lsdir /sys/devices/system/cpu
for c in /sys/devices/system/cpu/cpu[0-9]*; do
  echo "-- $c" >> "$OUT"
  for f in regs topology/core_id topology/cluster_id topology/physical_package_id topology/core_siblings topology/thread_siblings cpu_capacity of_node/compatible of_node/reg; do
    [ -e "$c/$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 cat "$c/$f" >> "$OUT" 2>&1; }
  done
done
run "cat /sys/devices/system/cpu/possible"
run "cat /sys/devices/system/cpu/present"
run "cat /sys/devices/system/cpu/online"
run "cat /sys/devices/system/cpu/isolated"

say "CPUIDLE"
lsdir /sys/devices/system/cpu/cpuidle
for d in /sys/devices/system/cpu/cpu0/cpuidle/state*; do
  [ -d "$d" ] || continue
  echo "-- $d" >> "$OUT"
  for f in name desc latency residency time usage disable; do
    [ -e "$d/$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 cat "$d/$f" >> "$OUT" 2>&1; }
  done
done

say "CPUFREQ"
lsdir /sys/devices/system/cpu/cpufreq
for d in /sys/devices/system/cpu/cpufreq/policy*; do
  [ -d "$d" ] || continue
  echo "-- $d" >> "$OUT"
  for f in affected_cpus related_cpus scaling_driver scaling_governor scaling_available_governors scaling_available_frequencies scaling_cur_freq scaling_min_freq scaling_max_freq cpuinfo_cur_freq cpuinfo_min_freq cpuinfo_max_freq cpuinfo_transition_latency stats/time_in_state; do
    [ -e "$d/$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 cat "$d/$f" >> "$OUT" 2>&1; }
  done
done

say "CPUFREQ MISC"
for f in /sys/devices/system/cpu/cpufreq/*; do
  [ -f "$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 cat "$f" >> "$OUT" 2>&1; }
done

say "MEMINFO"
run "cat /proc/meminfo"
run "cat /proc/vmallocinfo | head -n 40"

say "IOMEM"
run "cat /proc/iomem"

say "INTERRUPTS"
run "cat /proc/interrupts"
run "cat /proc/softirqs"

say "MODULES"
run "cat /proc/modules"
run "lsmod"

say "DEVICES"
run "cat /proc/devices"
run "cat /proc/misc"

say "PARTITIONS"
run "cat /proc/partitions"
run "ls -l /dev/block/by-name"
run "cat /proc/mounts"

say "FIRMWARE TREE"
run "ls -l /vendor/firmware"
run "ls -l /vendor/lib/modules"
run "ls -l /odm/firmware"
run "ls -l /lib/firmware"
run "ls -l /vendor/etc"

say "BUSSES"
for b in /sys/bus/platform/devices /sys/bus/i2c/devices /sys/bus/spi/devices /sys/bus/sdio/devices /sys/bus/usb/devices /sys/bus/mmc/devices /sys/bus/amba/devices /sys/bus/serial/devices; do
  lsdir "$b"
done

say "PLATFORM DEVICE DRIVERS"
for d in /sys/bus/platform/devices/*; do
  [ -e "$d/driver" ] || continue
  drv=$(basename "$(readlink -f "$d/driver" 2>/dev/null)" 2>/dev/null)
  echo "$(basename "$d") -> $drv" >> "$OUT"
done

say "I2C CLIENTS"
for d in /sys/bus/i2c/devices/*; do
  [ -e "$d/name" ] || continue
  nm=$(cat "$d/name" 2>/dev/null)
  drv=$(basename "$(readlink -f "$d/driver" 2>/dev/null)" 2>/dev/null)
  echo "$(basename "$d") name=$nm driver=$drv" >> "$OUT"
done

say "CLOCKS"
lsdir /sys/kernel/debug/clk
[ -f /sys/kernel/debug/clk/clk_summary ] && run "cat /sys/kernel/debug/clk/clk_summary"

say "REGS"
lsdir /sys/kernel/debug/regulator
[ -f /sys/kernel/debug/regulator/regulator_summary ] && run "cat /sys/kernel/debug/regulator/regulator_summary"

say "REGULATOR CLASS"
lsdir /sys/class/regulator
for d in /sys/class/regulator/regulator.*; do
  [ -d "$d" ] || continue
  nm=$(cat "$d/name" 2>/dev/null)
  st=$(cat "$d/state" 2>/dev/null)
  mv=$(cat "$d/microvolts" 2>/dev/null)
  echo "$(basename "$d") name=$nm state=$st uV=$mv" >> "$OUT"
done

say "POWER DOMAINS"
lsdir /sys/kernel/debug/pm_genpd
run "cat /sys/kernel/debug/pm_genpd/pm_genpd_summary"

say "THERMAL"
lsdir /sys/class/thermal
for z in /sys/class/thermal/thermal_zone*; do
  [ -d "$z" ] || continue
  echo "$(basename "$z") type=$(cat $z/type 2>/dev/null) temp=$(cat $z/temp 2>/dev/null) policy=$(cat $z/policy 2>/dev/null)" >> "$OUT"
done
lsdir /sys/class/thermal/cooling_device0 2>/dev/null

say "POWER SUPPLY"
for p in /sys/class/power_supply/*; do
  [ -d "$p" ] || continue
  echo "-- $p" >> "$OUT"
  for f in type online status present capacity voltage_now current_now temp health technology charge_type charge_full charge_full_design charge_now cycle_count constant_charge_current input_current_limit usb_type; do
    [ -e "$p/$f" ] && echo "$f=$(cat $p/$f 2>/dev/null)" >> "$OUT"
  done
done

say "DEVFREQ"
for d in /sys/class/devfreq/*; do
  [ -d "$d" ] || continue
  echo "-- $d" >> "$OUT"
  for f in name governor available_governors cur_freq min_freq max_freq available_frequencies trans_stat; do
    [ -e "$d/$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 head -n 40 "$d/$f" >> "$OUT" 2>&1; }
  done
done

say "DISPLAY"
lsdir /sys/class/graphics
for g in /sys/class/graphics/fb*; do
  [ -d "$g" ] || continue
  echo "-- $g" >> "$OUT"
  for f in name bits_per_pixel stride virtual_size visible virtual_size mode modes state; do
    [ -e "$g/$f" ] && { echo "[$f]" >> "$OUT"; timeout 5 cat "$g/$f" >> "$OUT" 2>&1; }
  done
done
lsdir /sys/class/drm
for c in /sys/class/drm/card*/card0-*; do
  [ -e "$c/status" ] && echo "$c status=$(cat $c/status 2>/dev/null)" >> "$OUT"
done
run "cat /sys/class/drm/card0/device/uevent"
[ -f /sys/kernel/debug/dri/0/framebuffer ] && run "cat /sys/kernel/debug/dri/0/framebuffer"
[ -f /sys/kernel/debug/dri/0/summary ] && run "cat /sys/kernel/debug/dri/0/summary"
lsdir /sys/class/backlight
for b in /sys/class/backlight/*; do
  [ -d "$b" ] || continue
  echo "-- $b" >> "$OUT"
  for f in brightness max_brightness actual_brightness type; do
    [ -e "$b/$f" ] && echo "$f=$(cat $b/$f 2>/dev/null)" >> "$OUT"
  done
done

say "DRM PANEL PANELS"
lsdir /sys/class/drm

say "SOUND"
lsdir /sys/class/sound
run "cat /proc/asound/cards"
run "cat /proc/asound/pcm"
run "cat /proc/asound/devices"
run "cat /proc/asound/timers"
for c in /proc/asound/card*/codec*; do
  [ -e "$c" ] || continue
  echo "-- $c" >> "$OUT"
  timeout 10 grep -E "^(Codec|Address|MFG|Vendor Id|Subsystem Id|Revision|  )" "$c" >> "$OUT" 2>&1
done

say "MMC"
for h in /sys/class/mmc_host/*; do
  [ -d "$h" ] || continue
  echo "-- $h" >> "$OUT"
  for f in "$h"/mmc*/name "$h"/mmc*/type "$h"/mmc*/cid "$h"/mmc*/csd "$h"/mmc*/date "$h"/mmc*/serial "$h"/mmc*/fwrev "$h"/mmc*/hwrev "$h"/mmc*/manfid "$h"/mmc*/oemid "$h"/mmc*/scr "$h"/mmc*/ssr; do
    [ -e "$f" ] && { echo "[$(basename $f)]" >> "$OUT"; timeout 5 cat "$f" >> "$OUT" 2>&1; }
  done
done
run "ls /sys/block"

say "USB"
lsdir /sys/class/udc
for u in /sys/class/udc/*; do
  [ -d "$u" ] || continue
  echo "-- $u" >> "$OUT"
  for f in state current_speed maximum_speed is_otg is_a_peripheral srp b_hnp_enable function; do
    [ -e "$u/$f" ] && echo "$f=$(cat $u/$f 2>/dev/null)" >> "$OUT"
  done
done
lsdir /sys/class/extcon
for e in /sys/class/extcon/*; do
  [ -d "$e" ] || continue
  echo "-- $e" >> "$OUT"
  [ -e "$e/name" ] && echo "name=$(cat $e/name)" >> "$OUT"
  [ -e "$e/state" ] && echo "state=$(cat $e/state)" >> "$OUT"
done
lsdir /sys/class/typec
run "cat /sys/class/typec/port0/uevent"
lsdir /sys/bus/usb/devices
for d in /sys/bus/usb/devices/*; do
  [ -e "$d/idVendor" ] || continue
  echo "$(basename $d) $(cat $d/idVendor) $(cat $d/idProduct) $(cat $d/manufacturer 2>/dev/null) $(cat $d/product 2>/dev/null)" >> "$OUT"
done

say "INPUT"
run "cat /proc/bus/input/devices"
lsdir /sys/class/input

say "RTC WATCHDOG"
lsdir /sys/class/rtc
lsdir /sys/class/watchdog
[ -e /sys/class/rtc/rtc0/name ] && echo "rtc: $(cat /sys/class/rtc/rtc0/name)" >> "$OUT"
[ -e /sys/class/watchdog/watchdog0/identity ] && echo "wdt: $(cat /sys/class/watchdog/watchdog0/identity)" >> "$OUT"

say "LEDS VIBRATOR"
lsdir /sys/class/leds
lsdir /sys/class/timed_output

say "SENSORS"
lsdir /sys/bus/iio/devices
for d in /sys/bus/iio/devices/iio:device*; do
  [ -e "$d/name" ] && echo "$(basename $d) name=$(cat $d/name)" >> "$OUT"
done

say "GPIO PINCTRL"
lsdir /sys/kernel/debug/gpio
[ -f /sys/kernel/debug/gpio ] && run "head -n 200 /sys/kernel/debug/gpio"
lsdir /sys/kernel/debug/pinctrl

say "DMA MAILBOX"
lsdir /sys/class/dma
lsdir /sys/kernel/debug/dmaengine 2>/dev/null

say "KERNEL DEBUGFS ROOT"
lsdir /sys/kernel/debug

say "DT BASE"
lsdir /sys/firmware/devicetree/base
run "cat /sys/firmware/devicetree/base/compatible"
run "cat /sys/firmware/devicetree/base/model"
[ -e /sys/firmware/devicetree/base/chosen/bootargs ] && run "cat /sys/firmware/devicetree/base/chosen/bootargs"

say "VENDOR PROPS"
run "getprop | grep -iE 'samsung|exynos|sec|slsi|wisdom|dtbo|panel|touch'"

say "SOC ID / OTP (non-sensitive, readable only)"
lsdir /proc/samsung
run "ls -l /sys/class/sec 2>/dev/null"

say "SMC PSCI"
run "dmesg | grep -iE 'psci|smc|tf-a|atf|bl31' | head -n 60"

say "DONE"
echo "" >> "$OUT"
echo "END OF BUNDLE" >> "$OUT"
wc -c "$OUT" >> "$OUT"
