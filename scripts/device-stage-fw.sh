#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# stage firmware blobs into an adb-pullable dir (root-only source)
D=/data/local/tmp/wisdom-audit/fw
mkdir -p "$D"
for f in tfadsp.bin AP_AUDIO_SLSI.bin APBargeIn_AUDIO_SLSI.bin calliope_dram.bin calliope_sram.bin mfc_fw.bin; do
  [ -f "/vendor/firmware/$f" ] && cp "/vendor/firmware/$f" "$D/$f"
done
chmod -R 755 "$D"
ls -l "$D"
