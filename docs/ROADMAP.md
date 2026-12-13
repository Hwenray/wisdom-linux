# Roteiro

Cada estágio só começa quando o anterior tem evidência em hardware. O que já foi
feito está em [PROGRESS.md](PROGRESS.md).

## Feito

1. **Shell nativo** (`boot-wisdom`): tela, USB serial, eMMC visível, ramoops.
2. **Rootfs no microSD** (`boot-wisdom-sd`): LDO35/LDO2 por ACPM; `switch_root`
   para a partição do cartão. Junto, só leitura: TMU e medidor de bateria.
3. **Tela e GPU**: painel HX8279D com driver próprio, DPU/DSIM, brilho, Panfrost.
4. **Rede**: SCSC (firmware → WLAN → Bluetooth) a partir do ztOS.
5. **Desempenho**: cpufreq e GPU, com as tabelas ASV desta unidade e throttling
   ativo.
6. **Áudio, câmeras, caneta, sensores, vibração**: com as ressalvas de
   [DRIVER-STATUS.md](DRIVER-STATUS.md).

## A seguir, por ordem de retorno

1. **Carregador**: driver de carga com limite de corrente e leitura de
   temperatura. É o item de segurança mais importante em aberto.
2. **Suspensão**: depende de fazer uma CPU voltar de offline e do
   `exynos-powermode` do 7885.
3. **Touch**: validar o driver Zinitix num aparelho com o painel bom.
4. **ISP das câmeras**: fotos normais em vez de RAW.
5. **Vídeo por hardware**: driver do MFC e IOMMU v7.
6. **Sensores restantes**: proximidade SX9330, leitura do VEML3328.
7. **Tabelas ASV dos outros grupos**, para o DVFS deixar de ser exclusivo desta
   unidade.

## Fora de escopo

Modem (Shannon) e GNSS. A memória é reservada para não derrubar o processador de
modem, mas não há driver nem stack.

## Rootfs

Qualquer distro ARM64 sem kernel próprio serve: Debian primeiro (simples e
estável); depois Alpine, Arch Linux ARM, postmarketOS, Ubuntu e Kali. O cartão
tem uma partição FAT (`bootfs`) e uma ext4 (`rootfs`); a eMMC pode receber o
sistema na partição `userdata`.

## Quando reavaliar a base do kernel

O SCSC do ztOS é escrito para 7.1. Se o custo de manter o retroport para 6.18
crescer, comparar com o de levar os patches deste projeto para 7.1. A decisão é
registrada em [ARCHITECTURE.md](ARCHITECTURE.md).
