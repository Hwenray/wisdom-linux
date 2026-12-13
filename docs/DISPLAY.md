# DISPLAY.md — Subsistema gráfico do SM-P205

> **Estado atual:** a tela funciona pelo driver DRM (DPU/DSIM e painel HX8279D)
> trazido pelos patches 0014 e 0015, com brilho. As seções 1 a 4 descrevem o
> levantamento do hardware; a seção 5 lista o que ainda falta. Ver
> [PROGRESS.md](PROGRESS.md).

## 1. Resumo [C]

| Item | Valor |
|---|---|
| Painel | **HX8279D** (Himax), confirmado no DT, no dmesg e no `CONFIG_EXYNOS_DECON_LCD_HX8279D_WISDOM=y` |
| Resolução | 1200 × 1920, retrato nativo (painel do tablet montado em 1200×1920) |
| Refresh | 60 Hz |
| Interface | MIPI DSI, **4 data lanes**, 1 clock lane |
| Bit depth | 24 bpp (RGB888), 32 bpp no framebuffer |
| Pixel clock | 166,4 MHz [I] (calculado dos porches) |
| DSI HS clock | 997 Mbps/lane [C] (`timing,dsi-hs-clk`) |
| Escape clock | 16 MHz [C] |
| Tamanho físico | 108 × 172 mm [C] |
| Backlight | `/sys/class/backlight/panel`, `max_brightness=306`, `type=raw` [C] |
| Framebuffer boot | `fb0`, 1200×1920, `bpp=32`, `stride=4800` [C] |
| DRM | **inexistente** no Android (`/sys/class/drm` não existe); só fbdev [C] |

## 2. Blocos de hardware [C]

| Bloco | Base | IRQ | Nota |
|---|---|---|---|
| DECON_F (controlador principal) | `0x14860000` | 144,145,146,147 | `compatible = samsung,exynos7885-decon` |
| DSIM (MIPI DSI host) | `0x14870000` | 157 | `samsung,exynos7885-dsim` |
| DPP0–3 (planos/compostor) | `0x148B0000`, `0x148B1000`, `0x148B2000`, `0x148B3000`, `0x148B4000` | 152–156 | 4 janelas |
| Display sysreg | `0x14820000` | — | `sysreg` |
| DISP SYSMMU | `0x148C0000` | 159,160 | `iommu-domain_disp` |
| MIPI PHY (M4S4) | PMU `0x11C80000` + offset `0x678` | — | `samsung,mipi-phy-dsim`, `isolation = <0x678>` |
| Pinctrl dispaud | `0x148F0000` | — | pinos DSI |
| TE (tearing effect) | `0x139B0A38` | EINT | `pinctrl hw_te_on/off` |

## 3. Sequência de power (confirmada no DT e no dmesg) [C]

```
dsim_set_panel_power_early : (vazio no board)
dsim_set_panel_power(1)    : gpio_ldo_en=1 → usleep 10 ms
                             gpio_buck_en=1 → usleep 15 ms
dsim_reset_panel           : lcd_rst=1 → 10 ms → lcd_rst=0 → 10 ms → lcd_rst=1 → 10 ms
```

Power-off:

```
lcd_rst=0 → buck_en=0 → 10 ms → ldo_en=0
```

GPIOs: `lcd_rst` = **gpg1-7**, `buck_en` = **gpg2-7**, `ldo_en` = **gpg2-6**.

Log real do suspend (módulo `lcd panel`):

```
lcd panel: dsim_panel_set_brightness: 000: 0 (0x00)
decon: decon_blank + blank_mode: 4, POWERDOWN
lcd panel: + dsim_panel_suspend: 1
lcd panel: hx8279d_exit
dsim: dsim_set_panel_power: 0
decon_board: run_list: dsim_set_panel_power_disable ... gpio: 3, regulator: 0, delay: 1
```

## 4. Framebuffer herdado do S-Boot [C]

- Endereço: `0xEC00_0000`, reservado 20 MiB (`0x1400000`)
- cmdline: `s3cfb.bootloaderfb=0xec000000`, `lcdtype=8550664`
- Conteúdo: 1200 × 1920 × 4 B = 9.216.000 B (cabe nos 20 MiB)
- O Android usa `exynos,dpu_fb_handover` para "herdar" esse framebuffer

**Consequência para o port**: é possível usar `simple-framebuffer` + `simpledrm`
apontando para `0xEC000000` e ter imagem na tela já no primeiro boot, **sem driver
DECON**. O uniLoader escreve o trigger do DECON (o port do Exynos 990 documenta o
mesmo problema). `[CONFIRMADO]` No boot 1 o simpledrm mostrou 1200x1920 com texto
nítido, antes de qualquer driver de display.

Nó `simple-framebuffer` usado:

```dts
chosen {
    #address-cells = <2>;
    #size-cells = <2>;
    framebuffer {
        compatible = "simple-framebuffer";
        reg = <0x0 0xEC000000 0x0 (1200*1920*4)>;
        width = <1200>;
        height = <1920>;
        stride = <4800>;
        format = "a8r8g8b8";
    };
};
```

