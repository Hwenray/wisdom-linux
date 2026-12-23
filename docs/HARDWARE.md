# HARDWARE.md — Inventário de hardware do SM-P205 (`wisdom`)

> **Levantamento feito antes do bring-up.** As fontes originais (coletas de
> `sysfs`, `last_kmsg` e dumps do aparelho) não são distribuídas neste
> repositório. Onde este documento divergir de [PROGRESS.md](PROGRESS.md) ou de
> [DRIVER-STATUS.md](DRIVER-STATUS.md), vale o estado atual. A marcação **[C]**
> equivale a `[CONFIRMADO]`, **[I]** a `[INFERIDO]` e **[H]** a `[HIPÓTESE]`.

Fonte: coletas de `sysfs`/`proc` do aparelho, DTS downstream e GPT.

---

## 1. SoC

| Item | Valor |
|---|---|
| Nome comercial | Samsung Exynos 7904 **[C]** (`ro.soc.model`) |
| Identificação interna | `EXYNOS7885 CPU_REV[0x2]` **[C]** (`exynos-chipid 10000000.chipid`) |
| S-Boot | `EXYNOS7885 EVT 0.2 (Base on ARM CortexA50)` **[C]** |
| Compatible do DTS | `samsung,armv8`, `samsung,exynos7885` **[C]** |
| AArch64, 8 cores | 6× Cortex-A53 (`0x410fd034`) + 2× Cortex-A73 (`0x410fd092`) **[C]** |
| Clusters | cluster0 = cpu0–5 (A53), cluster1 = cpu6–7 (A73) **[C]** |
| PSCI | v0.1, `method=smc`, IDs legados `0xc4000001/0x84000002/0xc4000003` **[C]** |
| SMCCC | 0x1 **[C]** |
| EL3 | presente (`Load Secure Payload done`, `EL3 Monitor information`) **[C]** |
| Processo | 14 nm FinFET **[I]** (documentação Samsung) |

### 1.1 Frequências (OPP tables em uso) [C]

Cluster LITTLE (policy0, cpu0–5), driver `exynos_cpufreq`:
`1586000 1482000 1352000 1248000 1144000 1014000 902000 839000 757000 676000 546000 449000` kHz

Cluster BIG (policy6, cpu6–7):
`1768000 1664000 1560000 1352000 1144000 936000` kHz

Governors disponíveis: `userspace interactive performance`. Em uso: `interactive`.
Latência de transição reportada: 100000 µs.

> Nota: o kernel loga tabelas ECT maiores (CL0 até 2392 MHz, CL1 até 2002 MHz), mas a
> tabela efetivamente exposta ao cpufreq neste aparelho termina em 1586/1768 MHz. **[C]**

### 1.2 CPU idle

`/sys/devices/system/cpu/cpuidle` existe; estados e latências estão em
Os estados de CPU idle estão documentados no levantamento do kernel stock.
Driver: `CONFIG_ARM64_EXYNOS_CPUIDLE=y` **[C]**.
Mainline: cpuidle Exynos 7885 **não** existe (só 4210/5420/5433/7). **[C]** via árvore mainline.

### 1.3 Memória LPDDR4X

3 GiB em 3 bancos (ver `MEMORY_MAP.md`). `androidboot.dram_info=01,06,01,3G`,
`sec_debug.lpddr4_size=3`. **[C]**

---

## 2. Mapa de barramentos (principais)

