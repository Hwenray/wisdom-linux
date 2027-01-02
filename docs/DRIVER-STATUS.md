# Estado dos drivers

Este documento descreve o que funciona **neste port** e o que ainda falta.
Linhas marcadas `[CONFIRMADO]` sem menção a SM-P205 são do bring-up inicial;
**para o estado atual do SM-P200 vale [P200.md](P200.md)** e
`wisdom-rootfs/docs/DAILY-USE.md` §0, que registram o MFC v11.2, o
`wisdom-charger`, o VEML3328/auto-brilho, a auto-rotação, o touch validado e o
initramfs com replay de journal. [PROGRESS.md](PROGRESS.md) e
[FIRST-BOOT.md](FIRST-BOOT.md) são registros históricos do SM-P205.

Legenda: `[CONFIRMADO]` testado no SM-P205 (salvo indicação SM-P200);
`[INFERIDO]` derivado de dados; `[HIPÓTESE]` a testar; `DESCONHECIDO` sem fonte.

## Componentes

| Componente | Estado | Observação |
|---|---|---|
| CPU, GIC, timer, PSCI, pinctrl | funciona `[CONFIRMADO]` | 8 CPUs, 2687 MiB vistos |
| Framebuffer do S-Boot (simpledrm) | funciona `[CONFIRMADO]` | usado no primeiro boot |
| Tela DRM (DPU/DSIM, painel HX8279D) | funciona `[CONFIRMADO]` | 1200 × 1920, 60 Hz, brilho por DCS |
| GPU (Panfrost, Mali-G71 MP2) | funciona `[CONFIRMADO]` | Xorg acelerado; WebRender com defeito |
| USB gadget serial (DWC3 + PHY + chave S2MU004) | funciona `[CONFIRMADO]` | patches 0002 e 0005 |
| eMMC | funciona `[CONFIRMADO]` | HS400 por tuning HS200, 280 MB/s; escrita liberada só para `wisdom-root` |
| microSD | funciona `[CONFIRMADO]` | SDR50, 4 bits; leitura e escrita conferidas |
| Wi-Fi 2,4 GHz (SCSC) | funciona `[CONFIRMADO]` | WPA2, 34–56 Mbit/s, 200 pings sem perda; 5 GHz não habilitado |
| Bluetooth 5.0 (SCSC) | funciona `[CONFIRMADO]` | teclado LE pareado e reconectado |
| Acelerômetro LIS2DS12 | funciona `[CONFIRMADO]` | 0,97 g parado; no SM-P200 dirige a auto-rotação do Phosh (4 direções, 35°/5°, ver P200.md e DAILY-USE.md §15) |
| Sensor de luz VEML3328 | funciona `[CONFIRMADO]` no SM-P200 | `wisdom-light` → `iio-sensor-proxy` → auto-brilho Phosh 0.59 (9 faixas, ver DAILY-USE.md §14, §16) |
| Proximidade SX9330 | sem driver | — |
| Térmico (TMU) | funciona `[CONFIRMADO]` | leituras coerentes com o Android; freio em 76 °C, corte em 115 °C |
| Botões Volume Up, Volume Down, Power | funcionam `[CONFIRMADO]` | — |
| UART | no kernel | exige cabo próprio; não exposta na carcaça |
| ramoops e reinício em RECOVERY | funciona `[CONFIRMADO]` | retorno automático após travamento |
| Medidor de bateria S2MU004 | funciona `[CONFIRMADO]` | driver somente leitura (`wisdom-battery`) |
| Carregador S2MU004 | funciona `[CONFIRMADO]` no fork SM-P200 | driver `wisdom-charger`; limite de entrada pelo Rp do Type-C (500/1500/2500 mA) |
| Suspensão | não iniciada | nenhum port do 7885 resolveu |
| Caneta Wacom W9019 | funciona `[CONFIRMADO]` | posição, pressão 0–4095, ponta e aproximação; só parte do sensor na unidade de desenvolvimento |
| Touch Zinitix ZT7548 | funciona `[CONFIRMADO]` no SM-P200 | painel da unidade SM-P205 danificado; no SM-P200 touch, dedo e gestos validados |
| Alto-falante TFA9872 | toca `[CONFIRMADO]` | potência limitada por hardware, sem a proteção do DSP |
| Microfone principal (MIC1) | grava `[CONFIRMADO]` | — |
| Segunda entrada (MIC2) | capta ~4 % do nível da MIC1 `[CONFIRMADO]` | pode ser acoplamento; não confirmado |
| Fone de ouvido | fluxo roda sem erro `[CONFIRMADO]` | saída não ouvida; testar com um fone |
| Câmeras S5K4HA e S5K5E9 | imagem RAW nas duas `[CONFIRMADO]` | 30 qps; foco traseiro funciona; falta ISP |
| Motor de vibração (SM-P205) | funciona `[CONFIRMADO]` | a SM-P200 não tem motor |
| Modem | não iniciado | memória reservada; fora de escopo |
| GNSS | sem driver | memória reservada; fora de escopo |
| Decodificação de vídeo (MFC v11.2) | **funciona `[CONFIRMADO]` no SM-P200** | `s5p-mfc-dec` (/dev/video0) no DT padrão, H.264 e HEVC 8-bit bit-exact via `v4l2m2m-copy`, 1080p60 com `bili`/mpv; sem encoder, sem 10-bit, sem SysMMU; ver [P200.md](P200.md) |

