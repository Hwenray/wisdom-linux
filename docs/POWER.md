# POWER.md — Energia, bateria, térmica e suspensão

> **Estado atual:** a térmica funciona, o medidor de bateria é lido (somente
> leitura), o DVFS de CPU e GPU funciona no chip previsto, o carregador
> S2MU004 tem driver (`wisdom-charger`: limite de corrente, boost OTG 5 V e
> sink PD; ver [P200.md](P200.md) §USB), e a suspensão **não** tem suporte.
> As passagens sobre "carregador sem driver" e sobre o swap abaixo são
> históricas; o swap do SM-P200 é o zram descrito em `wisdom-rootfs`
> (`docs/DAILY-USE.md`). Onde este documento divergir de [P200.md](P200.md) ou
> de [PROGRESS.md](PROGRESS.md), vale o documento mais recente.

## 1. PMIC S2MPU08 (I²C 0x00 no `speedy` @ `0x11CE0000`) `[CONFIRMADO]`

MFD `samsung,s2mpu08mfd`; IRQ no wakeup-EINT 0; RTC embutido (`s2mp-rtc`).

Reguladores (confirmados em `/sys/class/regulator` no kernel stock):

| Regulador | Faixa (DT) | Valor em uso | Consumidor |
|---|---|---|---|
| BUCK1 | 500–1100 mV | 625 mV | `vdd_mif` |
| BUCK2 | 500–1300 mV | 725 mV | `vdd_cpucl0` |
| BUCK3 | 500–1300 mV | 1012,5 mV | `vdd_cpucl1_2` |
| BUCK4 | 500–1200 mV | 631,25 mV | `vdd_int` |
| BUCK5 | 500–1300 mV | 600 mV (off) | `vdd_g3d` |
| BUCK6 | 500–1300 mV | 1100 mV | `vdd2_mem` |
| BUCK7 | 1200–1500 mV | 1337,5 mV | `vdd_lldo` |
| BUCK8 | 1800–2100 mV | 2000 mV | `vdd_mldo` |
| LDO1–14 | 0,6–3,0 V | vários | periféricos |
| LDO33,34,36,37 | 1,8–3,0 V | 1,8–2,9 V | display/touch/SD |

`regulator-ramp-delay = 12000 µs` (0x2EE0) nos BUCKs.

## 2. S2MU004 (charger + MUIC + fuel gauge + USBPD) `[CONFIRMADO]`

- Bateria: `charge_full = 4.200.000 µAh`, `Li-ion`, `health=Good`
- Leitura no momento da coleta: `voltage_now = 3.879.000 µV`,
  `current_now = 374 µA`, `capacity = 28 %`, `temp = 250` (25,0 °C)
- `charge_type = Slow` (500 mA); `float_voltage` configurada pelo S-Boot =
  **4300 mV**
- `fg_reset=0`, `charging_mode=0x0` no cmdline
- Fuel gauge rev 2 (`S2MU004 Fuelgauge revision: 2, reg 0x48 = 0x24`)
- MUIC rev `S2MU004(56), evt8`; `PMIC_ID = 0x04`

### 2.1 Medidor no mainline

`[CONFIRMADO]` O módulo `wisdom-battery` lê tensão, corrente, carga e temperatura
do medidor. Ele **não escreve** no medidor nem no carregador. O driver da base
(`s2mu005_fg.c`) não é somente leitura; por isso o módulo é próprio, e não uma
cópia do driver do T510.

### 2.2 Carregador

> Atualização (fork SM-P200): existe o driver `wisdom-charger` com carga,
> limite de corrente, boost OTG e handshake PD sink — ver
> [P200.md](P200.md) §USB. O texto abaixo é o estado do port original.

**Não há driver.** O `wisdom-battery` não ajusta corrente, tensão ou limite de
carga. O que vale é o que o S-Boot deixou configurado. `[CONFIRMADO]` Na USB do
PC a corrente fica perto de 0 mA parado e negativa em uso. Medições no carregador
de parede ainda faltam.

**Segurança física em kernel experimental:**

- Sem driver de carregador, o tablet pode não carregar ou carregar sem limite de
  corrente.
- Não deixe o aparelho carregando sozinho por horas com um kernel experimental
  sem leitura de `battery temp` e `capacity`. Monitore `thermal_zone*/temp`.
- Limite prático: desligar se a bateria passar de 45 °C ou o `BIG` de 90 °C.

## 3. Térmica `[CONFIRMADO]`

