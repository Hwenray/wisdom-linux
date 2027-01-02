# Roteiro (histórico SM-P205, 2026-12-13)

> **Documento histórico.** Para o estado atual do SM-P200 consulte
> [P200.md](P200.md) e `wisdom-rootfs/docs/DAILY-USE.md` §0. Vários itens de
> "A seguir" já foram resolvidos no fork SM-P200 e estão marcados abaixo.

Cada estágio só começa quando o anterior tem evidência em hardware. O que já foi
feito no bring-up inicial está em [PROGRESS.md](PROGRESS.md).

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

1. **[RESOLVIDO no SM-P200] Carregador**: `wisdom-charger` implementa carga,
   limite de corrente, boost OTG 5 V e PD sink; ver [P200.md](P200.md) §USB.
2. **[ABERTO / não recomendado] Suspensão**: depende de fazer uma CPU voltar de
   offline e do `exynos-powermode` do 7885; `CONFIG_SUSPEND=n` no SM-P200.
3. **[RESOLVIDO no SM-P200] Touch**: painel Zinitix validado; ver
   [P200.md](P200.md).
4. **[NÃO FEITO] ISP das câmeras**: fora do escopo do perfil do SM-P200; fotos
   via `wisdom-camera` (RAW BA10 GRBG + demosaic/AE/AWB por software).
5. **[PARCIAL no SM-P200] Vídeo por hardware**: MFC v11.2 funcional em
   `v4l2m2m-copy` (H.264 / HEVC 8-bit, sem IOMMU/SysMMU); codificação e 10-bit
   indisponíveis. Ver [P200.md](P200.md).
6. **[PARCIAL no SM-P200] Sensores**: VEML3328 (`wisdom-light`) → auto-brilho
   Phosh; LIS2DS12 → auto-rotação; proximidade SX9330 segue sem driver.
7. **[ABERTO] Tabelas ASV dos outros grupos**, para o DVFS deixar de ser
   exclusivo desta unidade (`wisdom-dvfs` recusa outros chips por segurança).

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