## 5. O que falta no mainline

O driver DRM, o DSIM, o PHY e o painel já estão no projeto (patches 0014 e 0015)
e funcionam na unidade de desenvolvimento. O que continua aberto:

| Etapa | Estado |
|---|---|
| `simple-framebuffer` sobre `0xEC000000` | usado no primeiro boot, antes do DRM |
| Driver DRM/KMS para DECON 7885 | funciona `[CONFIRMADO]` |
| Driver DSI host (DSIM) + PHY (M4S4) | funciona `[CONFIRMADO]` |
| Painel HX8279D com a sequência do wisdom | funciona `[CONFIRMADO]` |
| Backlight por DCS `0xB8` | funciona `[CONFIRMADO]` |
| IOMMU (SYSMMU v7) para scanout com memória não contígua | não implementado; a memória é reservada e contígua |

### O que já existe de referência

- `exynos5433` (mainline): DECON + DSIM completos — melhor base de código.
- `exynos7`/`exynos5433` DSI PHY.
- Downstream Samsung 4.4 do próprio aparelho: `drivers/video/fbdev/exynos/decon/`,
  `drivers/gpu/drm/exynos/` — contém os timings e a sequência exata do HX8279D.
- `simpledrm` no mainline cobre o framebuffer herdado.

## 6. Backlight — confirmado por engenharia reversa

Recuperado por engenharia reversa do kernel stock do aparelho (o binário e a
análise não são distribuídos):

- O brilho é **DCS `0xB8 <valor>`**, não PWM e não regulador.
- `dsim_panel_set_brightness` monta na pilha `{0xB8, brightness_table[level]}` e chama
  `dsim_write_hl_data`.
- `brightness_table` (0xffffff8008b5f470) tem 256 entradas u32 monotônicas, **0 → 199**.
- Antes do brilho o driver envia `B0 04` (`SEQ_TABLE_4`) para destravar o comando.

## 7. Sequências DCS recuperadas do kernel

Tabela em `0xffffff80095f6088`, structs de 8 bytes `{cmd,val,pad[6]}`:

| offset | cmd | val |
|---|---|---|
| `+0x00` | `B0` | `00` |
| `+0x08` | `B3` | `8C` |
| `+0x10` | `B2` | `00` |
| `+0x18` | `B0` | `04` |
| `+0x20` | `B0` | `05` |
| `+0x28` | `B1` | `E5` |
| `+0x30` | `B3` | `88` |
| `+0x38` | `B8` | `00` |
| `+0x40` | `B3` | `08` |

Nomes e fluxo completos na seção 8. A tabela grande de init
(`SEQ_CMD_TABLE`, 252 pares) foi recuperada do kernel stock. Os dados brutos não
são distribuídos; a tabela abaixo resume as sequências nomeadas.

## 8. Inicialização do painel: no kernel, não no bootloader

O cruzamento do binário com a fonte do driver do fabricante mostrou:

- `dsim_panel_displayon` escreve a tabela `SEQ_CMD_TABLE` de **252 pares {cmd,val}**
  em um loop de **504 bytes** (`cmp x23, #0x1f8`).
- Os 504 bytes estão em `0x8b5fa80` e batem byte a byte com o fonte Android 9.
- O S-Boot faz apenas o **link/PHY/PLL** do DSIM
  (`dsim0 PLL is stabled in bootloader, so skip DSIM link/DPHY init`).

Fluxo completo (fonte upstream, confirmado no binário):

```
init      : TABLE_5, EOTP_DISABLE, TLPX_80NS, TABLE_0, SCREEN_OFF,
            TABLE_4, BL_00, TABLE_0, SEQ_CMD_TABLE[252], msleep(110)
displayon : TABLE_0, DISPLAY_ON, msleep(40)
suspend   : TABLE_0, DISPLAY_OFF, msleep(50), SLEEP_IN, msleep(120)
brilho    : TABLE_4, {0xB8, brightness_table[level]}
```

Sequências nomeadas (par cmd/val), extraídas do kernel stock:

| nome | cmd | val |
|---|---|---|
| `SEQ_TABLE_0` | `B0` | `00` |
| `SEQ_TABLE_4` | `B0` | `04` |
| `SEQ_TABLE_5` | `B0` | `05` |
| `SEQ_EOTP_DISABLE` | `B1` | `E5` |
| `SEQ_SLEEP_IN` | `B2` | `00` |
| `SEQ_TLPX_80NS` | `B3` | `52` |
| `SEQ_SCREEN_OFF` | `B3` | `88` |
| `SEQ_DISPLAY_OFF` | `B3` | `8C` |
| `SEQ_DISPLAY_ON` | `B3` | `08` |
| `SEQ_BL_00` | `B8` | `00` |

A tabela completa de 252 comandos foi extraída do driver stock e incorporada ao
driver do painel em `patches/linux/0014-drm-exynos7885-support-the-SM-P205-panel.patch`.
O JSON com os dados brutos não é distribuído.


