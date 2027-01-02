# Arquitetura

```
S-Boot (intocado)
  └─ partição BOOT: imagem Android v1
       └─ uniLoader (sem modificação)
            ├─ Image do kernel, com o initramfs embutido
            └─ DTB exynos7885-wisdom
                 └─ /init → BusyBox: USB serial, UART e tela
                      └─ switch_root → Debian no microSD ou na eMMC
```

| Decisão | Motivo |
|---|---|
| Base: fork exynos7885 6.18.65, commit `57b3b268` | tem USB, TMU, ACPM e S2MPU08 para este SoC; ver [UPSTREAM-STATUS.md](UPSTREAM-STATUS.md) |
| uniLoader no meio | o S-Boot aplica o DTBO stock sobre a partição DTB, e o resultado não serve ao mainline. O uniLoader ignora esse DT e entrega o nosso |
| initramfs dentro do kernel | um endereço a menos para errar; o kernel chega ao shell mesmo se a passagem de ramdisk falhar |
| DTB, DTBO, recovery e bootloader stock | Android e TWRP continuam recuperáveis |
| Distro no microSD ou na partição `userdata` | não toca nas partições de sistema; o initramfs marca a eMMC como somente leitura, exceto a partição de um sistema `wisdom-root` |

## Endereços

| Item | Endereço |
|---|---|
| S-Boot carrega a imagem | 0x80080000 |
| uniLoader se realoca | 0x87000000 |
| kernel | 0x80200000 |
| ramdisk de fachada (arquivo vazio) | 0x84000000 |

`tests/check_artifacts.py` confere que nada se sobrepõe nem invade área
reservada. A mesma combinação foi executada no QEMU (`tests/qemu-chain.sh`).

## Pesquisa do ztOS e do gta3xl

Avaliada em 2026-12-13. **Nenhuma incompatibilidade exigiu trocar a base.**

| Fonte | Versão | Uso |
|---|---|---|
| `Mollomm1/linux-exynos7885`, branch `gta3xl` (`fc00f9f`) | **6.15-rc1**, mais antiga que a nossa | referência; ACPM, TMU, S2MPU08 e FG já estão na base 6.18.65 |
| ztOS M20 (`9c61302`) | Linux 7.1 | evidência em hardware do mesmo SoC **e do mesmo S2MU004**; fonte dos módulos SCSC |

- **Já aproveitado:** os requisitos do PHY USB e o modo de reboot, cada um
  conferido contra o kernel e o DT stock do wisdom e reimplementado (patch 0005
  e DTS); os módulos SCSC de Wi-Fi/Bluetooth, adaptados ao 6.18 em
  `patches/wlbt/`.
- **Licença:** o repositório ztOS declara GPL-3.0 e o kernel é GPL-2.0-only. O
  código aproveitado foi conferido arquivo por arquivo e mantém o cabeçalho
  SPDX de origem; ver [THIRD-PARTY.md](THIRD-PARTY.md). Nada do ztOS entra aqui
  como cópia integral.
- **SCSC:** o port original é para 7.1; esta base é 6.18, e as mudanças de API
  de cfg80211 foram retroportadas em `patches/wlbt/`.
- **Valores do M20 não servem aqui:** `tx_vref` (0xd lá, 0xf aqui), tabelas
  ASV/DVFS (por chip), painel e backlight.

## O que o initramfs faz

1. Monta `devtmpfs`, `proc` e `sys`; sobe o gadget USB serial e o console na
   tela.
2. Deixa a eMMC somente leitura, com exceção de uma partição `wisdom-root`: se
   a montagem ro falhar por ext4 sujo, permite uma única montagem rw para
   replay do journal e remonta ro; se nenhuma partição aparecer, faz
   unbind/bind do controlador `13500000.mmc` uma vez (ver `3bf9a2b`).
3. Se houver um sistema no cartão ou na eMMC, faz `switch_root`; caso contrário,
   fica no shell de diagnóstico.
4. Arma o guarda de temperatura e o retorno automático ao recovery após panic,
   CPU travada ou tempo sem shell.

Detalhes de operação em [BOOT-STRATEGY.md](BOOT-STRATEGY.md) e
[RECOVERY.md](RECOVERY.md).
