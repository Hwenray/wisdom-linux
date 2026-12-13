#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Detect the host, install a user-mode toolchain if needed, and fetch the
# pinned sources.  usage: setup-env.sh [--check]
#
# Needs no administrator rights and changes no global setting: everything goes
# to $WISDOM_TOOLCHAIN (default ~/wisdom-toolchain) and upstream/.
set -euo pipefail

check=0; [ "${1:-}" = --check ] && check=1
tc=${WISDOM_TOOLCHAIN:-$HOME/wisdom-toolchain}
here=$(cd "$(dirname "$0")" && pwd)

case $(uname -s) in
MINGW*|MSYS*)
	echo "host: Windows, $(nproc) threads, $(df -h "$HOME" | awk 'END { print $4 }') free"
	wsl=$(wsl.exe -l -q 2>/dev/null | tr -d '\0\r' | grep -c . || true)
	echo "WSL distributions: $wsl (not needed)"
	if [ ! -e "$tc/cygwin/bin/make.exe" ]; then
		[ $check = 1 ] && { echo "missing: Cygwin toolchain in $tc"; exit 1; }
		mkdir -p "$tc/dl"
		cd "$tc/dl"
		curl -fsSLO https://cygwin.com/setup-x86_64.exe
		want=$(curl -fsSL https://cygwin.com/sha512.sum | awk '/setup-x86_64.exe/ { print $1 }')
		echo "$want *setup-x86_64.exe" | sha512sum -c -
		./setup-x86_64.exe --no-admin --quiet-mode --wait --no-shortcuts \
			--no-startmenu --no-desktop \
			--site https://mirrors.kernel.org/sourceware/cygwin/ \
			--root "$(cygpath -w "$tc/cygwin")" \
			--local-package-dir "$(cygpath -w "$tc/dl/pkgs")" \
			--packages bash,make,clang,lld,llvm,gcc-core,flex,bison,bc,perl,python3,git,rsync,cpio,gzip,xz,lz4,diffutils,findutils,patch,gawk,libelf-devel,libssl-devel,curl
	fi
	;;
Linux)
	echo "host: $(uname -sr), $(nproc) threads"
	for t in clang ld.lld llvm-objcopy make flex bison bc perl python3 git curl; do
		command -v $t >/dev/null || { echo "missing: $t (install it with your package manager)"; exit 1; }
	done
	;;
esac

if [ ! -e "$tc/dtvenv/Scripts/dt-validate.exe" ] && [ ! -e "$tc/dtvenv/bin/dt-validate" ]; then
	if [ $check = 1 ]; then echo "missing: dtschema (binding checks are skipped)"
	else
		py=python3; command -v python >/dev/null && py=python
		$py -m venv "$tc/dtvenv"
		pip=$(ls "$tc"/dtvenv/{Scripts/python.exe,bin/python} 2>/dev/null | head -1)
		"$pip" -m pip -q install --only-binary :all: jsonschema ruamel.yaml rfc3987
		"$pip" -m pip -q install --no-deps dtschema==2026.12
	fi
fi
for q in "$tc/qemu/qemu-system-aarch64.exe" "$(command -v qemu-system-aarch64 || true)"; do
	[ -n "$q" ] && [ -e "$q" ] && { echo "qemu: $q"; found=1; break; }
done
[ -n "${found:-}" ] || echo "missing: qemu-system-aarch64 (boot tests are skipped; see docs/BUILD.md)"

[ $check = 1 ] && exit 0
exec bash "$here/fetch-sources.sh"
