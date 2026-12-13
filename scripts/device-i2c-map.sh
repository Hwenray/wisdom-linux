#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
for d in /sys/bus/i2c/devices/*; do
  p=$(readlink -f "$d")
  echo "$(basename $d) -> $p"
done
echo "--- spi ---"
for d in /sys/bus/spi/devices/*; do
  echo "$(basename $d) -> $(readlink -f $d)"
done
echo "--- platform i2c bases ---"
ls -d /sys/devices/platform/*i2c* /sys/devices/platform/*speedy* /sys/devices/platform/i2c* 2>/dev/null
