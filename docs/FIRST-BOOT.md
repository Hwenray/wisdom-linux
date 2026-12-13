# Primeiro boot

**Gravar exige backup e autorização de quem é dono do aparelho.** O caminho de
volta está em [RECOVERY.md](RECOVERY.md).

## Resultado do boot 1 (2026-12-13)

`[CONFIRMADO]` O kernel 6.18.65 iniciou no SM-P205 até o shell BusyBox. Imagem
`11830f10…f711`; partição BOOT `32b30eba…fcdf1` (imagem completada com zeros).

| Item | Resultado |
|---|---|
| S-Boot → uniLoader → kernel | funciona |
| CPUs, memória | 8 de 8; 2687 MiB |
| Tela (simpledrm) | 1200x1920, texto nítido, sem rotação (conferido em foto) |
| USB serial | porta no PC 31 s após o comando; shell responde |
| Temperatura | CPU 37 a 38 °C, GPU 37 °C, por 9 minutos |
| Estabilidade | 9 minutos ocioso, sem warning, oops ou stall |
| pstore | log anterior lido |
| Botões | driver carregado, não acionados |
| **eMMC** | **falha: erro -84 ao passar para HS400** |

Ficou 16 minutos no ar, até 39 °C. `[CONFIRMADO]` `reboot` pelo shell abriu o Android em
31 s, com o log deste kernel completo em `pmsg-ramoops-0`.

## Boot 2 (2026-12-13)

Imagem `0e758878…357f`, BOOT `a609018b…089c`: console deitado, 240x75 caracteres segundo
o kernel; confirmação visual pendente. Shell e USB funcionam; a eMMC falha igual.

## Boot 3 (2026-12-13): microSD

Perfil `wisdom-sd`, BOOT `03f5a422…4021`. LDO35 a 3,0 V e LDO2 a 1,8 V. Cartão em SDR50,
100 MHz, 4 bits, igual ao Android, com o nome `mmcblk2`. Com o cartão bloqueado para
escrita: o SHA-256 da partição de 512 MiB foi igual ao calculado no Android, em duas
leituras; 44 MB/s em 512 MiB; nenhum setor escrito.

Escrita, autorizada depois: arquivo aleatório de 256 MiB em cada partição (FAT32 e ext4),
sync, remontagem e cache esvaziado; SHA-256 igual nas duas. Cerca de 9 MB/s na escrita
e 32 a 41 MB/s na leitura com hash. Sem erros de mmc; arquivos de teste removidos. A
partição ext4 contém um Debian 13 arm64 (Raspberry Pi OS), candidato a rootfs.

## Debian a partir do cartão (2026-12-13)

`[CONFIRMADO]` Com o boot 3 no ar, o initramfs passou o controle (`switch_root`) ao Debian
13 arm64 do cartão. systemd completo em 17 s, 149 MiB de RAM, root por USB serial. Única
falha: swap em zram, ausente no kernel. Serviços do Raspberry Pi mascarados só em `/run`.

## Boot 4: base de desenvolvimento (2026-12-13)

`[CONFIRMADO]` A BOOT (partição `75135edb…`) entra sozinha no Debian: shell root por USB em
53 s após o `adb reboot`, nenhum serviço com falha. eMMC em HS400. Overlay e módulos
carregados com o sistema ligado.

Ainda não testado: retorno automático após travamento, panic ou 5 minutos sem shell.

## Boot 5: periféricos (2026-12-13)

`[CONFIRMADO]` BOOT `903991df…` gravada e relida; demais partições inalteradas. 8 CPUs, CMA
de 128 MiB, Debian sem falhas. Câmeras, caneta, vibração, Wi-Fi e Bluetooth testados; no boot
seguinte, com a mesma imagem, alto-falante e microfone. Detalhes em
[DRIVER-STATUS.md](DRIVER-STATUS.md).

## Estado das verificações (2026-12-13)

| Item | Resultado |
|---|---|
| BOOT, RECOVERY, DTB, DTBO e VBMETA gravadas = backups no PC | confere |
| TWRP 3.7.1 para P205: hash interno e ramdisk | íntegro |
| `reboot recovery` ignora BOOT e devolve um sistema com root e adb | confirmado (abre o Android, não o TWRP) |
| TWRP segurando Volume Up: adb root, BOOT legível, log retido | confirmado |
| Log sobrevive ao reset por software | confirmado no kernel stock |
| Kernel da RECOVERY mostra o log do boot anterior | confirmado |
| Odin 3.13.1 e driver USB Samsung | presentes |
| Modo download: Windows reconhece (04E8:685D, modem COM, sem erro) | confirmado por `adb reboot download`; Odin não aberto, entrada por teclas não testada |
| Firmware Samsung completo (P205UBS6CWA2) | ausente; dispensado para o teste |
| Bateria 57 %, 24 °C; SoC 31 °C | adequado |

## Antes

- [ ] `scripts/validate-build.sh` sem falhas; SHA-256 conferido com `build/out/SHA256SUMS`.
- [ ] Cópia de BOOT conferida fora do aparelho (o seu próprio backup, hash conferido).
- [ ] TWRP abrindo por Volume Up + Power.
- [ ] Firmware stock completo e Odin à mão, para o pior caso.
- [ ] Bateria acima de 50 %, aparelho frio.
- [ ] Cabo USB-A → USB-C num PC. Sem driver Type-C, C→C pode não funcionar.

## Gravação (requer autorização)

Pelo TWRP, ou por root a partir do Android, gravar **somente BOOT** com `build/out/boot-wisdom-UNVALIDATED.img`.
Não tocar em DTB, DTBO, RECOVERY, VBMETA nem no bootloader.

## Captura

`scripts/first-boot-watch.ps1 -Out build/evidence/boot1 -Reboot` reinicia e registra USB,
console serial e a volta do adb. Para devolver a BOOT, siga [RECOVERY.md](RECOVERY.md).

## O que observar

| Sinal | Significa |
|---|---|
| Texto do uniLoader na tela | S-Boot aceitou a imagem |
| Log do kernel rolando | kernel e framebuffer funcionam |
| Banner Project Wisdom | userspace |
| Nova porta serial no PC | USB funciona: abrir a 115200 e teclar Enter |
| Logo da Samsung parado | travou antes da tela, ou a tela não atualiza: esperar 60 s pela porta serial |

No terminal serial, digite `shell` e Enter: isso também cancela o retorno automático
ao TWRP, que ocorre 5 minutos após o boot. No shell: `wisdom-diag` mostra o relatório; `dmesg` o log. Copie ambos pelo terminal.
A eMMC está somente leitura.

## Sair

`reboot` entra em RECOVERY, que abre o Android (ver [RECOVERY.md](RECOVERY.md)). Se travar, esperar 7 minutos e seguir [RECOVERY.md](RECOVERY.md). Copiar `/sys/fs/pstore/*` **antes** de qualquer outro
reboot e só então restaurar BOOT.
