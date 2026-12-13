#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Cygwin's ld.lld picks its PE driver unless an ELF emulation is named, and
# the arm64 vDSO link names none.
exec ld.lld -m aarch64elf "$@"
