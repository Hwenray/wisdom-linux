# SM-T510/T515 × SM-P205

O SM-T515 é a variante LTE do SM-T510 (`gta3xl`). Só existe DTS mainline
público do T510 (Wi-Fi); ele foi usado como referência da plataforma. Fontes do
P205: o DT stock do aparelho (não distribuído), as coletas feitas na unidade de
desenvolvimento e o kernel
`eagerestwolf/android_kernel_samsung_wisdom`.

> A tabela de tensões e OPPs do T510 **não** vale para o P205: as tensões são
> por chip. Para o estado atual, ver [PROGRESS.md](PROGRESS.md).

## Igual nos dois `[CONFIRMADO]`

| Bloco | Valor |
|---|---|
| SoC / CPU | Exynos 7904, 6×A53 (0x100–0x103, 0x200–0x201) + 2×A73 (0x0–0x1), PSCI |
| GIC-400, timer, PMU, CMUs | endereços de `exynos7885.dtsi` |
| Framebuffer herdado | `0xec000000`, 1200×1920, 32 bpp, stride 4800 |
| eMMC | `13500000`, SPI 146, 8 bits, mesmos timings e HS400 |
| microSD | `13550000`, SPI 147, detecção em gpa0-7 |
| USB | DWC3 `13600000` SPI 135, PHY `135d0000`, só high-speed |
| Teclas | gpa1-5 vol+, gpa1-6 vol−, gpa1-7 power, ativas em nível baixo |
| Painel (GPIOs) | reset gpg1-7, LDO gpg2-6, BUCK gpg2-7; controlador HX8279D |
| PMIC | S2MPU08 via ACPM |
| ECT, Wi-Fi/BT | `0x90000000`/0x19000; `0xe9000000`/4 MiB |

## Diferente — não copiar do T510

| Bloco | SM-T510 | SM-P205 | Consequência |
|---|---|---|---|
| RAM | 2 GiB, banco 0 de 0x3bc00000 | 3 GiB: 0x3d500000 + 1 GiB + 1 GiB em `0x880000000` | mapa próprio |
| Região `0xe0000000`/0xd00000 | não usada no DTS | `/memreserve/` do fabricante | reservada; usuário DESCONHECIDO |
| Modem/GNSS | ausente | `0xf5400000`, `0xfcc00000`, `0xffc00000` | reservar |
| Log seguro | — | `0xc0000000`/0x80000 | **ramoops do T510 cairia em cima**; movido |
| PMIC de interface | S2MU005 @ 0x3d | **S2MU004** @ 0x3d | registradores diferentes; driver novo |
| Type-C | S2MM005 @ 0x33 (i2c_6) | S2MU004 USB-PD @ 0x3c (i2c_0) | sem driver; gadget fixo |
| gpa0-2 | IRQ do Type-C | sensor Hall | não configurar como CCIC |
| gpg3-3 | 1,8 V digital do touch | **3,3 V da caneta Wacom** | copiar o nó `tsp_dvdd` seria erro elétrico |
| i2c_6 | Type-C | Wacom W9019 @ 0x56, IRQ gpa1-1 | |
| Touch (i2c_4) | FTS1BA90A @ 0x49 | Zinitix ZT7548 @ 0x20, IRQ gpa0-0 | driver diferente |
| Amplificador | 2× TFA9896 | 1× TFA98xx @ 0x34 | |
| microSD VMMC | LDO35 a 3,3 V | LDO35 a **3,0 V** | tensão própria |
| Painel: porches H | 150/40/10 | 40/168/10 | variante própria |
| Painel: porches V | 22/18/4 | 14/18/4 | |
| Painel: tabela de init | — | diferente | idem |
| Painel: brilho | 255→156 | 255→199, estendido 306→232 | idem |
| Tamanho | 135×216 mm | 108×172 mm | |
| Tensões de CPU/GPU | OPPs do ASV daquela unidade | DESCONHECIDO | **nunca copiar**: variam por chip |

## Efeito prático

Para o primeiro boot (CPU, RAM, framebuffer, eMMC, teclas) a herança é direta. As
diferenças que impediriam ou prejudicariam esse boot são a chave USB do S2MU004, o
`ramoops` e as regiões reservadas.
