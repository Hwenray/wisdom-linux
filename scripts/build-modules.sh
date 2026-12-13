#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Install the kernel modules into a directory and pack them.
. "$(dirname "$0")/lib/env.sh"
m=$BUILD/modules; rm -rf "$m"
kmake "$BUILD/linux-wisdom" INSTALL_MOD_PATH="$m" INSTALL_MOD_STRIP=1 DEPMOD=true modules_install >"$BUILD/logs/modules.log" 2>&1 ||
	die "modules_install failed, see $BUILD/logs/modules.log"
v=$(ls "$m/lib/modules"); rm -f "$m/lib/modules/$v/build"
tar -C "$m" --owner=0 --group=0 -czf "$BUILD/out/modules-wisdom.tar.gz" lib
say "$v: $(find "$m" -name '*.ko' | wc -l) modules, $(stat -c %s "$BUILD/out/modules-wisdom.tar.gz") bytes"
