#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Pack everything that a Debian needs to run on the tablet with this kernel:
# modules, overlays, programs, units and settings. No firmware and nothing that
# belongs to one tablet. target/image/mkimage unpacks it.
. "$(dirname "$0")/lib/env.sh"
t=${BUILD:?}/target; s=$WISDOM_ROOT/target; o=$BUILD/out; rm -rf "${BUILD:?}/target"
w=$t/etc/systemd/system
mkdir -p "$t/usr/lib" "$t/opt/wisdom/bin" "$t/opt/wisdom/splash" "$w/graphical.target.wants" "$w/multi-user.target.wants" "$w/timers.target.wants"
tar -C "$t/usr" -xzf "$o/modules-wisdom.tar.gz"
v=$(ls "$t/usr/lib/modules"); mkdir -p "$t/usr/lib/modules/$v/extra"
cp "$o"/wisdom-*.ko "$o"/wlbt/*.ko "$t/usr/lib/modules/$v/extra/"
for m in "$t/usr/lib/modules/$v/extra"/*.ko; do
	tr '\0' '\n' < "$m" | grep -ac "^vermagic=$v " >/dev/null || die "${m##*/} was built for another kernel"
done
cp -r "$o/overlays" "$t/opt/wisdom/"; cp "$s"/bin/* "$t/opt/wisdom/bin/"; cp "$s/devices.conf" "$t/opt/wisdom/"
cp "$s/splash/boot.jpg" "$s/splash/black.jpg" "$s/splash/COPYING-logo" "$t/opt/wisdom/splash/"
cp -r "$s"/image/overlay/* "$t/"; cp "$s"/systemd/*.service "$s"/systemd/*.timer "$w/"
ln -s ../wisdom-devices.service "$w/multi-user.target.wants/"; ln -s ../wisdom-display.service "$w/multi-user.target.wants/"; ln -s ../wisdom-usb-role.service "$w/multi-user.target.wants/"
ln -s ../wisdom-wireless.timer "$w/timers.target.wants/"
ln -s ../wisdom-setup.service "$w/graphical.target.wants/"
find "$t" -type d -exec chmod 755 {} +; find "$t" -type f -exec chmod 644 {} +; chmod 755 "$t"/opt/wisdom/bin/*
if grep -rlI $'\r' "$t"; then die "files with CRLF line ends"; fi
tar -C "$t" --owner=0 --group=0 -czf "$o/target.tar.gz" .
say "target.tar.gz: $(stat -c %s "$o/target.tar.gz") bytes, kernel $v"
