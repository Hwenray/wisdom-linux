# CONNECTIVITY.md — Wi-Fi, Bluetooth, modem e GNSS

> **Estado atual:** Wi-Fi 2,4 GHz e Bluetooth 5.0 funcionam com os módulos SCSC
> do ztOS adaptados em `patches/wlbt/`, carregados por
> `/opt/wisdom/bin/wisdom-wireless`. A seção 1.3 é histórica: o dongle USB deixou
> de ser necessário. O modem e o GNSS continuam fora de escopo. Ver
> [PROGRESS.md](PROGRESS.md) e [DRIVER-STATUS.md](DRIVER-STATUS.md).

## 1. Wi-Fi + Bluetooth: Samsung SCSC (`mx140`)

### 1.1 Arquitetura [C]

Não é um chip Wi-Fi convencional (não é Broadcom/Qualcomm/Atheros em SDIO/PCIe).
É um **SCSC** Samsung com um **Cortex-M4** próprio, acoplado por um barramento
proprietário "MIF" e mailboxes.

| Item | Valor |
|---|---|
| Compatible | `samsung,scsc_wifibt` |
| Base AP | `0x120C0000` (0x180) |
| Base M4 | `0x120E0000` (0x180) |
| Memória compartilhada AP↔M4 | `0xE9000000`, 4 MiB (`wifibt_if`) |
| Memória BT↔ABOX | `0x8BB400000`, 4 MiB (`btabox_rmem`) |
| IRQs DT | `<0 0x39 4 0 0x15 4 0 0x11e 4>` (SPI 57, 21, 286) |
| IRQs runtime | GIC 89 (`scsc_wlbt`), GIC 318; MBOX/ALIVE/WDOG = 103/104/105 no log |
| Driver | `scsc_wlbt` (`CONFIG_SCSC_CORE`, `CONFIG_SCSC_WLAN`, `CONFIG_SCSC_BT`, `CONFIG_SCSC_ANT`) |
| Versão core | `scsc_release 5.62.0.12` |
| Firmware | `mx140.bin` (1.360.017 B), `mx140_t.bin`, `mx140_wlan*.hcf`, `mx140_bt.hcf` |
| Interface ao SO | `ieee80211 phy.` (mac80211) + HCI para BT |

O log confirma que o driver registra uma `phy` do mac80211 e um transporte HCI. **[C]**

### 1.2 O que isso significa para Linux

- **Não existe driver mainline.** Nem cfg80211/mac80211 puro resolve: o transporte MIF,
  o boot do M4, o download de firmware e a máquina de estados são proprietários.
- O driver downstream (`drivers/net/wireless/scsc/`, `drivers/misc/scsc/`) é grande,
  depende de `CONFIG_SCSC_*`, de `mif` (Samsung IPC), de TZASC, de ABOX (para BT) e de
  um HAL de plataforma (`scsc_platform`).
- Portar esse driver para mainline 6.x é possível (é GPL, do release SM-P205_SEA_RR),
  mas é um trabalho de **semanas**, não de dias: APIs de cfg80211/mac80211 mudaram muito
  entre 4.4 e 6.x, e o `mif` depende de `exynos-mailbox`/`mcu_ipc` que também não é mainline.

### 1.3 Estratégia (histórica)

| Fase | Ação |
|---|---|
| 1 | Ignorar Wi-Fi/BT. Usar USB Ethernet (RNDIS/CDC-ECM) para rede. |
| 2 | Bluetooth: **atalho** — usar dongle USB BT (CSR/Realtek) → BlueZ funciona nativamente. |
| 3 | Wi-Fi: **atalho** — dongle USB Wi-Fi (rtl8xxxu/ath9k_htc/mt7601u). |
| 4 | Longo prazo: portar `scsc_wlbt` (ou escrever um driver MIF mínimo só para WLAN). |

**Resultado:** a fase 4 foi feita. Os módulos do ztOS (Galaxy M20, mesmo SoC e
mesmo S2MU004) compilam contra o kernel 6.18 com `patches/wlbt/`, e o firmware do
próprio tablet é carregado por `zrn-wlbt`. `[CONFIRMADO]` Wi-Fi 2,4 GHz e
Bluetooth funcionam ao mesmo tempo, a partir de um boot limpo. As fases 1 a 3
seguem válidas como alternativa se o SCSC falhar.

O teclado/mouse/controle Bluetooth: **dongle USB resolvia**, sem tocar no SCSC. **[I]**

## 2. Modem (LTE)

| Item | Valor |
|---|---|
| Modem | Samsung SS310AP (Shannon) |
| Driver | `sec_sipc5` (`mif_sipc5`), `shmem@F6E00000`, `mcu_ipc` |
| Memória | `modem_if` `0xF5400000`+120 MiB, `cp_ram_logging` `0xFCC00000`+32 MiB |
| IRQs | `cp_fail` 51, `cp_wdt` 249, `mcu_ipc` 87/88, `mif` mailbox |
| Firmware | `radio` partition (45 MiB), não extraída |

Mainline: **não existe** suporte a Shannon em 7885. Modem exige stack RIL proprietária.
Fora de escopo; o importante é **reservar a memória** para não derrubar o CP.

## 3. GNSS

`gnss_if` em `0xFFC00000`+4 MiB, driver `gif_exynos` (`gnss_pdata`), compartilha o
`shmem` do modem. Sem suporte mainline. Fora de escopo.

## 4. NFC / FM

Não há NFC detectado. FM existe no ABOX (`fm0`, `VINPUTFM`) mas depende do tuner do
SCSC/SoC — não há driver mainline. Fora de escopo.

## 5. Sensores de grip ligados ao rádio [C]

SX9330 e SX9330_WIFI medem proximidade para reduzir potência de rádio. Não são
necessários para o port; podem ficar desabilitados no DTS.
