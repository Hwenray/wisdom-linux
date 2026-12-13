# MEMORY-MAP.md — Mapa de memória do SM-P205

> Levantamento do kernel stock. O DT mainline reserva as mesmas faixas; ver
> [DEVICE-TREE.md](DEVICE-TREE.md). Falta neste mapa o `memreserve` de
> `0xE0000000` + `0xD00000` (13 MiB) do fabricante, de uso `DESCONHECIDO`; ele é
> reservado no DTS do projeto.

Fonte: `/proc/iomem`, `/proc/meminfo`, `/proc/vmallocinfo`, DTS downstream
(`reserved-memory`, `memory@*`) e o log de boot.

---

## 1. Bancos de RAM [C]

| Banco | Início | Fim | Tamanho | Nota |
|---|---|---|---|---|
| 0 | `0x8000_0000` | `0xBD4F_FFFF` | `0x3D50_0000` (981 MiB) | primeiro banco, contém kernel |
| 1 | `0xC000_0000` | `0xFFFF_FFFF` | `0x4000_0000` (1 GiB) | segundo banco |
| 2 | `0x8_8000_0000` | `0x8_BFFF_FFFF` | `0x4000_0000` (1 GiB) | banco alto (LPDDR4X) |

Total endereçável: 3.176.136.704 B = **3.101.696 KiB** (reportado pelo kernel).
`MemTotal` visível ao Android: 2.854.156 KiB.
Kernel em execução vê `Memory: 2621980K/3101696K available (307684K reserved, 172032K cma-reserved)`.

## 2. Regiões reservadas fixas (Device Tree) [C]

| Nó | Endereço | Tamanho | Compatible | Uso |
|---|---|---|---|---|
| `sec_debug_magic` | `0x8000_0000` | 4 KiB | `exynos,sec_debug_magic` | magic do sec_debug |
| `tima_region` | `0xB800_0000` | 2 MiB | `removed-dma-pool` | TIMA/TEE log |
| `seclog_mem` | `0xC000_0000` | 512 KiB | `exynos,seclog` | log de segurança |
| `wifibt_if` | `0xE900_0000` | 4 MiB | `exynos,wifibt_if` | memória compartilhada SCSC WLBT |
| `abox_rmem` | `0xE940_0000` | 4 MiB | `exynos,abox_rmem` | SRAM/DSP de áudio |
| `framebuffer` | `0xEC00_0000` | 20 MiB | `exynos,dpu_fb_handover` | **framebuffer herdado do S-Boot** |
| `modem_if` | `0xF540_0000` | 120 MiB | `exynos,modem_if` | modem SS310AP |
| `cp_ram_logging` | `0xFCC0_0000` | 32 MiB | `exynos,cp_ram_logging` | log do CP |
| `gnss_if` | `0xFFC0_0000` | 4 MiB | `exynos,gnss_if` | GNSS |
| `btabox_rmem` | `0x8_BB40_0000` | 4 MiB | `exynos,btabox_rmem` | ABOX do Bluetooth |

> `btabox_rmem` não tem `reg` no DTS base; o endereço vem do log do driver
> (`platform->btaboxmem_start 0x8bb400000 size 0x400000`). **[C]**

## 3. Pools ION / CMA [C]

| Nó | Tamanho | Tipo |
|---|---|---|
| `crypto` | 32 MiB | ion, reusable |
| `video_stream` | 76 MiB (`0x4C0_0000`) | ion, secure, alloc-range a partir de `0x8000_0000` |
| `video_frame` | 40 MiB (`0x280_0000`) | ion, secure |
| CMA total | **172.032 KiB (168 MiB)** | `CmaTotal` |

`cma: Reserved 20 MiB at 0x8ba000000` = `CONFIG_CMA_SIZE_MBYTES=20` (heap padrão).
Os pools ION são servidos por CMA: **20 + 32 + 76 + 40 = 168 MiB = 172.032 KiB**,
exatamente o `CmaTotal`. **[C]** (aritmética fecha)

## 4. Área de depuração do bootloader (`sec_debug`) [C, do cmdline]