## O que ainda não existe no mainline

| Bloco | Situação | Onde está o código que serve |
|---|---|---|
| PHY USB 2.0 + DWC3 do 7885 | série de 13 patches em revisão na LKML; aplicada aqui fora da árvore | patch 0005 e base fixada |
| ACPM do 7885, reguladores S2MPU08 | só no fork | base fixada |
| DPU/DSIM e painel HX8279D | só no fork e neste projeto | patches 0014, 0015 |
| Mali-G71 (Panfrost) | driver no mainline; domínio de energia e DVFS no fork | `wisdom-dvfs` + overlays |
| TMU e DVFS de CPU | não no mainline | base fixada e patch 0018 |
| Wi-Fi/BT SCSC, ABOX, câmeras | não no mainline | ztOS (SCSC) e base fixada |
| S2MU004 (chave USB, medidor) | não no mainline | patches 0002 e `wisdom-battery` |
| DTS do SM-P205 | não no mainline | patches 0003, 0004 |

## Som

No tablet, `/opt/wisdom/bin/wisdom-sound` liga a placa. `[CONFIRMADO]` Tom de
1 kHz no alto-falante medido pelo microfone: 1,1 em silêncio, 182 com amplitude
1600, 367 com 3200; 197 com metade do ganho. O som foi ouvido.

`[CONFIRMADO]` No Android a proteção do falante (excursão e temperatura da
bobina) roda no DSP, com 8,5 V do elevador do TFA9872. O `wisdom-amp` não tem
esse algoritmo, então limita no hardware: elevador sempre desligado (a saída não
passa da tensão da bateria) e ganho máximo 78, contra 208 do fabricante (padrão
26). Não desvia a proteção de sobretensão, ao contrário do driver stock, nem
desbloqueia a memória de calibração. Bobina calibrada de fábrica: 6,98 Ω.
Potência nominal do falante: `DESCONHECIDO`.

Só uma saída toca por vez (`Playback Output`), seguindo o conector do fone.

## Ligação automática no Debian

`[CONFIRMADO]` `wisdom-devices.service` (em `target/systemd/`) liga som, caneta,
vibrador, câmeras e acelerômetro no boot, depois do console USB. Num boot limpo
os quatro grupos subiram em 8 s, sem unidade com falha, e o alto-falante tocou.
A escolha fica em `/opt/wisdom/devices.conf`; `touch` e `wireless` são opções
desligadas por padrão. Se um grupo derrubar o sistema ao iniciar, o boot seguinte
o pula (marca `/var/lib/wisdom/starting.NOME`); esse caminho de recuperação ainda
não foi exercitado.