| Bloco | Base | IRQ (GIC SPI) | Driver downstream |
|---|---|---|---|
| GIC-400 (AP) | `0x12301000` (dist), `0x12302000` (cpuif) | — | `irq-gic` |
| MCT (timer) | `0x10040000` **[I]** | 266(comp),270–277(tick) | `exynos-mct` |
| Watchdog | `0x10060000` | 265 | `s3c2410-wdt` |
| ChipID | `0x10000000` | — | `exynos-chipid` |
| PMU (syscon) | `0x11C80000` | — | `exynos-pmu` |
| ADC | `0x120A0000` | 92 | `exynos-adc` |
| pinctrl alive | `0x11CB0000` | 130 (wakeup-eint) | `samsung-pinctrl` |
| pinctrl fsys | `0x13430000` | 182 | `samsung-pinctrl` |
| pinctrl top | `0x139B0000` | 298 | `samsung-pinctrl` |
| pinctrl dispaud | `0x148F0000` | — | `samsung-pinctrl` |
| eMMC (dwmmc0) | `0x13500000` (+`0x13508000` cmdq) | 178 | `dwmmc_exynos` |
| SD (dwmmc2) | `0x13550000` | 179 | `dwmmc_exynos` |
| USB3 DRD (dwc3) | `0x13600000` | 167 | `dwc3` / `exynos-dwc3` |
| USB PHY | `0x135D0000`, `0x135E0000`, `0x135F0000` | — | `phy_exynos_usbdrd` |
| UART0 | `0x13800000` | — | `samsung-uart` |
| UART1 | `0x13810000` | — | `samsung-uart` |
| UART2 (console) | `0x13820000` | — | `samsung-uart` |
| I²C0..6 | `0x13830000`–`0x13890000` | 280–286 | `s3c-i2c` |
| HSI2C0..5 | `0x138A0000`–`0x138C0000`, `0x13980000`, `0x13990000` | 289–291, 307, 308 | `exynos5-hsi2c` |
| Speedy (I²C alta velocidade p/ PMIC) | `0x11CE0000` | 66 | `exynos-speedy` |
| PWM | `0x13970000` | — | `samsung-pwm` |
| SCSC WLBT (MIF) | `0x120C0000` (+`0x120E0000` M4) | 89, 318 | `scsc_wlbt` |
| DECON_F | `0x14860000` | 144–147 | `exynos-decon` |
| DSIM | `0x14870000` | 157 | `exynos-dsim` |
| DPP0–3 | `0x148B0000`–`0x148B4000` | 152–156 | `exynos-dpp` |
| DISP sysreg | `0x14820000` | — | `sysreg` |
| ABOX | `0x14A50000` | — | `samsung-abox` |
| ABOX GIC | `0x14AF0000` | 151 | `samsung-abox-gic` |
| MCU IPC (CP) | `0x12080000`, `0x120D0000` | 87, 88 | `mcu_ipc` |
| ACPM IPC | `0x02052000`, `0x11C40000` | 54 | `exynos-acpm-ipc` |
| ACPM | `0x11C88000` | — | `exynos-acpm` |
| Mali G3D | `0x11500000` | 190, 191, 192 | `mali` (r26p0) |
| MFC | `0x12C30000` | 229 | `s5p-mfc` |
| JPEG (SMFC) | `0x12C00000` | 226 | `exynos-jpeg` |
| Scaler | `0x12C10000` | 227 | `exynos5-scaler` |
| G2D (FIMG2D) | `0x12C20000` | 228 | `exynos-g2d` |
| FIMC-IS | `0x14450000` | 333–350 | `exynos-fimc-is` |
| CSI PHY | `0x14510840` | — | `exynos-mipi-phy` |
| DSI PHY (PMU) | `0x11C80000` offset `0x678` (isolation) | — | `exynos-mipi-phy (m4s4)` |

IOMMU (SYSMMU v7.2.0): `0x12C50000` (MFC/scaler), `0x14540000` (ISP), `0x14730000`,
`0x14760000` (CAM), `0x148C0000` (DISPLAY), `0x14A30000` (ABOX).

---

## 3. Barramento I²C / SPI (mapa real lido do dispositivo)

