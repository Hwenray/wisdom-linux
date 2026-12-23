# Project Wisdom

![Debian 13 com XFCE rodando no SM-P205](docs/images/wisdom-xfce.jpg)

*Debian 13 + XFCE no tablet, iniciado do armazenamento interno.*

Linux mainline no Samsung Galaxy Tab A 8.0 S Pen (2019), modelo **SM-P205**,
codinome `wisdom`. O SoC é um Exynos 7904 (silício Exynos 7885), com 3 GB de
RAM, tela de 1200 × 1920, Mali-G71 MP2, 32 GB de eMMC, slot microSD e um chip
Samsung SCSC para Wi-Fi e Bluetooth.

O port mantém o bootloader da Samsung e troca o Android por um sistema arm64
normal. No meu tablet o Android foi apagado e o Debian fica no armazenamento
interno; a mesma imagem também inicia a partir de um cartão microSD.

Escrevi isto para o meu tablet e publiquei caso ajude alguém com o mesmo modelo.

> **É um port experimental, não uma distribuição.** Espere defeitos e não
> instale num tablet que você não consiga recuperar.

> **Gravar uma imagem pode apagar o Android e inutilizar o tablet.** É preciso
> bootloader desbloqueado, um caminho de volta (TWRP, Odin ou Heimdall) e backup
> próprio. Não me responsabilizo por aparelho brickado.

> Estas notas foram escritas na unidade de desenvolvimento SM-P205 (painel touch
> trincado, sensor da caneta parcialmente morto). Este fork trata da SM-P200;
> veja [docs/P200.md](docs/P200.md). A SM-P200 não tem motor de vibração,
> giroscópio nem modem celular.

## O que funciona

| | |
|---|---|
| CPU, GIC, timer, PSCI, pinctrl | funciona |
| Tela, brilho e GPU (Panfrost) | funciona |
| DVFS de CPU e GPU | funciona no chip descrito abaixo |
| eMMC e microSD | funcionam |
| USB em modo serial | funciona |
| Botões | funcionam |
| Caneta | posição, pressão e aproximação; funciona na SM-P200; na SM-P205 a unidade de desenvolvimento tinha o sensor parcialmente morto |
| Wi-Fi 2,4 GHz e Bluetooth 5.0 | funcionam |
| Alto-falante e microfone | funcionam; o alto-falante em potência reduzida |
| Câmeras | só quadros RAW, sem ISP |
| Acelerômetro e sensor de luz | funcionam; a leitura de luz não foi confirmada |
| Medidor de bateria | driver somente leitura |
| Térmica | funciona; freio em 76 °C, corte em 115 °C |
| Touch | funciona na SM-P200; não validado no painel danificado da SM-P205 |

A evidência de cada linha está em [docs/DRIVER-STATUS.md](docs/DRIVER-STATUS.md).

## O que falta

- **Decodificação de vídeo por hardware.** O MFC não tem driver utilizável, então
  o vídeo roda em software e o Firefox fica limitado a H.264.
- **Suspensão.** Nada suspende o tablet ainda. Desligar a CPU7 não a traz de
  volta, o que também descarta kexec por ora.
- **Carregador.** O fork SM-P200 traz o driver `wisdom-charger`; o limite de
  entrada segue o Rp do Type-C (500/1500/2500 mA).
- **Cantos do Firefox.** O WebRender na Mali-G71 deixa um quadriculado nos cantos
  da tela. Desligar o WebRender evita o defeito.
- ISP das câmeras, sensor de proximidade e GNSS. A SM-P200 não tem modem celular.
- Motor de vibração e giroscópio não existem na SM-P200 (existem na SM-P205).

## Instalar

O passo a passo está em [docs/TUTORIAL.md](docs/TUTORIAL.md). Ele cobre backup,
compilação, gravação da BOOT, primeiro boot pela USB, instalação do Debian,
firmware e recuperação.

