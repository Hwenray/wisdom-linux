#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# HOSTCC wrapper for Cygwin. GNU make looks up implicit-rule prerequisites
# (scripts/dtc/dtc, ...) by exact name and never finds "dtc.exe", so link
# host programs to a name that already has a suffix and rename the result.
here=$(cd "$(dirname "$0")" && pwd)
compat=()
args=("$@") link=1 out= oi=-1
for i in "${!args[@]}"; do
	case ${args[i]} in
	-c|-S|-E|-M|-MM|--version|-print-*|-dumpmachine) link=0 ;;
	-o) oi=$((i + 1)); out=${args[oi]} ;;
	*.c) compat=(-include "$here/cygwin-compat.h") ;;
	esac
done
if [ $link = 1 ] && [ -n "$out" ] && [[ ${out##*/} != *.* ]]; then
	args[oi]=$out.hostbin
	clang -Wno-char-subscripts "${compat[@]}" "${args[@]}" || exit
	rm -f "$out" "$out.exe"
	exec mv -f "$out.hostbin" "$out"
fi
exec clang -Wno-char-subscripts "${compat[@]}" "$@"