`[CONFIRMADO]` Com a caneta ligada e o touch fora, 180 s com o tablet parado
deram 0 eventos em todas as entradas: a caneta usa outro chip e outro sensor, e
não herda os toques falsos.

`[CONFIRMADO]` Na unidade de desenvolvimento `wireless` também está na lista.
Após um boot limpo, tudo junto: Wi-Fi conectou sozinho (10 pings, 0 perdas),
Bluetooth achou aparelhos, alto-falante, microfone (`plughw:Pen,1`), vibrador e
câmera traseira responderam, sem unidade com falha.

## Touch

`[CONFIRMADO]` Com a configuração incompleta, contatos falsos numa faixa fixa
ocupavam os 5 lugares lidos. Com a sequência do fabricante (10 contatos, tampa
aberta, USB presente, atrasos maiores) restou um ponto falso intermitente, perto
de x=565, y=1510.

`[CONFIRMADO]` O painel da unidade de desenvolvimento já estava quebrado: o dedo
não funciona e há toques falsos. Por isso o acompanhamento do dedo **não está
validado**, e o touch tem overlay próprio: `wisdom-load touch.dtbo; wisdom-load
zinitix`. Nessa unidade, não aplicar. A caneta só responde em parte da tela, x
6296–10764 de 10764 nas unidades do sensor.

## Câmeras

`[CONFIRMADO]` Frontal S5K5E9 2592×1944 a 29,9 qps; traseira S5K4HA 3264×2448 a
30 qps, com o motor de foco DW9808 (nitidez de 439 para 891).
`wisdom-raw2png` converte uma captura.

## eMMC: erro -84, resolvido

`[CONFIRMADO]` O driver não implementa enhanced strobe. Sem pedir esse modo
(patch 0009), a eMMC entra em HS400 por tuning HS200 e lê sem erros. O
initramfs deixa a eMMC somente leitura, com exceção da partição de um sistema
`wisdom-root`.

## Wi-Fi e Bluetooth

`[CONFIRMADO]` Com os módulos do ztOS (`9c61302`, adaptados ao 6.18 em
`patches/wlbt/`) e o firmware do próprio tablet: `MM_START_IND` em 24 ms, Wi-Fi
2,4 GHz vê redes, Bluetooth 5.0 vê aparelhos, os dois ao mesmo tempo. Nenhum
pedido de tensão ao ACPM foi enviado.

`[CONFIRMADO]` O S-Boot deixa o chip energizado sem iniciar (`WIFI_CTRL_NS =
0x100ea2`). A primeira chamada só o desliga, a segunda não responde, a terceira
inicia.

`[CONFIRMADO]` O driver só habilita 2,4 GHz (`5:'N'`). Pareamento, consumo e uso
longo não foram testados em todos os perfis; um teclado LE pareia e reconecta.
Funciona a partir de um boot limpo. No tablet: `/opt/wisdom/bin/wisdom-wireless`.

## Medidor de bateria: compatibilidade

`[CONFIRMADO NO CÓDIGO]` Comparando o driver stock do S2MU004 com o
`s2mu005_fg.c`: todos os 14 registradores usados têm o mesmo endereço, e as
fórmulas de tensão (`>>13`) e de corrente (`>>12`, sinal invertido) são iguais.
O ztOS relata leitura funcional no M20, que usa o mesmo chip.

Ressalvas:

- O driver da base **não** é somente leitura: para medir temperatura ele grava o
  seletor `MONOUT_SEL` (0x0c) em 16 bits; o driver stock grava só o byte baixo.
  Para o S2MU004, o `wisdom-battery` não escreve no medidor.
- `[HIPÓTESE]` a leitura no wisdom. Confirmar com `FG_ID` (0x48) e comparar com
  o Android.
- O relatório de pesquisa cita i2c-7; no kernel mainline é `i2c_0`
  (`13830000`).