O resumo, com a toolchain pronta:

```sh
bash scripts/setup-env.sh
bash scripts/build-kernel.sh wisdom
bash scripts/build-bootimg.sh wisdom
```

A imagem sai em `build/out/boot-wisdom-UNVALIDATED.img`. Faça backup da BOOT,
grave esse arquivo na partição BOOT, ligue o tablet no PC e abra a porta serial
USB a 115200. Digite `shell` para ter um prompt.

## Firmware

O firmware de Wi-Fi, Bluetooth e áudio é da Samsung e não está neste repositório.
Você extrai do seu próprio tablet; o driver procura em `/opt/wisdom/firmware`.
A lista de arquivos e os comandos de extração estão em
[docs/FIRMWARE.md](docs/FIRMWARE.md).

## Clocks e tensões

As tabelas de CPU e GPU foram medidas em **um chip: grupo ASV 7, tabela ECT
versão 20**. Tensões variam por chip e não são transferíveis.

O `wisdom-dvfs` lê os fusíveis ASV e recusa qualquer outro grupo ou tabela. O
chip recusado fica nos clocks fixos deixados pelo bootloader: mais lento, mas
seguro. Não remova essa verificação para forçar o DVFS em outro chip.

Medido aqui com a verificação ativa: A73 1352–1768 MHz, A53 1014–1586 MHz, GPU
343–845 MHz, 1070 rodadas de CPU e 3217 quadros de GPU sem erros, máximo de
74 °C, +31 % no A73 e +56 % no A53 nos testes que usei.

## Compilar e testar

Requisitos e o procedimento completo estão em [docs/BUILD.md](docs/BUILD.md).
Verificações offline:

```sh
bash scripts/validate-build.sh
```

Elas não compilam nada e não tocam no aparelho: conferem os artefatos, o layout
de memória e iniciam o kernel no QEMU. O QEMU não emula o Exynos 7904, então não
substitui um teste no tablet.

## Organização do repositório

| Caminho | Conteúdo |
|---|---|
| `configs/` | config do kernel do SM-P205, referência do T510 e config do uniLoader |
| `patches/linux/` | patches de kernel e device tree |
| `patches/wlbt/` | adaptação dos módulos SCSC de Wi-Fi/Bluetooth |
| `overlays/` | overlays de device tree em tempo de execução |
| `modules/` | drivers de bateria, trava do DVFS, luz, overlay, caneta e som |
| `initramfs/` | initramfs BusyBox |
| `target/` | arquivos instalados no Debian: utilitários, unidades systemd, padrões do desktop |
| `scripts/` | ferramentas de compilação, coleta e análise |
| `tests/` | testes de QEMU e conferência de artefatos |
| `docs/` | documentação |

## Créditos

- MachuraHarry pela árvore `gta3xl-6.18` de Exynos 7885, que carrega o trabalho
  de Mollomm1 e VDavid003 e é a base usada aqui.
- O projeto [uniLoader](https://github.com/ivoszbg/uniLoader), usado sem
  modificação.
- O wiki do postmarketOS para Exynos 7885 e a comunidade Exynos mainline.
- O [ztOS](https://github.com/madesh-ops/ztOS) para o Galaxy M20, origem dos
  módulos SCSC adaptados em `patches/wlbt/`.
- O Samsung Open Source Release Center, pelas fontes GPL do kernel deste tablet.
- Debian, Mesa/Panfrost, BusyBox e a comunidade do kernel Linux.
- Larry Ewing pelo Tux; o logo de boot mantém o crédito em
  `target/splash/COPYING-logo`.

Código e licenças de terceiros estão em
[docs/THIRD-PARTY.md](docs/THIRD-PARTY.md).

## Licença

GPL-2.0. Os patches de kernel são GPL-2.0; os módulos fora da árvore e os scripts
são GPL-2.0-only, salvo indicação no cabeçalho SPDX. Ver [LICENSE](LICENSE).
