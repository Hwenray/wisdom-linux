# FIRMWARE.md — Firmware do SM-P205

## 1. Regra

O firmware é **proprietário da Samsung (e da NXP, no amplificador)** e não é
distribuído neste repositório. Cada usuário extrai o seu do próprio aparelho,
como o Android faz, e mantém os arquivos fora do Git. O `.gitignore` ignora
`/firmware/` e `*.hcf`.

Nenhum binário da Samsung é publicado aqui: nem firmware, nem imagem de boot ou
recovery, nem DTB/DTBO, nem módulo `.ko` do sistema original.

## 2. Onde o firmware vive no Android `[CONFIRMADO]`

| Caminho | Acessível a `shell`? | Conteúdo |
|---|---|---|
| `/vendor/etc/wifi/` | sim | firmware SCSC (`mx140`) + HCFs + configs WPA |
| `/vendor/firmware/` | **não** (0700) | áudio, DSP, MFC, câmera |
| `/vendor/lib/modules/` | sim | **vazio** — o kernel stock é 100 % built-in |
| `/odm/firmware`, `/lib/firmware` | não existem | — |

O kernel stock não tem um único módulo carregável (`/proc/modules` vazio). Todo
driver é embutido. `[CONFIRMADO]`

## 3. Inventário

Arquivos usados por este port (tamanho e SHA-256 conferidos na unidade de
desenvolvimento):

| Arquivo | Tamanho | SHA-256 | Hardware | Quem pede |
|---|---|---|---|---|
| `mx140.bin` | 1.360.017 | `2cc929186c161f9ddd2ed52bfec6181e2a9a9cde85dada4b1625b60ed7d95474` | SCSC WLBT (M4) | `zrn-wlbt` |
| `mx140_t.bin` | 278.673 | `f8d76ea386280fd829a7adb9137eaa3868d4acd995acc2eef90467cd6f229546` | SCSC (variante T) | `zrn-wlbt` |
| `mx140_wlan.hcf` | 3.994 | `ad36230559244cd6032bbf3b8887cdd12b81f2bbad2c4c9dd716b495872402ad` | WLAN config | `scsc_wlan` |
| `mx140_bt.hcf` | 136 | `bf8d2cbdbc86acd53dabb2994a211470f730743a05c643319f0377d3d62a47d5` | BT config | `scsc_bt` |
| `tfadsp.bin` | 77.140 | `faa243019410737f72e757c5309ec3edd9f28fd01af866980e62adb4fe72be7e` | TFA98xx DSP | não usado pelo `wisdom-amp` |
| `AP_AUDIO_SLSI.bin` | 62.526 | `fb2821eafbe23163efb79c169c6d1e39d14c5b7ed9032f992599e24dd367be77` | ABOX | `exynos7885-abox-rproc` |
| `APBargeIn_AUDIO_SLSI.bin` | 9.184 | `d3fbe79668d9d72e19fac73efd0b189049fa6b1aae20b2271b5078a8394b0c1b` | ABOX (barge-in) | `exynos7885-abox-rproc` |
| `calliope_dram.bin` | 2.018.400 | `f35ec94146fe476c765f6fc8254be112fc38f0f3d2b821c74c675bb23fed62e5` | ABOX DSP code+data | `exynos7885-abox-rproc` |
| `calliope_sram.bin` | 28.544 | `df08279adb9f6758ea89a7fe02321c4048a6b6f02389510e92b3a7a465c3fa8d` | ABOX SRAM | `exynos7885-abox-rproc` |
| `mfc_fw.bin` | 786.660 | `bbdeb79ce68ec509549d6f00701c1d55b0835d371f8403e6a5a7f40bc05f5cb4` | MFC (vídeo) | driver `s5p-mfc` v11 habilitado no DT padrão do SM-P200 (H.264 e HEVC 8-bit validadas) |

Nota (SM-P200): o `mfc_fw.bin` extraído do `/vendor/firmware` de um SM-P200 tem 778.744 bytes e SHA-256
`a597fb362b8d5459c311814030d515afa89226563708203fa155cd1875c6522b`. O driver `s5p-mfc` (variante v11) carrega-o como
`/lib/firmware/s5p-mfc-v11.fw`; veja [P200.md](P200.md), seção *Video codec (MFC v11.2)*.

### Não extraídos de propósito

| Arquivo | Motivo |
|---|---|
| `/vendor/firmware/Tfa9872.cnt` | calibração do alto-falante; pode conter dados individuais |
| `/vendor/firmware/Tfa9896.cnt` | idem |
| `/vendor/firmware/fimc_is_lib.bin` | biblioteca de câmera, não necessária |
| `/vendor/firmware/fimc_is_rta.bin` | idem |
| `/vendor/firmware/setfile_*.bin` | tuning de câmera por módulo (individual) |
| partição `radio` | firmware de modem; não redistribuível |

## 4. Como extrair do seu aparelho

Com Android e root (`su`), copie para um diretório temporário e puxe pelo `adb`:

```sh
adb shell su -c 'tar -C /vendor -cf /data/local/tmp/wisdom-fw.tar firmware etc/wifi'
adb pull /data/local/tmp/wisdom-fw.tar
adb shell su -c 'rm /data/local/tmp/wisdom-fw.tar'
```

Confira os arquivos e os hashes contra a tabela acima. No sistema Linux
instalado, coloque os arquivos usados **planos** em `/opt/wisdom/firmware`; os
scripts `wisdom-sound` e `wisdom-wireless` apontam
`/sys/module/firmware_class/parameters/path` para lá.

`mx140_t_wlan*.hcf` são variantes regionais; o port usa `mx140_wlan.hcf` e
`mx140_bt.hcf`. O firmware do modem não é necessário e não deve ser copiado.

## 5. Licença e redistribuição

| Blob | Origem | Licença | Redistribuir? |
|---|---|---|---|
| `mx140*.bin`, `*.hcf` | Samsung | proprietária, sem licença de redistribuição | **não** |
| `tfadsp.bin`, `Tfa98xx.cnt` | NXP | proprietária | **não** |
| `AP_*_AUDIO_SLSI.bin`, `calliope_*` | Samsung | proprietária | **não** |
| `mfc_fw.bin` | Samsung | proprietária | **não** |
| `fimc_is_*`, `setfile_*` | Samsung | proprietária | **não** |

Regra prática: o firmware é carregado da cópia local do usuário, como o Android
fazia a partir de `/vendor/firmware`. O repositório não o versiona.

## 6. O que não tem firmware

Não existe blob separado para GPU, display ou touch: esses blocos não usam
firmware carregável neste SoC. A GPU usa o driver do espaço do usuário (Mesa); a
inicialização do painel está no driver do kernel, extraída do driver stock e
incorporada ao patch 0014.
