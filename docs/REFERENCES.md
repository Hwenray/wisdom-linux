# Referências

Fontes externas usadas no projeto. O estado de cada URL é o observado em
2026-12-13 — **não confunda patch proposto com patch aceito**. As revisões
fixadas estão em [UPSTREAM-STATUS.md](UPSTREAM-STATUS.md).

## Kernel e device trees

| URL | Uso |
|---|---|
| `https://github.com/MachuraHarry/linux-exynos7885` (branch `gta3xl-6.18`) | base fixada: Linux 6.18.65 + patches de Exynos 7885/gta3xl |
| `https://github.com/Mollomm1/linux-exynos7885` (branch `gta3xl`) | origem dos patches, sobre 6.15-rc1 |
| `https://github.com/VDavid003/linux` (`linux-6.11-rc2-7885`) | origem dos patches de 7885 |
| `https://github.com/torvalds/linux` | `exynos7885.dtsi`, `exynos7885-jackpotlte.dts`, `clk-exynos7885.c`, `pinctrl-exynos-arm64.c`, `dw_mmc-exynos.c` |
| `https://github.com/eagerestwolf/android_kernel_samsung_wisdom` (`android-9.0`) | kernel stock do SM-P205 (Android 9) |
| `https://github.com/samsungexynos7904/android_kernel_samsung_exynos7904` | kernel 4.4 comum 7885/7904 |
| `https://github.com/samsungexynos7904/android_device_samsung_universal7904-common` | árvore de device comum |
| `https://github.com/LinuxForExynos/android_kernel_samsung_universal7885` | kernel 7885 alternativo |
| `https://github.com/xuanyayi/twrp-for-sm-p205` | TWRP para o SM-P205 |
| `https://github.com/madesh-ops/ztOS` (branch `m20lte-port`, `9c61302`) | Galaxy M20, mesmo SoC e mesmo S2MU004; origem dos módulos SCSC |

## Série do PHY USB na LKML

- `https://lore.kernel.org/all/?q=speedy+v1` — controlador SPEEDY v1, não
  integrado (dez/2024).
- A série do PHY USB 2.0/DWC3 do 7885 é de Dávid Virág (ago/2024) e está em
  revisão; ela é usada aqui fora da árvore, através do patch 0005.

## Bootloaders e ferramentas

| URL | Uso |
|---|---|
| `https://github.com/ivoszbg/uniLoader` | segundo estágio, GPL-2.0; usado sem modificação |
| `https://github.com/Mollomm1/uniLoader-t510` | comparação de configuração para o T510 |
| `https://wiki.postmarketos.org/wiki/UniLoader` | opções de defconfig e cálculo de endereços |
| `https://github.com/LineageOS/android_system_tools_mkbootimg` | `mkbootimg`/`unpack_bootimg` |
| `https://github.com/dsankouski/dtbtool-exynos` | ferramenta de DTBH (não necessária com boot image v1) |
| `https://glassechidna.com.au/heimdall/` | alternativa aberta ao Odin |

## Comunidade e documentação

| URL | Nota |
|---|---|
| `https://wiki.postmarketos.org/wiki/Samsung_Exynos_7885` | tabela de status do SoC |
| `https://wiki.postmarketos.org/wiki/Samsung_Exynos_7885/Mainlining` | passo a passo com envkernel, uniLoader, mkbootimg |
| `https://wiki.postmarketos.org/wiki/Samsung_Galaxy_Tab_A_8.0_With_S_Pen_(2019)_(samsung-wisdom)` | página do aparelho |
| `https://wiki.postmarketos.org/wiki/Exynos_mainline_porting` | visão geral de SoCs Exynos |
| `https://exynos-linux.github.io/` | portal da comunidade Exynos Linux |
| `https://matrix.to/#/#exynos-arm64-mainline:envs.net` | sala de desenvolvimento 7885 |

## Documentação do kernel

- `Documentation/devicetree/bindings/` da árvore fixada: bindings usados pelos
  patches.
- `Documentation/process/submitting-patches.rst`: formato de patch e DCO.

## O que não foi verificado

- Se o HEAD de cada fork ainda compila sem os patches deste repositório.
- Se o release Samsung `SM-P205_SEA_RR` continua disponível no Open Source
  Release Center; ele é a fonte dos drivers de painel, SCSC, PMIC e áudio do
  Android.
- Se existe errata pública do Exynos 7904 sobre PSCI/suspend.