| Controlador | Base | Cliente | Endereço | Driver |
|---|---|---|---|---|
| i2c-0 | `138A0000.hsi2c` | S5K5E9 (frontal 5 MP) | 0x2d | `S5K5E9` |
| i2c-1 | `138B0000.hsi2c` | S5K4HA (traseira 8 MP) | 0x2d | `S5K4HA` |
| i2c-2 | `138C0000.hsi2c` | DW9808 (AF) / EEPROM traseira | 0x0c / 0x58 | `DW9808`, `fimc_is_eeprom_i2c` |
| i2c-3 | `13980000.hsi2c` | SX9330_WIFI (grip Wi-Fi) | 0x28 | `SX9330_WIFI` |
| i2c-4 | `13990000.hsi2c` | LIS2DS (acelerômetro) | 0x1d | `LIS2DS` |
| i2c-5 | `11CE0000.speedy` | **S2MPU08** PMIC | 0x00 | `s2mpu08` |
| i2c-5 | `11CE0000.speedy` | **COD3035X** codec | 0x03 | `cod3035x` |
| i2c-6 | `i2c@19` (GPIO I²C) | VEML3328 (luz/IR) | 0x10 | `VEML3328` |
| i2c-7 | `13830000.i2c` | **S2MU004** fuelgauge / USBPD | 0x3b / 0x3c | `s2mu004-fuelgauge`, `usbpd-s2mu004` |
| i2c-8 | `13840000.i2c` | **S2MU004** MFD (charger+MUIC) | 0x3d | `s2mu004` |
| i2c-9 | `13860000.i2c` | **TFA98XX** smart amp | 0x34 | `tfa98xx` |
| i2c-10 | `13870000.i2c` | **BT532** touchscreen | 0x20 | `bt532_ts_device` |
| i2c-11 | `13880000.i2c` | SX9330 (grip) | 0x28 | `SX9330` |
| i2c-12 | `13890000.i2c` | **WACOM W90xx** (S Pen) | 0x56 | `wacom_w90xx` |

SPI: nenhum dispositivo SPI instanciado no Android actual (controladores
`0x13900000`, `0x13910000`, `0x13920000`, `0x13940000`, `0x13980000` existem no DTS,
sem clientes). **[C]**

---

## 4. GPIO relevante (nomes de bank confirmados em `/sys/kernel/debug/gpio`)

Banks: `etc0` 0–2, `etc1` 3–5, `gpa0` 6–13, `gpa1` 14–21, `gpa2` 22–29, `gpq0` 30–34,
`gpb0` 35–39, `gpb1` 40–43, `gpb2` 44–48, `gpf0` 49–52, `gpf2` 53–60, `gpf3` 61–66,
`gpf4` 67–72, `gpp0` 73–76, `gpg0` 77–79, `gpp1` 80–83, `gpp2` 84–87, `gpp3` 88–90,
`gpp4` 91–96, `gpp5` 97–100, `gpp6` 101–105, `gpp7` 106–107, `gpp8` 108–109, `gpg1` 110–117.

| Sinal | GPIO global | Banco-pino | Origem |
|---|---|---|---|
| Touch IRQ (`zinitix_tsp_irq`) | 6 | gpa0-0 | debugfs |
| Acelerômetro IRQ | 9 | gpa0-3 | debugfs |
| SX9330_WIFI_nIRQ | 11 | gpa0-5 | debugfs |
| SX9330_nIRQ | 12 | gpa0-6 | debugfs |
| SD card detect (`DWMCI_EXT_CD`) | 13 | gpa0-7 | debugfs |
| Wacom presence (`wacom_pdct`) | 14 | gpa1-0 | debugfs |
| Wacom IRQ | 15 | gpa1-1 | debugfs |
| VOL_DOWN | 19 | gpa1-5 | DT `gpio_keys` |
| VOL_UP | 20 | gpa1-6 | DT `gpio_keys` |
| POWER (wakeup) | 21 | gpa1-7 | DT `gpio_keys` |
| USIM detect | 28 | gpa2-6 | debugfs |
| Motor LDO enable | 112 | gpg1-2 | debugfs |
| Wacom FW update | 113 | gpg1-3 | debugfs |
| LCD reset (`gpio_lcd_rst`) | — | **gpg1-7** | DT `decon_board_hx8279d` |
| Panel LDO enable (`gpio_ldo_en`) | — | **gpg2-6** | DT `decon_board_hx8279d` |
| Panel BUCK enable (`gpio_buck_en`) | — | **gpg2-7** | DT `decon_board_hx8279d` |
| Touch LDO enable | — | `tsp-ldo-en` (reg-fixed) | DT |
| Wacom LDO enable | — | `wacom-ldo-en` (reg-fixed) | DT |

