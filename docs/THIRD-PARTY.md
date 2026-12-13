# Terceiros — origem e licença

Todo código derivado usado neste repositório, com origem e licença. O que não
tinha licença clara ficou **fora** e está listado no fim.

## Kernel e device trees

| Item | Origem | Licença | Onde está aqui |
|---|---|---|---|
| Base do kernel 6.18.65 | `MachuraHarry/linux-exynos7885`, branch `gta3xl-6.18`, `57b3b268` | GPL-2.0 | buscada por `scripts/fetch-sources.sh`; não versionada |
| Patches de Exynos 7885/gta3xl | `Mollomm1/linux-exynos7885` (`gta3xl`) e `VDavid003/linux` | GPL-2.0 | dentro da base fixada |
| DTS de referência do SM-T510 | `MachuraHarry/pmos-samsung-gta3xlwifi`, `33b6fc05` | SPDX GPL-2.0 no arquivo; o repositório não declara licença | patch 0001 (importa o DTS) |
| `exynos7885.dtsi`, `clk-exynos7885.c`, `pinctrl-exynos-arm64.c`, `dw_mmc-exynos.c` | `torvalds/linux` | GPL-2.0 | base fixada |
| Série do PHY USB do 7885 (Dávid Virág, 2024) | lista LKML, em revisão | GPL-2.0 | patch 0005 |
| Kernel stock do SM-P205 (Android 9/11) | `eagerestwolf/android_kernel_samsung_wisdom`, release `SM-P205_SEA_RR` | GPL-2.0 | referência para o DTS, o painel, o S2MU004 e os drivers; nenhum arquivo copiado inteiro |
| Driver do painel HX8279D e tabela de init | kernel stock Samsung | GPL-2.0 | patch 0014 (tabela de comandos e timings) |
| Driver do medidor S2MU004 | kernel stock Samsung, via `zrn-s2mu004-fg.c` do ztOS | GPL-2.0 | `modules/wisdom-battery/` (GPL-2.0) |
| Driver do codec/ABOX/amp | kernel stock Samsung | GPL-2.0 | `modules/wisdom-sound/` e base fixada |
| `drivers/sensors/veml3328.c` | kernel stock Samsung | GPL-2.0 | `modules/wisdom-light/` (fórmula e registradores) |
| `drivers/input/wacom/wacom_i2c.c` | kernel stock Samsung | GPL-2.0 | `modules/wisdom-pen/` (formatos de pacote e sequência) |
| `tfa_init.c` | kernel stock Samsung/NXP | GPL-2.0 | `modules/wisdom-sound/wisdom-amp.c` (valores de registrador) |

## SCSC (Wi-Fi e Bluetooth)

| Item | Origem | Licença | Onde está aqui |
|---|---|---|---|
| Módulos `zrn-wlbt`, `scsc_wlan`, `scsc_bt` | `madesh-ops/ztOS`, branch `m20lte-port`, `9c61302` | os arquivos de kernel trazem SPDX GPL-2.0; o repositório declara GPL-3.0 | `patches/wlbt/` (adaptação para 6.18; o fonte é clonado pelo usuário) |

**Dúvida de licença em aberto:** se algum arquivo adaptado for
`GPL-3.0-only`, ele não pode ser combinado com o kernel `GPL-2.0-only`. A
adaptação foi feita sobre arquivos cujo cabeçalho SPDX indica GPL-2.0, mas o
repositório de origem se declara GPL-3.0. Antes de publicar uma imagem que
inclua esses módulos, confirme o SPDX de cada arquivo do ztOS usado. O fonte não
é redistribuído aqui.

## Boot e ferramentas

| Item | Origem | Licença | Onde está aqui |
|---|---|---|---|
| uniLoader | `ivoszbg/uniLoader`, `b562da46` | GPL-2.0 | **nenhum código**; só `configs/uniloader-wisdom_defconfig` e a revisão em `scripts/lib/env.sh` |
| BusyBox estático | Alpine 3.25, `busybox-static-1.38.0-r9` | GPL-2.0 | baixado por `scripts/build-initramfs.sh`; não versionado |
| `scripts/fdt.py`, `scripts/dtshow.py`, `scripts/mkinitramfs.py`, `scripts/bootimg.py` | escritos neste projeto | GPL-2.0-only | `scripts/` |
| `scripts/lib/pyfdt/libfdt.py` | escrito neste projeto, substituto de `pylibfdt` para dtschema | GPL-2.0-only | `scripts/lib/pyfdt/` |
| `scripts/android_boot.py`, `scripts/disas.py` | escritos neste projeto | GPL-2.0-only | `scripts/` |

## Imagens e documentação

| Item | Origem | Licença | Onde está aqui |
|---|---|---|---|
| Tux, versão colorida | Larry Ewing; vetor de Garrett LeSage e IFo Hancroft | uso livre com crédito ao artista | `target/splash/boot.jpg`, crédito em `target/splash/COPYING-logo` |
| Demais imagens de boot | desenhadas para este projeto | GPL-2.0 | `target/splash/` |
| Textos em `docs/` | escritos neste projeto, salvo citação | GPL-2.0 | `docs/` |
| Pacotes Debian instalados pelo `mkrootfs` | Debian e upstream de cada pacote | várias licenças livres | não versionados; instalados a partir dos espelhos Debian |

## Fora do repositório, por falta de licença clara

| Item | Motivo |
|---|---|
| `references/upstream-hx8279d_wisdom_lcd_ctrl.c` e `.h` | fonte do driver do painel sem cabeçalho SPDX; os dados confirmados foram reimplementados no patch 0014 |
| Coletas de `sysfs`, `last_kmsg`, dumps de DTB/DTBO, `vmlinux`, `kallsyms` e ramdisk | dados do aparelho, não redistribuíveis |
| Firmware Samsung/NXP | proprietário; ver [FIRMWARE.md](FIRMWARE.md) |
| Cópias de `research/ztos` e `research/upstream` | código de terceiros; só os links em [REFERENCES.md](REFERENCES.md) |
| `Tfa9872.cnt` / `Tfa9896.cnt` | possível calibração individual do aparelho |

Se você encontrar um arquivo sem cabeçalho SPDX ou com licença incompatível,
abra uma issue antes de reutilizá-lo.
