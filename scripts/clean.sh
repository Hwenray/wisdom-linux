#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Remove build products.  usage: clean.sh [--all]
# Only touches build/; dumps, upstream/ and the toolchain are never removed.
. "$(dirname "$0")/lib/env.sh"
[ "$BUILD" = "$WISDOM_ROOT/build" ] || die "refusing to clean $BUILD"
rm -rf "$BUILD"/uniloader-* "$BUILD/out" "$BUILD/logs" "$BUILD/qemu"
[ "${1:-}" = --all ] && rm -rf "$BUILD"/linux-* "$BUILD/downloads" "$BUILD/processed-schema.json"
say "cleaned"