Sequência de power-on do painel (DT, `decon_board_hx8279d`) **[C]**:

```
enable : gpio_ldo_en=1 → 10 ms → gpio_buck_en=1 → 15 ms
disable: lcd_rst=0 → buck_en=0 → 10 ms → ldo_en=0
reset  : lcd_rst=1 → 10 ms → lcd_rst=0 → 10 ms → lcd_rst=1 → 10 ms
```

---

## 5. PMIC e energia

### S2MPU08 (PMIC principal, I²C 0x00 no speedy) **[C]**
Reguladores confirmados em `/sys/class/regulator`:

| Nome | Tensão actual | Consumidor |
|---|---|---|
| `vdd_mif` | 625 mV | memória/MIF |
| `vdd_cpucl0` | 725 mV | cluster A53 |
| `vdd_cpucl1_2` | 1012,5 mV | cluster A73 |
| `vdd_int` | 631 mV | bloco INT |
| `vdd_g3d` | 600 mV (disabled em idle) | GPU |
| `vdd2_mem` | 1100 mV | DRAM |
| `vdd_lldo` | 1337,5 mV | LDO interno |
| `vdd_mldo` | 2000 mV | M-LDO |
| `vdd_ldo1..14, 33,34,36,37` | 0,6–3,0 V | periféricos |
| `vmmc` | 3000 mV | eMMC |
| `vqmmc` | 1800 mV | sinal eMMC/SD |

RTC embutido (`s2mp-rtc`, RTC0), IRQ `s2mpu08-irq` (wakeup EINT 0), `rtc-alarm0`.

### S2MU004 (charger + MUIC + fuelgauge + USBPD) **[C]**
- MFD em `i2c-8 0x3d`; charger (`s2mu004-charger`); MUIC (`s2mu004-muic`);
  USBPD (`usbpd-s2mu004`, `i2c-7 0x3c`); fuelgauge (`i2c-7 0x3b`, revisão 2).
- Bateria exposta: `4.200.000 µAh` (`charge_full`), 3,879 V a 28 %, `Li-ion`,
  `health=Good`, `charge_type=Slow` (500 mA), `temp=250` (25,0 °C).
- Tensão de flutuação configurada pelo bootloader: **4300 mV** (`set_regulation_voltage: float_voltage change to 4300`). **[C]**
- MUIC rev `S2MU004(56) evt8`, ADC RID lido no boot. **[C]**
- CCIC (`ccic_info=1`) presente: detecção de cabo/TA, `sec/ccic` sysfs.

### Medições térmicas **[C]**
TMU Exynos: `BIG` (`10070000.BIG`), `LITTLE`, `G3D` (`10074000.G3D`), IRQ 263/312.
Zonas: `BIG`, `LITTLE`, `G3D`, `ac`, `battery`; política `step_wise`.
Trip points BIG: 20000, 76000, 81000, 86000, 91000 m°C (histerese 5000). **[C]** (DTS)

---

## 6. Armazenamento

- **eMMC**: `BJTD4R` (Samsung, MID 0x15), 61.071.360 setores, `04/2019`, FW 0x03,
  HS400 + enhanced strobe, 8 bits, controlador `13500000.dwmmc0`, IRQ 178. **[C]**
- **microSD**: `SL16G`, SD 3.0, 4 bits, SDR104/SDR50, detect em gpa0-7, controlador
  `13550000.dwmmc2`, IRQ 179. **[C]**
- `mmcblk0boot0/boot1` 4 MiB cada; `mmcblk0rpmb` 16 MiB. **[C]**

---

## 7. Conectividade

