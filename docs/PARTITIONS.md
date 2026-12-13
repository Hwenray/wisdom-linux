# PARTITIONS.md — Mapa de partições (GPT)

> Levantamento feito com o Android ainda instalado. Na unidade de
> desenvolvimento o Android foi apagado e o Debian ocupa a partição `userdata`
> (rótulo `wisdom-root`); as demais partições continuam como na tabela. A GPT
> não é distribuída neste repositório.

Fonte: GPT lida de `mmcblk0`, `/dev/block/by-name`, `/proc/partitions`, `blkid`,
`df`. Disco: **61.071.326 setores utilizáveis**, GPT rev 1.0, 128 entradas,
entry size 128.

Ordem real do GPT (LBA):

| # | Nome | LBA início | LBA fim | Tamanho | FS | Device |
|---|---|---|---|---|---|---|
| 1 | `bota0` | 8192 | 16383 | 4 MiB | — | mmcblk0p1 |
| 2 | `bota1` | 16384 | 32767 | 8 MiB | — | mmcblk0p2 |
| 3 | `efs` | 32768 | 73727 | 20 MiB | ext4 | mmcblk0p3 |
| 4 | `sec_efs` | 73728 | 114687 | 20 MiB | ext4 | mmcblk0p4 |
| 5 | `cpefs` | 114688 | 131071 | 8 MiB | ext4 | mmcblk0p5 |
| 6 | `bota2` | 131072 | 147455 | 8 MiB | — | mmcblk0p6 |
| 7 | `cm` | 147456 | 163839 | 8 MiB | — | mmcblk0p7 |
| 8 | `m9kefs1` | 163840 | 172031 | 4 MiB | — | mmcblk0p8 |
| 9 | `m9kefs2` | 172032 | 180223 | 4 MiB | — | mmcblk0p9 |
| 10 | `m9kefs3` | 180224 | 188415 | 4 MiB | — | mmcblk0p10 |
| 11 | `nad_refer` | 188416 | 190463 | 1 MiB | — | mmcblk0p11 |
| 12 | `param` | 190464 | 206847 | 8 MiB | — | mmcblk0p12 |
| 13 | `up_param` | 206848 | 223231 | 8 MiB | — | mmcblk0p13 |
| 14 | `misc` | 223232 | 227327 | 2 MiB | — | mmcblk0p14 |
| **15** | **`boot`** | 227328 | 292863 | **32 MiB** | Android boot v1 | mmcblk0p15 |
| **16** | **`recovery`** | 292864 | 370687 | **38 MiB** | Android boot v1 | mmcblk0p16 |
| **17** | **`dtb`** | 370688 | 387071 | **8 MiB** | FDT (1 DTB de 90.300 B) | mmcblk0p17 |
| **18** | **`dtbo`** | 387072 | 403455 | **8 MiB** | Samsung DTBO (FDT @0x40) | mmcblk0p18 |
| 19 | `radio` | 403456 | 495615 | 45 MiB | — | mmcblk0p19 |
| 20 | `persistent` | 495616 | 496639 | 0,5 MiB | — | mmcblk0p20 |
| 21 | `steady` | 496640 | 504831 | 4 MiB | — | mmcblk0p21 |
| **22** | **`vbmeta`** | 504832 | 505855 | 0,5 MiB | AVB | mmcblk0p22 |
| 23 | `bota3` | 505856 | 506879 | 0,5 MiB | — | mmcblk0p23 |
| 24 | `reserved2` | 506880 | 507903 | 0,5 MiB | — | mmcblk0p24 |
| 25 | `system` | 507904 | 8863743 | 4080 MiB | ext4 (raiz atual) | mmcblk0p25 |
| 26 | `vendor` | 8863744 | 10289151 | 696 MiB | ext4 | mmcblk0p26 |
| 27 | `product` | 10289152 | 11141119 | 416 MiB | ext4 | mmcblk0p27 |
| 28 | `cache` | 11141120 | 11448319 | 150 MiB | ext4 | mmcblk0p28 |
| 29 | `omr` | 11448320 | 11509759 | 30 MiB | ext4 (`/metadata`) | mmcblk0p29 |
| 30 | `cp_debug` | 11509760 | 11519999 | 5 MiB | — | mmcblk0p30 |
| 31 | `nad_fw` | 11520000 | 11560959 | 20 MiB | — | mmcblk0p31 |
| 32 | `userdata` | 11560960 | 61057023 | 24.168 MiB (23,6 GiB) | ext4 | mmcblk0p32 |

Partições MMC especiais: `mmcblk0boot0`/`boot1` 4 MiB cada (não usadas pelo AP),
`mmcblk0rpmb` 16 MiB (RPMB — **não tocar**).

## Cartão microSD (mmcblk1) [C]

| Partição | Tamanho | FS | Label |
|---|---|---|---|
| `mmcblk1p1` | 512 MiB | FAT32 | `bootfs` |
| `mmcblk1p2` | 14,3 GiB | ext4 | `rootfs` |

O cartão já está preparado para o port: `bootfs` para kernel/DTB/initramfs e `rootfs`
para a distribuição. É o alvo mais seguro para a primeira raiz Linux.

## Observações

- **Não há `super`/dynamic partitions** (Android 13 aqui usa partições ext4 clássicas).
  Isso simplifica muito: sem super_empty, sem lpmetadata.
- `system` é a raiz atual (`/dev/root`, montada em `/`, 3,8 GiB usados 1,0 GiB).
- `boot` tem 32 MiB; `recovery` tem 38 MiB. O kernel stock ocupa 22,5 MiB em `boot`
  + ramdisk de 1,5 MiB — cabe um kernel mainline + initramfs com folga.
- `dtb` tem 8 MiB mas só 90.300 B são usados; `dtbo` idem (88.580 B).
- O `vbmeta` existe mas o dispositivo está em `verifiedbootstate=orange` com warranty
  bit 1: AVB **não** está em enforcement. **[C]** (`boot.img`/`recovery.img` não têm
  footer `AVB0`.)
- `radio`/`cp_debug`/`nad_fw`/`m9kefs*`/`efs`/`cpefs` são do modem/segurança:
  **não modificar**.
- `param`/`up_param` guardam variáveis lidas pelo S-Boot no boot — não alterar.

## Riscos por alvo de escrita

| Alvo | Risco | Comentário |
|---|---|---|
| `boot` | baixo/médio | reversível com Odin (stock) ou TWRP backup |
| `recovery` | baixo | idem; TWRP atual é a rede de segurança |
| `dtb` / `dtbo` | **médio/alto** | S-Boot consome antes do kernel; DTB inválido pode impedir boot |
| `vbmeta` | alto | necessário para desabilitar AVB; já feito pela comunidade |
| `system` | médio | recuperável via Odin/TWRP |
| `userdata` | baixo (dados) | apagaria dados; não autorizado |
| `efs`/`cpefs`/`radio`/`param`/bootloader | **crítico** | brick/IMEI perdido |

`wisdom-splash` grava JPEGs dentro do arquivo tar de `param` para trocar o logo
do S-Boot. É uma escrita em partição crítica: faça backup do `param` inteiro
antes e use `wisdom-splash restore` para desfazer. Se não entende o risco, não
use a ferramenta.
