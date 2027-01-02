# Device Tree do SM-P205

O DTS usado pelo mainline está em `patches/linux/`
(`0003`, `0004`, `0007`–`0012`, `0015`, `0017`, `0018`), no caminho do kernel
`arch/arm64/boot/dts/exynos/`:

| Arquivo | Uso |
|---|---|
| `exynos7885-wisdom.dts` | primeiro boot: o mínimo para chegar ao shell |
| `exynos7885-wisdom-sd.dts` | segundo estágio: inclui o anterior e liga o microSD |

> O cabeçalho do DTS no patch 0004 ainda cita `docs/DEVICE-TREE-PORT.md`, o nome
> antigo deste documento. O conteúdo foi unificado aqui, sem alterar o patch.

Os DTS e DTB extraídos do aparelho **não são distribuídos**; as seções abaixo
resumem o que foi aprendido com eles.

## 1. Formato Samsung dos arquivos `dtb`/`dtbo`

Ambos começam com um header Samsung de 0x40 bytes cujo `magic` é `0xD7B7AB1E`
(little-endian no arquivo: `1e ab b7 d7`). O FDT começa em **0x40**. `fdt.py
--scan` encontra apenas **1** FDT em cada partição; o resto dos 8 MiB é
padding/zeros. `[CONFIRMADO]`

Header do `dtbo` (offset 0, 0x40 bytes) `[CONFIRMADO]`:

```
d7b7ab1e 00015a44 00000020 00000020 00000001 00000020 00000008 00000000
0000015a 04000000 40000000 00000000 00000000 00000003 000000ff 00000000
```

Interpretação provável: magic, tamanho total (`0x15A44` = 88.644), offsets de
tabela, versão, tamanho do FDT, contagem. `[HIPÓTESE]` — não usado no port (o
kernel recebe FDT puro).

## 2. DTB base — estrutura

Raiz:

```dts
/ {
    compatible = "samsung,armv8", "samsung,exynos7885";
    #address-cells = <2>; #size-cells = <1>;
    ...
}
```

144 nós de primeiro nível, incluindo:

- `cpus` (8 CPUs, `enable-method = "psci"`), `psci`, `timer`,
  `interrupt-controller` (GIC-400)
- `clock-controller` + `ect`, `devfreq_*`, `exynos-dm`
- `pinctrl@11CB0000`, `pinctrl@13430000`, `pinctrl@139B0000`, `pinctrl@148F0000`
- `dwmmc0@13500000`, `dwmmc1@13510000`, `dwmmc2@13550000`
- `usb@13600000` + `dwc3`, `phy@135D0000`
- `dsim@0x14870000`, `decon_f@0x14860000`, `dpp@0x148B1000..4000`,
  `disp_ss@0x14820000`
- `abox@0x14A50000`, `abox_gic@0x14AF0000`, `sysmmu_abox@14A30000`
- `scsc_wifibt@120c0000`, `mcu_ipc@12080000`, `mcu_ipc@120D0000`, `acpm*`
- `mali@11500000`, `mfc0@12C30000`, `smfc@12C00000`, `scaler@12C10000`,
  `fimg2d@12C20000`
- `fimc_is@14450000`, `fimc_is_sensor@1440..1443`, `phy_isp_csis0..3`
- `usi@10032000/4/8`, `speedy@11CE0000`, `adc@120A0000`, `pwm@13970000`,
  `rtc@11C90000`, `watchdog@10060000`, `chipid@10000000`, `ITMON@0`,
  `exynos-pmu`
- `thermal-zones` (BIG, LITTLE, G3D, ac, battery), `BIG@10070000`,
  `LITTLE@10070000`, `G3D@10074000`
- `reserved-memory` (13 nós, ver [MEMORY-MAP.md](MEMORY-MAP.md))
- `memory@80000000`, `memory@C0000000`, `memory@880000000`
- `__symbols__` (tabela phandle/nome, útil para resolver referências)

## 3. Overlay do SM-P205

Raiz: `compatible = "samsung,WISDOM SEA OPEN 01", "samsung,EXYNOS7904"`.
52 nós de primeiro nível, todos `fragment@N/__overlay__/...`:

| Fragmento | Conteúdo |
|---|---|
| `fragment@0` | `abox_rmem`, `video_frame` |
| `fragment@modemif` | `mif_pdata`, `shmem@F6E00000` |
| `fragment@3` | `modem_if`, `cp_ram_logging` |
| `fragment@battery` | `battery`, `s2mu004-charger` |
| `fragment@5` | `s2mu004-fuelgauge@3B`, `usbpd-s2mu004@3C` |
| `fragment@motor` | `sec_vib` |
| `fragment@camera` | módulos 4HA (traseira) e 5E9 (frontal) |
| `fragment@11`, `@12` | `fimc-is-5e9@2d`, `fimc-is-4ha@10` |
| `fragment@13` | `rear_eeprom@B0`, `fimc-is-actuator@18` (DW9808) |
| `fragment@model` | `oscclk`, `firmware/android` (vbmeta/fstab), `secgpio_dvs`, `cod3035x@03` |

