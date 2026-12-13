# Estratégia de boot

O caminho descrito aqui foi o escolhido e está em uso. Gravar uma imagem exige
backup e um caminho de volta; ver [RECOVERY.md](RECOVERY.md).

## Alternativas avaliadas

| Caminho | Conclusão |
|---|---|
| **uniLoader na partição BOOT** | escolhido. TWRP fica em RECOVERY e restaura BOOT. Usado no T510 e no M20, mesmo SoC |
| Kernel direto no boot.img | o S-Boot entrega DT stock + DTBO; trocar essas partições quebraria também o TWRP |
| uniLoader na partição RECOVERY | alternativa, mas perde-se o TWRP durante o teste |
| kexec a partir do Android | `[CONFIRMADO]` o kernel stock não tem `CONFIG_KEXEC` |
| Odin / Heimdall | gravam pelo modo download, sem precisar de sistema. Reserva para recuperação |

## BOOT ou RECOVERY

A auditoria inicial sugeria RECOVERY; a escolha foi BOOT, e funcionou.

| | BOOT (usado) | RECOVERY |
|---|---|---|
| Android durante o teste | parado até restaurar BOOT | continua iniciando normalmente |
| TWRP durante o teste | disponível: restaura BOOT e lê o ramoops | perdido |
| Rota de volta | TWRP, sem PC | Odin, ou Android com root |
| `reboot` do nosso shell | cai no TWRP/Android de recovery | voltaria ao nosso kernel; mudar `mode-normal` para `0x12345670` antes |

## uniLoader

Não foi necessária uma placa nova: a `gta3xl` tem o mesmo SoC e o mesmo
endereçamento de framebuffer, e funciona. `[CONFIRMADO]` A escrita que ela faz no
controlador de tela serve ao painel do wisdom.

O projeto uniLoader restringe o uso do seu código: ele é usado **sem
modificação**, só com `configs/uniloader-wisdom_defconfig`. Se for
preciso uma placa `wisdom`, ela deve ser escrita fora deste repositório.

## Verificação (AVB)

`[CONFIRMADO]` O bootloader está desbloqueado (estado laranja) e o `vbmeta` tem a
verificação desativada. `[CONFIRMADO]` O S-Boot aceita a nossa imagem; ela repete
os campos de cabeçalho da stock.

## Saída de diagnóstico, em ordem de utilidade

1. **USB serial** (`ttyGS0`). Depende dos patches 0002 (chave D+/D− do S2MU004) e
   0005 (PHY). `[CONFIRMADO]` A porta aparece no PC cerca de 31 s após o boot.
2. **Tela**, pelo framebuffer que o S-Boot deixa ligado e, depois, pelo DRM.
3. **ramoops** em `0x91500000`, o mesmo endereço do stock. `[CONFIRMADO]` Após um
   reset por software, o log do kernel anterior aparece em
   `/sys/fs/pstore/pmsg-ramoops-0`.
4. **UART** `ttySAC2` 115200, com cabo JIG.

## Riscos

| Risco | Mitigação |
|---|---|
| Tela apagada | USB e ramoops |
| Travamento antes do USB | panic e CPU travada reiniciam por software; ver [RECOVERY.md](RECOVERY.md) |
| Reboot em laço | o kernel arma recovery em INFORM3 logo no início (patch 0006), então um panic também cai no TWRP |
| Região `0xE0000000` (13 MiB) de uso desconhecido | reservada |
| Carga da bateria sem controle do kernel | nenhum driver de carregador; valem os ajustes do S-Boot. Testar com mais de 50 % e por pouco tempo |
| Aquecimento | DVFS só no chip previsto; TMU ativo com freio em 76 °C e corte em 115 °C |

## O que o initramfs garante

- A eMMC é marcada somente leitura antes de qualquer shell, exceto a partição de
  um sistema `wisdom-root`.
- O log anterior é copiado para `/run/pstore` antes que algo o sobrescreva.
- Sem sistema no cartão ou na eMMC, o aparelho fica no shell de diagnóstico em
  vez de reiniciar em laço.
- O guarda reinicia em RECOVERY após 5 minutos sem shell ou acima de 85 °C, para
  preservar o log na RAM.
