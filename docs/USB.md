# USB.md — USB, OTG, carga e teclados no SM-P205

## 1. Controlador [C]

| Item | Valor |
|---|---|
| Núcleo | Synopsys DWC3 (USB 3.0 DRD), em modo **OTG** |
| Glue | `exynos-dwc3` (`samsung,exynos-dwusb`) |
| Base glue | `0x13600000` (64 KiB) |
| `dwc3` reg | `0x13600000` (64 KiB) |
| IRQ | GIC 167 |
| PHY | combo USB2+USB3, `samsung,exynos-usbdrd-phy` |
| PHY bases | `0x135D0000` (0x200), `0x135E0000` (0x1000), `0x135F0000` (0x800) |
| `phy_version` | `0x300` (combo), `has_combo_phy = 1` |
| Velocidade máxima | **high-speed** (`maximum_speed = high-speed`) — USB 2.0 apenas |
| UDC | `13600000.dwc3`, `current_speed = high-speed`, `state = configured` |
| VBUS | sem regulador dedicado (`dwc3-vbus` não encontrado, usa dummy) |
| Type-C | `/sys/class/typec/port0` presente (via S2MU004) |

## 2. Caminho de detecção de cabo [C]

```
S2MU004 (MUIC + CCIC + USBPD)
  ├─ i2c-8 0x3d  s2mu004 MFD
  ├─ i2c-7 0x3c  usbpd-s2mu004  (PD)
  ├─ i2c-7 0x3b  s2mu004-fuelgauge
  └─ IRQs: muic-attach, muic-detach, muic-rid_chg, muic-vbus_on/off,
            muic-adc_change, muic-av_charge, usbpd (wakeup EINT 3)
```

`/sys/class/power_supply/usb` (`type=USB`, `online=1`), `otg`, `ps` (power sharing),
`wireless` (presente, `online=0`).

## 3. O que o Android expõe hoje

- ADB via FunctionFS (`/dev/usb-ffs/adb`), gadget configurado.
- USB tethering **não funciona** nos builds LineageOS 20/23.2 para `wisdom` (issue conhecida da comunidade).
- OTG host: `is_otg=0` no sysfs (o Android não comuta para host; o hardware suporta).

## 4. Potencial para Linux

| Uso | Viabilidade | Dependência |
|---|---|---|
| USB gadget CDC-ECM / RNDIS (rede no primeiro boot) | **alta** | dwc3 + PHY + `usb_role_switch`/extcon |
| Console USB (`g_serial`) | alta | idem |
| Armazenamento em massa (`g_mass_storage`) | alta | idem |
| Teclado/mouse USB (host) | alta | OTG + `dwc3` host + energia VBUS |
| Hub USB | média | VBUS externa necessária (tablet não fornece 5 V) |
| Ethernet USB | alta | driver `ax88179`/`r8152` |
| Carregar + periféricos simultaneamente | **baixa** | o MUIC/charger não negocia VBUS com host; precisa de hub com PD |
| Carga rápida | baixa em Linux | depende de `s2mu004-charger` (driver novo) |

## 5. Estado no mainline

`[CONFIRMADO]` Funciona em modo dispositivo (gadget serial) com os patches 0002
(chave D+/D− do S2MU004) e 0005 (sequência do PHY USB na ordem do fabricante). A
porta aparece no PC cerca de 31 s após o boot e o shell responde.

- `dwc3-exynos.c` cobre `exynos5250`/`exynos7`; não tem compatible 7885.
- `phy-exynos5-usbdrd.c` cobre exynos5/7/5433/7870; o 7885 usa a sequência do
  patch 0005.
- O `dwc3` usa os parâmetros de DT (`snps,quirk-frame-length-adjustment`,
  `tx-fifo-resize`, `maximum-speed`).
- `usb-role-switch`/extcon: o downstream usa `usb_notifier` Samsung + MUIC; em
  mainline, a forma limpa é `extcon-usb-gpio` **ou** um driver de role switch no
  S2MU004 (não existe). O papel é fixo em `peripheral`.

## 6. Estratégia usada no primeiro boot

1. `dwc3` com `dr_mode = "peripheral"` (fixo) — evita depender de MUIC/role switch.
2. PHY com a sequência do fabricante (patch 0005).
3. Initramfs com `configfs` + gadget serial.
4. Um shell em `ttyGS0`, aberto pelo initramfs.

O gadget Ethernet e o SSH foram considerados, mas o console serial resolveu o
diagnóstico. O host/OTG continua não testado.
