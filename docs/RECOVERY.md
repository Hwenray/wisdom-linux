# Recuperação

Regra: a única partição que o experimento altera é **BOOT**. Restaurá-la volta ao
sistema anterior. O caminho de volta tem de existir **antes** de gravar.

## O que a partição RECOVERY faz

`[CONFIRMADO]` Teste com `adb reboot recovery`, sem gravar nada. A imagem de
desenvolvimento é TWRP **com Magisk em modo recovery** (`RECOVERYMODE=true`):

| Ao entrar em RECOVERY | Resultado |
|---|---|
| sem tecla | Android normal, com root e adb, sobre o kernel da RECOVERY |
| segurando Volume Up desde a tela apagar | TWRP, com adb root e `pmsg-ramoops-0` do boot anterior |

Ou seja, com a nossa imagem em BOOT, o retorno automático abre o **Android**, sem
usar o conteúdo de BOOT. De lá se leem os logs e se restaura BOOT, tudo por adb e
sem teclas.

## Logs

**Não desligue o aparelho antes de salvar o log.** Evidência do `last_kmsg`:

| Tipo de reset | RAM e log |
|---|---|
| Por software (`RST_STAT 0x20000000`) | `[CONFIRMADO]` duas vezes. O kernel seguinte mostrou em `pmsg-ramoops-0` registros do instante do desligamento anterior, e o `last_kmsg` trouxe o marcador gravado antes do reset |
| Aparelho desligado e religado (`0x10000`) | `[CONFIRMADO]` ramoops inválido, log perdido |
| Volume Down + Power (`0x10000`, `PWRONSRC` = MRST) | `[CONFIRMADO]` uma vez, a partir do modo download: o kernel seguinte achou o buffer do ramoops válido, mas o log do S-Boot voltou com alguns caracteres trocados |

Por isso a imagem reinicia sozinha em RECOVERY após panic, CPU travada, mais de
85 °C ou 5 minutos sem shell. **Espere 7 minutos antes de forçar qualquer tecla.**

O reset por teclas zera INFORM3: o aparelho volta a iniciar BOOT, ou seja, a nossa
imagem, que sobrescreveria o log. Depois dele, segurar Volume Up + Power para
entrar em RECOVERY já no primeiro boot. Um barramento totalmente travado escapa
disso: não há watchdog de hardware configurado.

## Salvar as evidências (antes de tudo)

Copiar com `adb exec-out "su -c 'cat …'"`: `/sys/fs/pstore/*`,
`/proc/last_kmsg` e `dmesg`. O log do nosso kernel aparece como
`pmsg-ramoops-0`; um panic, como `dmesg-ramoops-0`. Um segundo reinício pode
apagá-los. Só depois restaurar BOOT.

## Kit de recuperação

Prepare, antes de qualquer gravação:

- imagens de BOOT, RECOVERY, DTB, DTBO e VBMETA do **seu** aparelho, com
  SHA-256 conferido fora dele;
- TWRP para SM-P205 e o firmware stock completo, se possível;
- Odin (Windows) ou Heimdall (Linux/macOS) e o cabo USB;
- bateria acima de 50 % e aparelho frio.

Backup somente leitura, a partir de um Android com root:

```sh
su -c 'dd if=/dev/block/by-name/boot     of=/data/local/tmp/boot.bak'
su -c 'dd if=/dev/block/by-name/recovery of=/data/local/tmp/recovery.bak'
su -c 'dd if=/dev/block/by-name/dtb      of=/data/local/tmp/dtb.bak'
su -c 'dd if=/dev/block/by-name/dtbo     of=/data/local/tmp/dtbo.bak'
su -c 'dd if=/dev/block/by-name/vbmeta   of=/data/local/tmp/vbmeta.bak'
```

Depois `adb pull` e conferir o SHA-256. Guarde fora do tablet.

## Situações

| Situação | Ação |
|---|---|
| Kernel chegou ao shell, ou reiniciou sozinho | abre o Android via RECOVERY; salvar logs; gravar o seu `boot.img` em `/dev/block/by-name/boot` como root e conferir o SHA-256 |
| Travado há mais de 7 min | Volume Down + Power ~7 s, depois Volume Up + Power → RECOVERY |
| TWRP não abre | modo download (Volume Up + Volume Down ao ligar o cabo) e gravar o seu BOOT no campo AP, com Re-Partition desligado |
| Modo download não responde | deixar a bateria descarregar ou usar cabo JIG |

Os atalhos de teclas são `[INFERIDO]` do comportamento Samsung; confirme-os
**antes** do teste.

Restaurar BOOT no TWRP: *Install → Install Image → Boot*, com o seu backup.
Confira antes o SHA-256.

## Regra de ouro

O único jeito de brick permanente é tocar em `bota0/bota1/bota2/bota3`, `efs`,
`cpefs`, `param`, `up_param`, `radio`, `m9kefs*`, RPMB ou no próprio bootloader.
`boot`, `recovery`, `dtb`, `dtbo`, `vbmeta`, `system` e `userdata` são
recuperáveis. A exceção controlada é o `wisdom-splash`, que altera somente os
JPEGs dentro do `param` — e mesmo assim exige backup; ver
[PARTITIONS.md](PARTITIONS.md).

Nunca: relockar o bootloader, gravar EFS, usar PIT com repartição ou "Nand
Erase". O modo download é a garantia final: enquanto o BROM/S-Boot estiver
intacto, o aparelho é recuperável pelo PC.