| Zona | Sensor | Trip points (m°C) | Política |
|---|---|---|---|
| `BIG` | `10070000.BIG` (TMU) | 20000, 76000, 81000, 86000, 91000 | `step_wise` |
| `LITTLE` | `10070000.LITTLE` | idem (DTS) | `step_wise` |
| `G3D` | `10074000.G3D` | idem (DTS) | `step_wise` |
| `ac` | ADC/PMIC | 0 (sem leitura) | `step_wise` |
| `battery` | S2MU004 | — | `step_wise` |

Temperaturas em idle no momento da coleta: BIG 34 °C, LITTLE 34 °C, G3D 33 °C,
battery 25 °C. Cooling devices: `cooling_device0..2` (limites de CPU/GPU).

No mainline, o TMU do 7885 está na base fixada. O freio em 76 °C está ligado, mas
não chegou a atuar nos testes; o corte crítico é 115 °C. O `wisdom-guard` também
reinicia em RECOVERY se a temperatura passar de 85 °C.

## 4. DVFS de CPU e GPU `[CONFIRMADO]`

| Item | Faixa nesta unidade |
|---|---|
| A73 | 1352–1768 MHz |
| A53 | 1014–1586 MHz |
| GPU | 343–845 MHz |

As tensões vêm do ECT desta unidade (grupo ASV 7, tabela 20) e estão nos patches
0018 e nos overlays. O módulo `wisdom-dvfs` lê os fusíveis ASV e **recusa** outro
chip, que fica nos clocks fixos. Teste: 1070 rodadas de CPU, 3217 quadros de GPU,
0 erros, máximo 74 °C. Ganho medido: A73 +31 %, A53 +56 %; com os 8 núcleos num
teste curto, +10 %.

**Nunca remova a verificação do `wisdom-dvfs`.** Sem ela, uma tabela de tensões
de outro chip pode ser aplicada ao silício errado.

## 5. Devfreq de barramento `[CONFIRMADO no stock]`

| Domínio | Base | Frequências (kHz) | Governor |
|---|---|---|---|
| `devfreq_mif` | `17000010` | 420000 … 2093000 (máx. em uso 1794000) | interactive |
| `devfreq_int` | `17000020` | 107000, 133000, 267000, 333000, 533000 | interactive |
| `devfreq_disp` | `17000040` | — | interactive |
| `devfreq_cam` | `17000050` | — | interactive |
| `devfreq_aud` | `17000060` | — | interactive |
| `devfreq_fsys` | `17000070` | — | interactive |

Nenhum desses domínios tem driver mainline para o 7885 (só `exynos-bus` para
5422/5433/5800). O DVFS de CPU/GPU acima é independente deles.

## 6. Power domains `[CONFIRMADO]`

`pd-dispaud`, `pd-mfcmscl`, `pd-isp`, `pd-cam`, `pd-g3d`
(`0x11C84020..0x11C840A0`). Os domínios usados por tela, GPU, áudio e câmeras
existem na base fixada e sobem no boot. O SYSMMU v7 desses blocos continua sem
driver mainline.

## 7. CPU idle e suspensão

- `[CONFIRMADO]` O kernel stock usa `CONFIG_ARM64_EXYNOS_CPUIDLE=y`. O mainline
  tem `exynos-cpuidle` só para 4210/5420/5433/7; para o 7885, o bloco é o
  "Exynos CPU idle v2" com registradores em `0x10000000`/PMU. **Port necessário.**
- **Suspensão não implementada.** PSCI v0.1 não oferece `SYSTEM_SUSPEND`; o
  suspend Samsung é uma máquina de estados no PMU (`exynos-powermode`, wakeup
  sources, `sec_debug`).
- `[CONFIRMADO]` Uma CPU posta offline não volta: a CPU7 ficou em "failed to come
  online" e só o reinício a recuperou. Por isso kexec e suspensão não são seguros
  hoje.

Recomendação: manter `mem_sleep_default=s2idle` e não habilitar autosuspend
agressivo enquanto não houver console confiável.

## 8. Riscos elétricos

1. **Sem carregador**: a corrente fica no default do PMIC (500 mA "Slow").
   Seguro, mas lento; não há limite térmico de carga controlado pelo kernel.
2. **DVFS**: só carrega no chip previsto. Em outro chip, os clocks ficam fixos —
   mais lento, não perigoso.
3. **Sem suspensão**: o consumo parado é alto, e não há como acordar de forma
   confiável.
4. **Framebuffer herdado**: manter o DECON energizado sem driver consome
   ~100–200 mW extras; aceitável durante o bring-up.
