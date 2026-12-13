# Estado do upstream (consultado em 2026-12-13)

## Revisões fixadas

| Componente | Repositório | Revisão | Licença |
|---|---|---|---|
| Kernel (base) | `MachuraHarry/linux-exynos7885`, branch `gta3xl-6.18` | `57b3b26809588cbf791cb6a1cd8d3db70b2c1fd7` | GPL-2.0 |
| DTS de referência T510 | `MachuraHarry/pmos-samsung-gta3xlwifi` | `33b6fc056a190347b12362f302cde13a60e39c73` | SPDX GPL-2.0 no arquivo; repositório sem licença |
| uniLoader | `ivoszbg/uniLoader` | `b562da46f625979f91ef2cd30242d90721d0d185` | GPL-2.0 |
| uniLoader T510 (comparação) | `Mollomm1/uniLoader-t510` | `fa9e10a215ed71aa73fc3889fac38eb04592bbf3` | GPL-2.0 |
| Kernel Samsung (consulta) | `eagerestwolf/android_kernel_samsung_wisdom`, `android-9.0` | `93039f7e7dff09de4cd8666f8f8df1b1dffce0f1` | GPL-2.0 |
| ztOS (módulos SCSC) | `madesh-ops/ztOS`, branch `m20lte-port` | `9c61302a101911d8b06f8966012032a020359b7f` | kernel GPL-2.0; repositório declara GPL-3.0; ver [THIRD-PARTY.md](THIRD-PARTY.md) |
| BusyBox | Alpine 3.25 `busybox-static-1.38.0-r9` (aarch64) | sha256 `f8bb13c6…e8bc` | GPL-2.0 |

As revisões do kernel e do uniLoader estão em `scripts/lib/env.sh`; mudá-las
exige atualizar este documento.

## Por que esta base

`[CONFIRMADO]` A árvore é Linux 6.18.65 (LTS) mais cerca de 280 patches de
Exynos7885/gta3xl. O README do port relata boot em um SM-T510 real em 2026-11-28,
com tela, touch e Wi-Fi. Isso é evidência de terceiros, em outro tablet.

| Opção | Resultado |
|---|---|
| `torvalds/linux` puro | tem SoC, pinctrl, clocks e eMMC (jackpotlte), mas **nenhum** nó USB, PHY USB ligado ao 7885, PMIC via ACPM, tela ou GPU. Sem USB não haveria shell utilizável |
| `Mollomm1/linux-exynos7885` `gta3xl` | origem dos patches, porém sobre 6.15-rc1 |
| **`gta3xl-6.18`** | mesmos patches sobre LTS, com relato de boot real |
| `HenriDellal/linux-exynos7885` | citado em documentos antigos; **não existe** (404) |

## Integrado × em revisão × fora da árvore

| Recurso | Linux mainline | Situação neste projeto |
|---|---|---|
| CPU, GIC, timer, PSCI, pinctrl, UART, I²C | sim | `exynos7885.dtsi` |
| Clocks TOP/CORE/PERI/FSYS | sim | `clk-exynos7885.c`; clocks USB de FSYS desde 2024 |
| eMMC (dw_mmc) | sim | funciona no SM-P205 |
| PHY USB 2.0 + DWC3 do 7885 | não | série de 13 patches de Dávid Virág (ago/2024) em revisão na LKML; usada aqui fora da árvore (patch 0005) |
| ACPM do 7885, reguladores S2MPU08 | não | só no fork; funcionam |
| DPU/DSIM, painel HX8279D | não | só no fork e neste projeto; funcionam |
| Mali-G71 (Panfrost) | parcial | driver mainline; domínio de energia e DVFS no fork; funciona |
| TMU, DVFS de CPU | não | só no fork; funcionam no chip previsto |
| Wi-Fi/BT SCSC, ABOX, câmeras | não | só no fork; SCSC adaptado do ztOS |
| S2MU004 (chave USB, medidor) | não | **escrito neste projeto**, `patches/linux/` e `modules/` |
| DTS do SM-P205 | não | **escrito neste projeto**, `patches/linux/` |

Não foi encontrada submissão do gta3xl às listas, nem página oficial do wisdom no
postmarketOS. O ztOS (`madesh-ops/ztOS`, Galaxy M20, também Exynos 7904) relata
que o Panfrost no G71 exige Mesa modificado.

## Política do uniLoader

As regras do uniLoader restringem o uso do código; neste projeto ele é apenas
compilado, **sem modificações**, a partir de uma configuração nossa; nada
produzido aqui deve ser enviado àquele projeto.

## Antes de enviar algo à LKML

Os patches **não** têm `Signed-off-by:`; só uma pessoa pode certificar o DCO. É
preciso rebasear em mainline, trocar o mantenedor fictício do binding e testar em
hardware. Confira a lista do kernel antes de
enviar: o estado da tabela acima é o de 2026-12-13.