`[CONFIRMADO]` Este é o overlay da revisão 5 do SM-P205
(`androidboot.dtbo_idx=0`, `androidboot.revision=5`).

## 4. DT em execução

178 nós de primeiro nível. Diferenças relevantes em relação ao base:

- `decon_board_hx8279d` e `hx8279d` (painel) presentes
- `sound` (machine driver `samsung,exynos7885-cod3035`) com todo o roteamento
  ASoC
- `s2mpu08mfd@00/regulators` com BUCK1–8 e LDO1–37
- `battery`, `battery_params`, `cable-info`, `but_zones`, `pdic-manager`
- `gpio_keys` (gpa1-5/6/7), `flip_cover`, `hall`
- `i2c@19` (GPIO I²C para o sensor de luz)
- `usim_det`, `muic`, `usb_notifier`, `sec_detect_conn`
- `firmware/android/{vbmeta,fstab/vendor,fstab/product}` (para o Android)

### Painel (nó `hx8279d`) `[CONFIRMADO]`

```dts
hx8279d {
    resolution = <1200 1920>;        /* 0x4B0 0x780 */
    size = <108 172>;                /* mm */
    timing,refresh = <60>;
    timing,dsi-hs-clk = <997>;       /* Mbps por lane */
    timing,dsi-escape-clk = <16>;    /* MHz */
    timing,pms = <4 307 1>;          /* PLL PMS */
    timing,h-porch = <40 168 10>;    /* hfp hbp hsw */
    timing,v-porch = <14 18 4>;      /* vfp vbp vsw */
    data_lane = <4>;
    clklane_onoff = <1>;
    vt_compensation = <708>;
    decon_board = <&decon_board_hx8279d>;
};
```

Conferência aritmética `[INFERIDO]`:
`(1200+40+168+10) × (1920+14+18+4) × 60 = 166,4 MHz` pixel clock;
`166,4 MHz × 24 bpp / 4 lanes = 998 Mbps` → coerente com `dsi-hs-clk = 997`.

### `decon_board_hx8279d` `[CONFIRMADO]`

```dts
decon_board_hx8279d {
    gpio_buck_en = <&gpg2 7 0>;
    gpio_ldo_en  = <&gpg2 6 0>;
    gpio_lcd_rst = <&gpg1 7 0>;
    dsim_set_panel_power_enable  { type = gpio_high ldo_en; 10ms; gpio_high buck_en; 15ms; }
    dsim_set_panel_power_disable { type = gpio_low lcd_rst; gpio_low buck_en; 10ms; gpio_low ldo_en; }
    dsim_reset_panel             { lcd_rst high 10ms; low 10ms; high 10ms; }
};
```

## 5. O DTS do mainline

`[CONFIRMADO]` Compila com DTC e é usado em boot. A origem de cada valor:

| Nó | Valor | Evidência |
|---|---|---|
| `memory@80000000` | 3 bancos | DT vivo e `last_kmsg` |
| `framebuffer@ec000000` | 1200×1920, x8r8g8b8 | `bootloaderfb`, fbdev stock; formato `[INFERIDO]` do T510 |
| `gpio-keys` | gpa1-5/6/7 | DT vivo |
| `pmic@3d` (i2c_1) | S2MU004 | DT vivo |
| chave USB | `0xc7` = 0x13, `0xca` = 0x24 | `s2mu004-muic.c/.h` do fabricante |
| `mmc_0` | timings | DT vivo `<3 0 4 0>`/`<3 0 4 2>`/`<1 0 2 0>`, convertidos à forma mainline como no T510 |
| `ramoops@91500000` | 0x8000 | `last_kmsg`: "attached 0x8000@0x91500000" |
| `sec-logs` | 0x91200000–0x91700000 | `exynos-snapshot` e `sec_debug` no `last_kmsg` |
| `firmware@e0000000` | 0xd00000 | tabela memreserve do DTB |
| `ect@90000000` | 0x19000 | nó `/ect` |
| demais reservas | — | `reserved-memory` do DT vivo |
| `reboot-mode` | 0x80c, 0x12345674 | `sec_reboot()` em `vmlinux.elf` |
| tuning USB (patch 0005) | tx_vref 0xf, pre_emp 3, res 3, rise 3, hsxv 3, fsls 3, sqrx 7, otg 2, compdis 7 | `hs_tune` do DTBO, coluna 0 = device |
| `vmmc_sd` (estágio SD) | 3,0 V | LDO35 min = max = 0x2dc6c0 |

### Decisões

