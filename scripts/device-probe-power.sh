#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# Read-only complementary probe for the power/connectivity research.
# Writes a single text report to stdout. No writes to sysfs, no i2c tools.
echo "== battery =="
for f in /sys/class/power_supply/battery/status /sys/class/power_supply/battery/capacity \
         /sys/class/power_supply/battery/voltage_now /sys/class/power_supply/battery/current_now \
         /sys/class/power_supply/battery/temp /sys/class/power_supply/battery/health \
         /sys/class/power_supply/battery/charge_full /sys/class/power_supply/battery/charge_now \
         /sys/class/power_supply/battery/charge_type; do
  [ -e "$f" ] && echo "$(basename $f)=$(cat $f 2>/dev/null)"
done
echo "== ac/usb =="
for d in ac usb otg ps wireless; do
  for f in online status type; do
    [ -e /sys/class/power_supply/$d/$f ] && echo "$d.$f=$(cat /sys/class/power_supply/$d/$f 2>/dev/null)"
  done
done
echo "== thermal =="
for z in /sys/class/thermal/thermal_zone*; do
  [ -d "$z" ] || continue
  echo "$(basename $z) type=$(cat $z/type 2>/dev/null) temp=$(cat $z/temp 2>/dev/null)"
done
for c in /sys/class/thermal/cooling_device*; do
  [ -d "$c" ] || continue
  echo "$(basename $c) type=$(cat $c/type 2>/dev/null) state=$(cat $c/cur_state 2>/dev/null)/$(cat $c/max_state 2>/dev/null)"
done
echo "== cpufreq =="
for p in /sys/devices/system/cpu/cpufreq/policy*; do
  echo "$(basename $p) gov=$(cat $p/scaling_governor 2>/dev/null) cur=$(cat $p/scaling_cur_freq 2>/dev/null) max=$(cat $p/scaling_max_freq 2>/dev/null)"
done
echo "== devfreq =="
for d in /sys/class/devfreq/*; do
  [ -d "$d" ] || continue
  echo "$(basename $d) gov=$(cat $d/governor 2>/dev/null) cur=$(cat $d/cur_freq 2>/dev/null) max=$(cat $d/max_freq 2>/dev/null)"
done
echo "== bluetooth =="
getprop | grep -iE 'bluetooth|bt\.' | head -20
echo "-- rfkill --"
[ -r /sys/class/rfkill/rfkill0/type ] && for r in /sys/class/rfkill/rfkill*; do
  echo "$(basename $r) type=$(cat $r/type) soft=$(cat $r/soft) hard=$(cat $r/hard)"
done
echo "== network =="
ip -brief link 2>/dev/null | head -12
echo "== modules =="
lsmod 2>/dev/null | head -10
echo "== firmware dirs =="
ls /vendor/etc/wifi 2>/dev/null
echo "== kernel cmdline power bits =="
tr ' ' '\n' < /proc/cmdline | grep -E 'pmic|ccic|charging|fg_|cp_reserved'