- **Wi-Fi/BT**: Samsung **SCSC** (`mx140`), IP própria com M4. MIF:
  `0x120C0000` (0x180), M4 `0x120E0000` (0x180), memória `0xE9000000`+4 MiB,
  BT-ABOX `0x8BB400000`+4 MiB, IRQs 89/318 (AP), MBOX/ALIVE/WDOG 103/104/105 (log). **[C]**
  Firmware: `/vendor/etc/wifi/mx140.bin` (1.360.017 B), `mx140_t.bin`, HCFs. **[C]**
- **Modem**: SS310AP (`CONFIG_SEC_MODEM_SS310AP`), SIPC5, shmem `0xF6E00000`,
  `modem_if` `0xF5400000`+0x7800000, `cp_ram_logging` `0xFCC00000`+0x2000000. **[C]**
- **GNSS**: `gnss_if` `0xFFC00000`+0x400000. **[C]**

## 8. Áudio

- Codec **COD3035X** (Samsung LSI "LassenA" rev 2), I²C `0x03` no speedy, IRQ via PMIC. **[C]**
- Amplificador **TFA98xx** (NXP; `Tfa9872.cnt`/`Tfa9896.cnt` presentes), I²C `0x34`. **[C]**
- Plataforma **ABOX** (DSP Samsung) `0x14A50000`, GIC próprio `0x14AF0000`,
  IOMMU `0x14A30000`, SRAM `0x14B00000` (0x28000), memória `0xE9400000`+4 MiB. **[C]**
- PCM: 8 RDMA playback + 5 WDMA capture; card `Exynos7885-COD3035`. **[C]**
- Firmware: `tfadsp.bin`, `AP_AUDIO_SLSI.bin`, `APBargeIn_AUDIO_SLSI.bin`,
  `calliope_dram.bin`, `calliope_sram.bin`. **[C]**

## 9. Vídeo / câmera / entrada

- **MFC**: `12C30000.mfc0`, firmware `mfc_fw.bin`, IOMMU `12C50000`. **[C]**
- **JPEG/SMFC** `12C00000`, **Scaler** `12C10000`, **G2D** `12C20000`. **[C]**
- **Câmeras**: traseira S5K4HA 8 MP + AF DW9808; frontal S5K5E9 5 MP;
  FIMC-IS `14450000`, RTA/lib em firmware. **[C]** (nomes de sensor vêm do módulo)
- **Touchscreen**: o kernel stock o chama de BT532 (`bt532_ts_device`) em
  `13870000.i2c` 0x20, IRQ gpa0-0. O mainline usa o driver Zinitix (ZT7548), com
  os patches 0011 e 0013; ver [DRIVER-STATUS.md](DRIVER-STATUS.md).
  Fisicamente danificado — não usar como input primário. **[C]**
- **S Pen**: WACOM W90xx em `13890000.i2c` 0x56, IRQ gpa1-1, presence gpa1-0. **[C]**
- **Botões**: POWER gpa1-7, VOL_UP gpa1-5, VOL_DOWN gpa1-6 (todos ativo-baixo). **[C]**
- **Hall / flip cover**: `hall` (wakeup EINT 2), `flip_cover` input. **[C]**
- **Vibração (SM-P205)**: `sec_vib` + `/sys/class/timed_output/vibrator`, enable gpg1-2; a SM-P200 não tem motor. **[C]**
- **LEDs**: apenas `input1::misc` (touch). Sem LED de notificação. **[C]**

## 10. Sensores

| Sensor | Driver | Barramento |
|---|---|---|
| LIS2DS (acelerômetro) | `LIS2DS` | `13990000.hsi2c` 0x1d |
| VEML3328 (luz/RGB/IR) | `VEML3328` | `i2c@19` (GPIO I²C) 0x10 |
| SX9330 (grip) | `SX9330` | `13880000.i2c` 0x28 |
| SX9330_WIFI (grip Wi-Fi) | `SX9330_WIFI` | `13980000.hsi2c` 0x28 |

Sensores virtuais adicionais (SignificantMotion, tilt, step_cnt, step_det) são
derivados por software do acelerômetro. **[I]**
