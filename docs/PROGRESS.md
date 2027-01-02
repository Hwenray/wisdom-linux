# Progresso (histórico SM-P205, 2026-12-13)

> **Documento histórico da base SM-P205.** Não é mais a referência do estado
> atual: descreve o bring-up inicial com Debian 13 + XFCE, antes do fork
> SM-P200 e antes do MFC, do `wisdom-charger`, do VEML3328, do initramfs com
> replay de journal e do Arch Linux ARM + Phosh.
>
> **Para o estado atual do SM-P200 vale [P200.md](P200.md)** (kernel, MFC,
> initramfs, sensores, câmera) e `wisdom-rootfs/docs/DAILY-USE.md` §0 (resumo
> do userspace). A evidência de cada componente está em
> [DRIVER-STATUS.md](DRIVER-STATUS.md); os boots, em [FIRST-BOOT.md](FIRST-BOOT.md).

**O kernel mainline inicia no SM-P205 até o shell e usa o Debian do
armazenamento interno ou do cartão. Tela, GPU, câmeras, caneta, som, vibração,
Wi-Fi e Bluetooth respondem.**

Os documentos de levantamento mais antigos usam **[C]**, **[I]** e **[H]** como
abreviação de `[CONFIRMADO]`, `[INFERIDO]` e `[HIPÓTESE]`.

## Concluído

- Bases fixadas por commit; referência SM-T510 compilada sem alterações.
- DTS do wisdom (primeiro boot e microSD), 18 patches de kernel, config mínima.
- initramfs BusyBox: diagnóstico, shells USB/UART, tela de status, eMMC só
  leitura.
- Imagem experimental `boot-wisdom-UNVALIDATED.img` (13,9 MiB, 43 % da
  partição).
- Cadeia uniLoader → kernel → shell executada no QEMU.
- Avaliação da pesquisa ztOS/gta3xl: base mantida, USB corrigido.

- **Debian 13 + XFCE instalado na eMMC** (partição `userdata`, rótulo
  `wisdom-root`; o Android foi apagado). Inicia sem cartão, com Wi-Fi, som,
  câmeras e Bluetooth.
- Tela pelo driver DRM (DPU/DSI), brilho, GPU (Panfrost), bateria e sensor de luz
  carregam no kernel novo. Xorg deitado com aceleração na Mali-G71; o WebRender
  do Firefox tem defeitos visuais nela.
- Teclado Bluetooth (LE) pareado; reconecta após reiniciar. XFCE em uso.

## Em andamento

- Toque da caneta no Xorg: falta conferir.
- Carga: sem driver. Na USB do PC a corrente fica perto de 0 mA parado e
  negativa em uso; falta medir no carregador de parede (`/root/batlog` na
  unidade de desenvolvimento).
- `[CONFIRMADO]` Clocks variáveis: A73 1352–1768 MHz, A53 1014–1586 MHz, GPU
  343–845 MHz, limites do kernel Samsung. Tensões do ECT desta unidade (grupo
  ASV 7, tabela 20), sem margem extra; o módulo `wisdom-dvfs` lê os fusíveis e
  recusa outro chip, que fica nos clocks fixos. Teste: 1070 rodadas conferidas
  na CPU, 3217 imagens na GPU, 0 erros, máx. 74 °C. O freio térmico (76 °C) está
  ligado, mas não chegou a atuar. Ganho medido: A73 +31 %, A53 +56 %; com os 8
  núcleos num teste curto, +10 %. Para a comunidade faltam as tabelas dos outros
  grupos ASV.
- Medido: eMMC 280 MB/s, Wi-Fi 46 Mbit/s, rolagem do Firefox 53 qps (antes dos
  clocks). Vídeo sem decodificador por hardware; Firefox limitado a H.264.
- `[CONFIRMADO]` Logo e avisos do S-Boot trocados pelo pinguim com
  `wisdom-splash` (`param`, só os bytes das três imagens, no mesmo tamanho e
  formato JPEG); o tablet liga normalmente. Falta confirmar visualmente o que
  aparece na tela. Desfazer: `wisdom-splash restore` com o backup feito antes da
  troca.
- `[CONFIRMADO]` SSH só por chave na unidade de desenvolvimento; não vai na
  imagem da comunidade.
- Fechar o shell root sem senha da USB (`/etc/wisdom/usb-root-shell`) na unidade
  de desenvolvimento.
- Gerar as imagens da comunidade (cartão e eMMC) com `target/image/`.

## Decisões

Em [ARCHITECTURE.md](ARCHITECTURE.md) e [BOOT-STRATEGY.md](BOOT-STRATEGY.md).

## Commits e patches

| Item | Valor |
|---|---|
| Kernel | `57b3b26809588cbf791cb6a1cd8d3db70b2c1fd7` (6.18.65) |
| uniLoader | fixado em `scripts/lib/env.sh`, sem modificação |
| 0001 | importa o DTS do SM-T510 (referência) |
| 0002 | chave USB do S2MU004 |
| 0003, 0004 | binding e DTS do SM-P205 |
| 0005 | inicialização do PHY USB na ordem do fabricante |
| 0006 | recovery como destino de resets inesperados |
| 0007 | console deitado, botões para cima |
| 0008 | símbolos para overlays, nó WLBT, memória do ABOX |
| 0009 | eMMC sem enhanced strobe (funciona) |
| 0010 | pinos de interrupção e de clock das câmeras |
| 0011, 0013 | touch ZT7548: modo 0 e sequência do fabricante |
| 0012 | CMA de 128 MiB e clocks de áudio no perfil do cartão |
| 0014, 0015 | painel e tela pelo DRM, GPU, tampa, modos de reinício |
| 0016, 0017 | identificação da GPU para o Mesa, reinício após falha |
| 0018 | OPPs de CPU com as tensões desta unidade |

## Testes

Tabela em [BUILD.md](BUILD.md). Problemas encontrados e corrigidos na mesma
página.

## Histórico do bring-up

1. Reinício em RECOVERY; log retido e lido, tanto no Android quanto no TWRP
   (Volume Up).
2. Modo download: confirmado. Firmware Samsung: dispensado.
3. Primeiro boot: feito.
4. Console deitado e retorno por `reboot`: feitos (boot 2).
5. microSD: leitura e escrita funcionam (boot 3). O cartão tem um Debian 13
   arm64, que pode servir de sistema.
6. Base de desenvolvimento gravada: entra sozinha no Debian do cartão, eMMC em
   HS400, módulos e overlays ao vivo. kexec descartado por ora, ver
   [BLOCKERS.md](BLOCKERS.md).
7. Câmeras, caneta, som, vibração e Wi-Fi após boot limpo.
8. Periféricos ligando sozinhos no boot do Debian, sem touch e sem Wi-Fi.
9. Medidor de bateria, luz e proximidade, GPU e painel com driver próprio.