- **Desativados no primeiro boot:** DPU, DSIM, GPU, ABOX, câmeras, touch, caneta,
  sensores, carregador, Type-C, Wi-Fi/BT e modem. O touch danificado não
  participa do boot. Os overlays ligam cada grupo depois.
- **`clk_ignore_unused pd_ignore_unused`:** não desligar o que mantém a tela
  acesa.
- **`dr_mode = "peripheral"`:** sem driver Type-C, o papel USB é fixo. Nenhum
  VBUS é gerado.
- **Quirks do DWC3 (`dis_u2_susphy`, `dis_u3_susphy`, `dis_enblslpm`):** o driver
  stock limpa SUSPHY e ENBLSLPM do PHY USB2; o ztOS relata que no M20 o PC não
  lia os descritores sem isso.
- **`reboot-mode` em INFORM3 (PMU+0x80c):** offset e valores confirmados por
  desmontagem de `sec_reboot()` no kernel stock. `reboot` comum pede recovery de
  propósito. O nó herdado do `.dtsi` (0x810) não é o que o kernel stock usa.
- **`mode-unexpected` (patch 0006):** grava recovery em INFORM3 já na
  inicialização, para cobrir panic.
- **`reg_usb_dummy`:** representa trilhas ligadas pelo S-Boot; não controla nada.
- **Watchdog (`10060000`, SPI 233):** existe no DT stock e não no `.dtsi`; não é
  usado. `[CONFIRMADO]` O S-Boot não o deixa armado.
- **Modem:** as regiões são reservadas, mas o processador de modem não é
  iniciado.

### S2MU004: por que um patch

`[CONFIRMADO]` O log do S-Boot mostra `MAN_SW[0x00]`: D+/D− abertos. Sem fechar
essa chave o PC nunca enxerga o gadget. O patch 0002 amplia o driver S2MU005 do
fork para o S2MU004, altera só os bits 7:2 do registrador `0xca` e preserva os
bits 1:0 (carregador e JIG). O pai usa `simple-mfd-i2c`, que não escreve nada no
carregador.

## 6. Bindings downstream × mainline

| Bloco | Compatible downstream | Equivalente mainline | Situação |
|---|---|---|---|
| pinctrl | `samsung,exynos7885-pinctrl` | idêntico (já upstream) | ✅ |
| clock | `samsung,exynos7885-cmu-*` | `clk-exynos7885.c` upstream | parcial |
| UART | `samsung,exynos-uart` | `samsung,exynos5433-uart` | usar fallback |
| I²C | `samsung,exynos-i2c` | `samsung,s3c2440-i2c` | fallback |
| HSI2C | `samsung,exynos5-hsi2c` | mesmo driver | existe, sem binding 7885 testado |
| eMMC | `samsung,exynos-dw-mshc` | `samsung,exynos7-dw-mshc-smu` | fallback compatível |
| USB | `samsung,exynos-dwusb` + `synopsys,dwc3` | `snps,dwc3` + glue `dwc3-exynos` | resolvido no patch 0005 |
| DECON | `samsung,exynos7885-decon` | **não existe** | driver novo (patches 0014/0015) |
| DSIM | `samsung,exynos7885-dsim` | **não existe** | driver novo (patches 0014/0015) |
| Painel | `hx8279d` (driver próprio, sem compatible padrão) | `panel-simple` exige timing estático | driver novo (patch 0014) |
| PMIC | `samsung,s2mpu08mfd` | **não existe** | no fork (reguladores via ACPM) |
| Charger/MUIC | `samsung,s2mu004-charger/muic` | **não existe** | chave USB no patch 0002; `wisdom-charger` no fork SM-P200 (ver P200.md §USB) |
| Codec | `codec,cod3035x` | **não existe** | driver novo (base fixada) |
| Amp | `nxp,tfa98xx` | **não existe** | `wisdom-amp`, potência limitada |
| ABOX | `samsung,abox` | **não existe** | base fixada |
| Mali | `arm,mali-midgard`/`arm,mali-bifrost` | `panfrost` | usar `arm,mali-bifrost` |
| SCSC | `samsung,scsc_wifibt` | **não existe** | ztOS + `patches/wlbt/` |
| Thermal | `samsung,exynos-tmu` (downstream) | `samsung,exynos5433-tmu` | adaptado na base |
| IOMMU | `samsung,exynos-sysmmu` | `samsung,exynos-sysmmu` (v7) | binding sem 7885 |

## 7. Inspecionar o seu próprio dump

`scripts/fdt.py` e `scripts/dtshow.py` não precisam de `dtc`:

```sh
python3 scripts/fdt.py /caminho/do/seu/wisdom.dtb \
    -o device-tree-live.dts --json device-tree-live.json
python3 scripts/dtshow.py device-tree-live.json dwmmc0@13500000
```

`fdt.py --scan` encontra o FDT dentro do header Samsung; `--list` mostra os nós
de primeiro nível. Não distribua o DTB extraído: ele é do seu aparelho.
