# Contributing

This is a small, hardware-specific project. Careful observations are more useful
than volume.

## Before you start

- Read [docs/PROGRESS.md](docs/PROGRESS.md) and
  [docs/DRIVER-STATUS.md](docs/DRIVER-STATUS.md). They list what is already
  proven and what is still open.
- Read [docs/RECOVERY.md](docs/RECOVERY.md). You need a way back before you
  change anything on a tablet.

## Project rules

- Do not write to a partition, lock or relock the bootloader, or reboot a tablet
  someone else is using.
- Do not disable SELinux. Do not change regulator voltages, clock limits or
  thermal limits as part of documentation or research.
- Do not actively probe I²C/SPI buses. Do not read `/dev/mem` or physical
  registers.
- Do not extract EFS, RPMB, userdata or security partitions.
- Do not install anything on a tablet without the owner's permission.
- Do not publish a serial number, IMEI, MAC or Bluetooth address, chip ID,
  e-mail address, password, network name, local IP, user name or personal path.
- Temporary files on a device belong in `/data/local/tmp/`, never in a system
  partition.

Every technical statement must be marked `[CONFIRMADO]`, `[INFERIDO]`,
`[HIPÓTESE]` or `DESCONHECIDO`. Never invent an address, GPIO, IRQ, voltage,
clock or timing; write `DESCONHECIDO` when there is no source. A result from
another device (SM-T510, Galaxy M20) is evidence for that device, not for this
one.

## Reporting a result

State, for every result:

1. the tablet model and the board revision if known;
2. the boot image and kernel commit (or the patch series) used;
3. the exact command or test;
4. what was observed, with the relevant log lines, and which part is
   `[CONFIRMADO]`, `[INFERIDO]` or `[HIPÓTESE]`.

## Sending code

- One logical change per patch. Kernel changes go to `patches/linux/`, numbered
  after the last one; SCSC changes go to `patches/wlbt/`.
- Keep the SPDX header. Kernel code is GPL-2.0; native modules and scripts are
  GPL-2.0-only unless the file says otherwise.
- Follow the style of the surrounding code and the Linux kernel coding style.
  Comments and commit messages in English; documentation in Portuguese.
- Do not reformat unrelated lines. Do not change voltages, clocks, addresses,
  GPIOs or timing as part of a cleanup.
- Add a `Signed-off-by:` line to patches you author. The existing series is a
  development series and does not carry one yet; do not add other people's
  sign-off.
- For kernel-bound work, say whether the patch applies to mainline or only to
  the pinned Exynos 7885 base. The pinned base and its licences are in
  [docs/UPSTREAM-STATUS.md](docs/UPSTREAM-STATUS.md).

## Documentation

- Documentation is in Brazilian Portuguese, in `docs/`. Only `README.md`,
  `README.pt-BR.md`, `LICENSE`, `CONTRIBUTING.md`, `CHANGELOG.md`,
  `.gitignore` and `.gitattributes` live at the root.
- Keep relative links working. If you move a document, update every link to it.
- When documents disagree with `docs/PROGRESS.md`, fix the document; PROGRESS is
  the source of truth for the state of the port.

## What not to send

- Samsung firmware, boot/recovery images, DTBs or DTB overlays extracted from
  the device, `vmlinux`, `kallsyms`, ramdisks, vendor modules or any other
  vendor binary.
- Logs containing serial numbers, IMEI, MAC/Bluetooth addresses, chip IDs,
  network names, local IPs or personal paths. Redact before pasting.
- uniLoader source code or patches. The upstream project restricts use of its
  code; this repository only carries a defconfig.
- Code copied from another project without its licence and attribution. See
  [docs/THIRD-PARTY.md](docs/THIRD-PARTY.md) for how derived code is recorded.

## Testing

Offline tests need no tablet:

```sh
bash scripts/validate-build.sh
```

They check the built images, the memory layout and boot the kernel in QEMU.
QEMU does not emulate the Exynos 7904: it proves the kernel, initramfs and
control transfer, not clocks, USB, display, eMMC or S-Boot.
