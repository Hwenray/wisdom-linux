# Changelog

All notable changes to this repository. Dates are ISO 8601.

## 2026-12-23 — SM-P200 fork

- S2MU004 charger, OTG 5 V boost and USB role driver (`wisdom-charger`).
- `wisdom-usb-role` service: host/device follows the Type-C port; xHCI, SCSI,
  USB storage and UAS enabled.
- Accelerometer mount matrix for the P200 panel.
- BusyBox 1.38.0-r13; artifact tests updated for the current first-boot DTS.
- `docs/P200.md`: SM-P200 notes and rootfs hints.
- SM-P200 hardware notes: no vibration motor, gyroscope or cellular modem; the
  SM-P205 sections that mention them say so.

## 2026-12-13 — first public snapshot

First public tree, exported from the development branch. It is a bring-up
snapshot, not a stable release.

### Working on the development SM-P205

- Kernel 6.18.65 boots through S-Boot and uniLoader to a BusyBox shell and to a
  Debian 13 + XFCE desktop on the internal storage or on microSD.
- Display through DRM (DPU/DSIM, HX8279D panel) at 1200 × 1920 with brightness
  control; GPU through Panfrost (Mali-G71 MP2).
- CPU and GPU DVFS, guarded by an ASV-group check (group 7, ECT table 20).
- eMMC HS400, microSD, USB serial gadget, buttons, thermal zones and ramoops.
- Wi-Fi 2.4 GHz and Bluetooth 5.0 through the SCSC modules adapted from ztOS.
- S Pen, accelerometer, vibration, battery gauge, light sensor.
- Speaker, microphones and both cameras (raw frames, no ISP).

### Known gaps in this snapshot

- No hardware video decoding (MFC).
- No suspend; CPU7 does not come back after being taken offline.
- No charger driver.
- Firefox WebRender shows checkered artefacts in the corners on the Mali-G71.
- Camera ISP, proximity sensor, modem and GNSS are not implemented.
- The touch panel of the development device is damaged; finger input is not
  validated.

### Repository

- 18 kernel/device-tree patches and one SCSC patch series against pinned
  upstream revisions.
- Out-of-tree modules for battery, DVFS guard, light, overlay loading, pen and
  sound.
- Runtime device-tree overlays for the optional peripherals.
- Offline QEMU and artifact tests.
- No vendor binary, firmware, boot image or device dump is included.
