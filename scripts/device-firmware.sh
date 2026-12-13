#!/system/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# firmware inventory: size + sha256 of generic blobs
OUT=/data/local/tmp/wisdom-audit/firmware.txt
: > "$OUT"
for f in /vendor/etc/wifi/mx140.bin /vendor/etc/wifi/mx140_t.bin \
         /vendor/etc/wifi/mx140_wlan.hcf /vendor/etc/wifi/mx140_wlan_t.hcf \
         /vendor/etc/wifi/mx140_bt.hcf /vendor/etc/wifi/mx140_t_wlan.hcf \
         /vendor/firmware/tfadsp.bin /vendor/firmware/AP_AUDIO_SLSI.bin \
         /vendor/firmware/APBargeIn_AUDIO_SLSI.bin /vendor/firmware/calliope_dram.bin \
         /vendor/firmware/calliope_sram.bin /vendor/firmware/mfc_fw.bin \
         /vendor/firmware/fimc_is_lib.bin /vendor/firmware/fimc_is_rta.bin \
         /vendor/firmware/Tfa9872.cnt /vendor/firmware/Tfa9896.cnt; do
  [ -f "$f" ] || continue
  sz=$(stat -c %s "$f")
  h=$(sha256sum "$f" | cut -d' ' -f1)
  echo "$sz $h $f" >> "$OUT"
done
cat "$OUT"