```
ess_setup        = 0x9120_0000
sec_avc_log      = 0x40000 @ 0x9150_a000
sec_tsp_log      = 0x40000 @ 0x9154_c000
sec_summary_log  = 0x10000 @ 0x9158_e000
sec_debug.base   = 0x100000 @ 0x915a_0000
auto_summary_log = 0x10000 @ 0x916a_2000
```

`console=ram`: o console do bootloader/kernel vive nessa janela. Em mainline, **não
sobrescrever** `0x9120_0000`–`0x9170_0000` se quiser preservar `last_kmsg` para debug.

## 5. Endereços de carga do boot [C]

| Item | Endereço |
|---|---|
| Kernel (`kernel_addr`) | `0x1000_8000` |
| Tags (`tags_addr`) | `0x1000_0100` |
| Ramdisk (`ramdisk_addr`) | `0x1100_0000` |
| Second (`second_addr`) | `0x10F0_0000` |
| `kaslr_region` (cmdline) | `0x1000 @ 0x8000_1000` |
| `vmalloc` | 384 MiB |
| Framebuffer herdado | `0xEC00_0000` (20 MiB, 1200×1920×4 = 9.216.000 B usados) |

> Se o kernel for carregado em `0x8008_0000` (text_offset `0x80000` sobre `0x8000_0000`),
> colide com `sec_debug_magic` (4 KiB em `0x8000_0000`)? Não: o magic ocupa apenas a
> primeira página; o `Image` começa em `0x8008_0000`. Ainda assim, em mainline é mais
> seguro reservar `0x8000_0000`+4K como `no-map`. **[I]**

## 6. MMIO importante (ver HARDWARE.md para a tabela completa) [C]

```
1000_0000  chipid            11C8_0000  PMU
1004_0000  MCT               11CB_0000  pinctrl alive
1006_0000  watchdog          120C_0000  SCSC WLBT MIF
1150_0000  Mali G3D          120E_0000  SCSC M4
1230_1000  GIC-400           1350_0000  dwmmc0 (eMMC)
1343_0000  pinctrl fsys      1355_0000  dwmmc2 (SD)
1360_0000  dwc3              135D_0000  USB PHY
1380_0000  UART0             139B_0000  pinctrl top
1382_0000  UART2 (console)   1486_0000  DECON
1487_0000  DSIM              148B_0000  DPP
148F_0000  pinctrl dispaud   14A5_0000  ABOX
14AF_0000  ABOX GIC          14AF_1000  GICD do ABOX (alias)
1700_0000  devfreq/DM        1007_0000  TMU (BIG), 1007_4000 TMU (G3D)
```

## 7. IOMMU [C]

| Instância | Base | Domínio |
|---|---|---|
| `12C5_0000` | MFC/scaler | `iommu-domain_mfcmscl` |
| `1454_0000` | ISP | `iommu-domain_is` |
| `1473_0000`, `1476_0000` | CAM | `iommu-domain_is` |
| `148C_0000` | display | `iommu-domain_disp` |
| `14A3_0000` | ABOX | `iommu-domain_aud` |

Versão do driver downstream: SYSMMU 7.2.0. Mainline: `exynos-sysmmu` não cobre 7885
(não há binding para este SoC); o controlador é SYSMMU v7 com TLB property em
`sysmmu,tlb_property`. **[C]**

## 8. Observações para o port

1. O DTB mainline deve declarar **exatamente** os três bancos, senão o kernel não vê 3 GiB.
2. Reservar `framebuffer` como `no-map` mantém a tela acesa pelo S-Boot (útil no primeiro boot).
3. Reservar `modem_if`, `cp_ram_logging`, `gnss_if`, `tima_region`, `seclog_mem`,
   `wifibt_if`, `abox_rmem`, `btabox_rmem` evita que o kernel escreva em memória do CP/DSP
   e provoque reset silencioso. **[I, forte]**
4. `vmalloc=384m` é do kernel stock; mainline usa o default (32 MiB é pouco para 3 GiB —
   preferir `vmalloc=384m` também no cmdline).
