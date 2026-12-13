# Bloqueios e lacunas

O que impede o próximo passo, com o que já se sabe e o que falta descobrir. O
estado do que funciona está em [PROGRESS.md](PROGRESS.md).

## Abertos

| Item | Situação |
|---|---|
| Região `0xE0000000` + 13 MiB (`/memreserve/` do fabricante) | uso `DESCONHECIDO`; reservada no DTS para não ser sobrescrita |
| CPU desligada não volta | `[CONFIRMADO]` a CPU7, posta offline, não retornou ("failed to come online"); só o reinício a recupera. Por isso kexec e suspensão não são seguros hoje |
| Suspensão | não implementada; exige `exynos-powermode` + PMU do 7885, e antes disso a CPU precisa voltar de offline |
| Carregador | sem driver; corrente e tensão ficam como o S-Boot deixou |
| Proteção do alto-falante | o algoritmo do DSP do fabricante não existe no `wisdom-amp`; a potência é limitada por hardware |
| Entrada no modo download por teclas | `[CONFIRMADO]` por `adb reboot download`; por teclas, não confirmada nesta unidade |
| Touch | painel da unidade de desenvolvimento fisicamente danificado; o driver existe, mas o dedo não foi validado |
| ISP das câmeras | só quadros RAW; falta o ISP para fotos normais |
| IOMMU (SYSMMU v7) | sem driver mainline para display, MFC, ISP e ABOX |
| Decodificação de vídeo | o MFC não é utilizável; vídeo em software |
| Proximidade SX9330 | sem driver |
| Modem e GNSS | fora de escopo; memória reservada |

## Lacunas de dados

| # | Lacuna | Como resolver |
|---|---|---|
| 1 | Init do painel feito pelo S-Boot | exige analisar o bootloader (não autorizado neste projeto) |
| 2 | Offsets de PMU/wakeup do 7885 para suspensão | ler `exynos-powermode` do kernel stock |
| 3 | Diferenças 7904 × 7885 no ISP e nos clocks | comparar os dois DTS downstream |
| 4 | Consumo máximo seguro do PMIC em carga | medir com instrumento e o driver stock como referência |
| 5 | Tabelas ASV dos outros grupos | colher em unidades com outros chips; o `wisdom-dvfs` as recusa por segurança |

## Correções a dados antigos

Estas correções já foram aplicadas nos documentos deste repositório; ficam
registradas para quem encontrar os relatórios antigos.

| Onde | Correção |
|---|---|
| Cabeçalho do boot.img | os endereços dele são ignorados pelo uniLoader: kernel em `0x80080000`, ramdisk em `0x89000000`, DTB em `0x8a000000` |
| Mapa de memória | falta o `memreserve` de `0xE0000000`/`0xD00000` |
| DTS antigo e relatórios | IRQs na numeração GIC+32; no DT mainline, subtrair 32 (TMU 263 → SPI 231) |
| Relatórios de pesquisa | `EXYNOS_ACPM`, `EXYNOS_TMU` e os nós sugeridos têm outros nomes na base fixada, que já os inclui |
| Relatório do medidor | o driver S2MU005 da base não é somente leitura; ver [DRIVER-STATUS.md](DRIVER-STATUS.md) |
| Documento antigo de regras | o repositório `HenriDellal/linux-exynos7885` citado não existe (404); a base usada é `MachuraHarry/linux-exynos7885` |
