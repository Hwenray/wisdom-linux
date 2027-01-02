# Project Wisdom — SM-P200

*Mainline Linux on the Samsung Galaxy Tab A 8.0 S Pen (2019), Wi-Fi-only
SM-P200 (codename `wisdom`).*

This is a fork of [jvribeiro98/wisdom-linux](https://github.com/jvribeiro98/wisdom-linux),
the original SM-P205 port, run as an independent project for the SM-P200. The
SoC is an Exynos 7885 (called Exynos 7904 in some early notes), with 3 GB of RAM, a 1200 × 1920
panel, a Mali-G71 MP2, 32 GB of eMMC, a microSD slot and a Samsung SCSC chip
for Wi-Fi and Bluetooth.

The port keeps the Samsung bootloader and replaces Android with a normal arm64
Linux userspace. On the test SM-P200 Android is gone and Arch Linux ARM + Phosh
lives in the internal storage; the same image can also boot from a microSD card.

## Changes from the SM-P205 port

- S2MU004 charger, 5 V OTG boost and USB role control (`wisdom-charger`).
- USB role follows the Type-C port: the `wisdom-usb-role` service reads the
  CCIC and switches DWC3 between host and device. It stops the ttyGS0 getty
  first, because an open ttyGS0 makes the gadget unbind wait forever.
- USB host support: xHCI, SCSI, USB storage and UAS enabled in the kernel
  configuration.
- Accelerometer mount matrix for the P200 panel orientation.
- BusyBox 1.38.0-r13 for the initramfs (the previous package is gone) and
  artifact tests that follow the current first-boot device tree.
- MFC v11.2 hardware video decode enabled in the default device tree
  (`s5p-mfc-v11.fw`), with the `s5p_mfc_guard_cma_below_base()` unbounded-loop
  fix that recovered ~1.3 GB of RAM (see [docs/P200.md](docs/P200.md)).
- `wisdom-light` driver (VEML3328) and `initramfs` recovery of a dirty ext4
  journal plus eMMC controller probe retry, so an unclean shutdown no longer
  gets stuck at the "Project Wisdom" diagnostic screen.
- Notes for the Arch Linux ARM + Phosh rootfs used on the SM-P200 (zram, GTK4
  cairo renderer, LightDM autologin, S Pen calibration) are in
  [docs/P200.md](docs/P200.md); the current userspace status summary is
  `wisdom-rootfs/docs/DAILY-USE.md` §0.

The original upstream documentation and install procedure still apply; start at
[docs/TUTORIAL.md](docs/TUTORIAL.md).

> **This is an experimental port, not a distribution.** Expect breakage, and do
> not install it on a tablet you cannot recover.

> **Writing an image can erase Android and leave the tablet unusable.** You need
> an unlocked bootloader, a way back (TWRP, Odin or Heimdall) and your own
> backups. I am not responsible for a bricked device.

> These notes were written on the SM-P205 development unit, whose touch panel
> was cracked and whose pen digitizer was partly dead. This fork targets the
> SM-P200; see [docs/P200.md](docs/P200.md). The SM-P200 has no vibration
> motor, no gyroscope and no cellular modem.

## What works

| | |
|---|---|
| CPU, GIC, timer, PSCI, pinctrl | works |
| Display, brightness, GPU (Panfrost) | works |
| CPU and GPU DVFS | works on the chip described below |
| eMMC and microSD | work |
| USB serial gadget | works |
| USB host (OTG), xHCI | work; role follows the Type-C port; USB storage is enabled but a U disk is untested |
| Charger and OTG 5 V boost | work; the Type-C Rp level sets the limit (500/1500/2500 mA) |
| Buttons | work |
| S Pen | position, pressure and hover work on the SM-P200; the SM-P205 unit's digitizer was partly dead |
| Wi-Fi 2.4 GHz and Bluetooth 5.0 | work |
| Speaker, microphone | work; the speaker runs at reduced power |
| Cameras | raw 10-bit Bayer at native size (2592x1944 front, 3264x2448 rear); no ISP; `wisdom-camera` in wisdom-rootfs captures JPEG with software demosaic/AE/AWB (~10 fps) |
| Accelerometer, light sensor | work; light sensor (VEML3328) drives Phosh 0.59 auto-brightness via iio-sensor-proxy 3.9; accelerometer (LIS2DS12) drives Phosh auto-rotation; see wisdom-rootfs `docs/DAILY-USE.md` §14–§15 |
| Battery gauge | read-only driver |
| Thermal | works; 76 °C throttle, 115 °C shutdown |
| Touch | works on the SM-P200; not validated on the SM-P205 unit's damaged panel |

The evidence for each line is in [docs/DRIVER-STATUS.md](docs/DRIVER-STATUS.md).

## What is missing

- **Hardware video decoding** is decode-only (see [docs/P200.md](docs/P200.md)):
  the MFC v11.2 driver decodes H.264 and 8-bit HEVC through V4L2 mem2mem,
  bit-identical to software, and is enabled in the default
  `exynos7885-wisdom-sd.dtb`. No encoder, no 10-bit HEVC. Browsers stay on
  software H.264 (Firefox 162 carries v4l2m2m code but does not use it
  here); the working hardware paths are `mpv --hwdec=v4l2m2m-copy`,
  `ffmpeg -c:v h264_v4l2m2m` and the `bili` wrapper in wisdom-rootfs.
- **Suspend.** Nothing suspends the tablet yet. Taking CPU7 offline does not
  bring it back, which also rules out kexec for now.
- **Firefox corners.** WebRender on the Mali-G71 leaves a checkered pattern in
  the screen corners. Turning WebRender off avoids it.
- Camera ISP, proximity sensor and GNSS. The SM-P200 has no cellular modem.
- Vibration motor and gyroscope do not exist on the SM-P200 (the SM-P205 unit has them).

## Install

The step-by-step guide is in [docs/TUTORIAL.md](docs/TUTORIAL.md) (in
Portuguese). It covers the backup, the build, flashing BOOT, the first boot over
USB, the Debian install, the firmware and recovery.

The short version, once the toolchain is ready:

```sh
bash scripts/setup-env.sh
bash scripts/build-kernel.sh wisdom
bash scripts/build-bootimg.sh wisdom
```

The image lands in `build/out/boot-wisdom-UNVALIDATED.img`. Back up BOOT, flash
that file to the BOOT partition, connect the tablet to the PC and open the USB
serial port at 115200. Type `shell` to get a prompt.

## Firmware

The Wi-Fi, Bluetooth and audio firmware belongs to Samsung and is not in this
repository. You extract it from your own tablet; the driver looks for it in
`/opt/wisdom/firmware`. The list of files and the extraction commands are in
[docs/FIRMWARE.md](docs/FIRMWARE.md).

## Clocks and voltages

The CPU and GPU operating points were measured on **one chip: ASV group 7, ECT
table version 20**. Voltages are per chip and do not transfer.

`wisdom-dvfs` reads the ASV fuses and refuses any other group or table. A
refused chip keeps the fixed clocks from the bootloader: slower, but safe.
Do not remove that check to force DVFS on another chip.

Measured here with the check active: A73 1352–1768 MHz, A53 1014–1586 MHz, GPU
343–845 MHz, 1070 CPU rounds and 3217 GPU frames without errors, maximum 74 °C,
+31 % on A73 and +56 % on A53 in the tests I used.

## Building and testing

Requirements and the full procedure are in [docs/BUILD.md](docs/BUILD.md).
Offline checks:

```sh
bash scripts/validate-build.sh
```

They build nothing and touch no device: they check the artifacts, the memory
layout and boot the kernel in QEMU. QEMU does not emulate the Exynos 7904, so it
does not replace a test on the tablet.

## Repository layout

| Path | Contents |
|---|---|
| `configs/` | kernel config for the SM-P200, reference config for the T510, uniLoader config |
| `patches/linux/` | kernel and device-tree patches |
| `patches/wlbt/` | SCSC Wi-Fi/Bluetooth adaptation |
| `overlays/` | runtime device-tree overlays |
| `modules/` | battery, charger, DVFS guard, light, overlay loader, pen and sound drivers |
| `initramfs/` | BusyBox initramfs |
| `target/` | files installed into Debian: helpers, systemd units, desktop defaults |
| `scripts/` | build, collection and analysis tools |
| `tests/` | QEMU tests and artifact checks |
| `docs/` | documentation |

## Thanks

- MachuraHarry for the `gta3xl-6.18` Exynos 7885 tree, which carries the work of
  Mollomm1 and VDavid003 and is the base used here.
- The [uniLoader](https://github.com/ivoszbg/uniLoader) project, used without
  modification.
- The postmarketOS Exynos 7885 wiki and the Exynos mainline community.
- [ztOS](https://github.com/madesh-ops/ztOS) for the Galaxy M20, source of the
  SCSC modules adapted in `patches/wlbt/`.
- Samsung Open Source Release Center, for the GPL kernel sources of this tablet.
- The original [jvribeiro98/wisdom-linux](https://github.com/jvribeiro98/wisdom-linux) project.
- Debian, Mesa/Panfrost, BusyBox and the Linux kernel community.
- Larry Ewing for Tux; the boot logo keeps his credit in
  `target/splash/COPYING-logo`.

Third-party code and licences are listed in
[docs/THIRD-PARTY.md](docs/THIRD-PARTY.md).

## License

GPL-2.0. Kernel patches are GPL-2.0; the out-of-tree modules and scripts are
GPL-2.0-only unless their SPDX header says otherwise. See [LICENSE](LICENSE).
