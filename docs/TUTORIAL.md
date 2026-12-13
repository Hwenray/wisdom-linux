# Instalar o Linux no SM-P205

Guia do que eu fiz no meu tablet. Leia tudo antes de começar. Se algo der errado,
o caminho de volta está em [RECOVERY.md](RECOVERY.md).

## O que você precisa

- Um SM-P205 com bootloader desbloqueado. O meu estava em `verifiedbootstate`
  laranja, com o `vbmeta` desativado.
- Um PC com Linux, ou Windows com Git Bash. O build também funciona no Cygwin
  portátil que o `scripts/setup-env.sh` instala.
- Cabo USB-A para USB-C. Cabo C para C pode não funcionar, porque o kernel ainda
  não tem driver de Type-C.
- TWRP para o SM-P205 e uma cópia do firmware stock, se possível.
- Bateria acima de 50 % e o tablet frio.
- Backup da BOOT, da RECOVERY, do DTB, do DTBO e do VBMETA. Sem isso, não
  continue.

## 1. Backup

Com Android e root:

```sh
su -c 'dd if=/dev/block/by-name/boot     of=/data/local/tmp/boot.bak'
su -c 'dd if=/dev/block/by-name/recovery of=/data/local/tmp/recovery.bak'
su -c 'dd if=/dev/block/by-name/dtb      of=/data/local/tmp/dtb.bak'
su -c 'dd if=/dev/block/by-name/dtbo     of=/data/local/tmp/dtbo.bak'
su -c 'dd if=/dev/block/by-name/vbmeta   of=/data/local/tmp/vbmeta.bak'
adb pull /data/local/tmp/boot.bak
adb pull /data/local/tmp/recovery.bak
adb pull /data/local/tmp/dtb.bak
adb pull /data/local/tmp/dtbo.bak
adb pull /data/local/tmp/vbmeta.bak
```

Confira o SHA-256 de cada arquivo e guarde fora do tablet. A partição `param`
também merece backup se você for mexer no logo do boot.

## 2. Compilar

No PC:

```sh
git clone <este-repositorio> wisdom-linux
cd wisdom-linux
bash scripts/setup-env.sh
bash scripts/build-kernel.sh wisdom
bash scripts/build-dtb.sh
bash scripts/build-bootimg.sh wisdom
```

O resultado é `build/out/boot-wisdom-UNVALIDATED.img`. O nome é de propósito:
compilar não prova que a imagem serve para o seu tablet.

Se quiser o sistema Debian completo, monte também os módulos, os overlays e o
pacote de arquivos do sistema:

```sh
bash scripts/build-modules.sh
bash scripts/build-wlbt.sh
bash scripts/build-overlays.sh
bash scripts/build-target.sh
```

O `build-wlbt.sh` precisa do ztOS na revisão fixada:

```sh
git clone https://github.com/madesh-ops/ztOS research/ztos/ztOS
git -C research/ztos/ztOS checkout 9c61302
```

O resultado útil é `build/out/target.tar.gz`.

## 3. Gravar a BOOT

Grave **somente a partição BOOT**. Não toque em DTB, DTBO, RECOVERY, VBMETA,
`param` nem no bootloader.

Pelo TWRP, com o tablet no recovery:

```sh
adb push build/out/boot-wisdom-UNVALIDATED.img /tmp/
adb shell 'dd if=/tmp/boot-wisdom-UNVALIDATED.img of=/dev/block/by-name/boot bs=1M'
adb shell sync
```

Ou, no menu do TWRP: *Install → Install Image → Boot*, escolhendo a imagem.

Confira o SHA-256 da partição depois de gravar, se quiser ter certeza:

```sh
adb shell 'sha256sum /dev/block/by-name/boot'
```

## 4. Primeiro boot

1. Desconecte o cabo, segure Power até a tela apagar e ligue normalmente.
2. Conecte o cabo USB ao PC.
3. Abra a porta serial que aparecer. No Linux, `dmesg` mostra o nome; no Windows,
   o Gerenciador de Dispositivos mostra a COM.
4. Configure 115200 8N1 e tecle Enter.

A porta costuma aparecer perto de 31 segundos depois do boot. Se aparecer o logo
da Samsung parado, espere pelo menos 60 segundos antes de concluir que travou.

No terminal, digite:

```
shell
```

Isso abre o shell do initramfs e cancela o retorno automático ao recovery. Se
você não abrir um shell em 5 minutos, o guarda reinicia em RECOVERY para
preservar o log.

Dentro do shell:

```sh
wisdom-diag        # relatório curto do que foi detectado
dmesg              # log do kernel
cat /proc/partitions
```

A eMMC fica somente leitura nesse estágio. É normal.

Para sair, `reboot` vai para a RECOVERY. O Android (ou o TWRP) abre de lá. O log
do boot anterior fica em `/sys/fs/pstore/`; copie antes de outro reboot.

## 5. Instalar o Debian

O jeito mais seguro é usar um cartão microSD. A eMMC também funciona, mas exige
formatar a partição `userdata` e perder o que houver nela.

### No cartão

Num Linux arm64 (ou no próprio tablet, se ele já estiver rodando um sistema),
prepare o cartão:

```sh
lsblk
sudo parted /dev/sdX --script mklabel msdos
sudo parted /dev/sdX --script mkpart primary fat32 1MiB 513MiB
sudo parted /dev/sdX --script mkpart primary ext4 513MiB 100%
sudo mkfs.vfat -F32 /dev/sdX1
sudo mkfs.ext4 -L wisdom-root /dev/sdX2
```

O rótulo `wisdom-root` é o que o initramfs procura. Sem ele, o cartão não é
usado como sistema.

Monte a partição ext4 e rode os scripts do repositório:

```sh
sudo mount /dev/sdX2 /mnt
sudo target/image/mkrootfs /mnt
sudo target/image/mkimage /mnt build/out/target.tar.gz
sudo umount /mnt
```

O `mkrootfs` faz um Debian 13 arm64 com XFCE via `debootstrap`. Precisa de rede
e de alguns GB livres. Num PC x86, o `debootstrap` arm64 precisa de
`qemu-user-static` e `binfmt_misc`; no tablet, roda nativo.

O `mkimage` instala o `target.tar.gz` por cima, ajusta locale, hostname, fstab e
remove as chaves de SSH e o machine-id para o sistema não nascer igual em dois
tablets.

Coloque o cartão no tablet e ligue. O initramfs encontra a partição
`wisdom-root`, faz `switch_root` e o systemd assume. O primeiro boot é mais
demorado.

### Na eMMC

A unidade de desenvolvimento usa a partição `userdata` com o rótulo
`wisdom-root`. O procedimento é o mesmo, mas você não consegue formatar a
partição em uso: faça pelo TWRP ou por um sistema no cartão. Isso apaga o
Android e todos os dados. Não existe procedimento detalhado documentado para
essa etapa; se não tiver certeza, fique no cartão.

## 6. Firmware

O firmware é proprietário e não vem no repositório. Extraia do seu próprio
tablet, com Android e root:

```sh
adb shell su -c 'tar -C /vendor -cf /data/local/tmp/wisdom-fw.tar firmware etc/wifi'
adb pull /data/local/tmp/wisdom-fw.tar
adb shell su -c 'rm /data/local/tmp/wisdom-fw.tar'
```

No sistema instalado, copie os arquivos usados para `/opt/wisdom/firmware`
(sem subpastas):

```sh
sudo mkdir -p /opt/wisdom/firmware
sudo cp mx140.bin mx140_t.bin mx140_wlan.hcf mx140_bt.hcf \
       AP_AUDIO_SLSI.bin APBargeIn_AUDIO_SLSI.bin \
       calliope_dram.bin calliope_sram.bin \
       /opt/wisdom/firmware/
```

A lista completa e os hashes estão em [FIRMWARE.md](FIRMWARE.md). O
`Tfa9872.cnt` não é usado pelo driver do amplificador.

## 7. Ligar os periféricos

O `wisdom-devices.service` liga os grupos no boot. A escolha fica em
`/opt/wisdom/devices.conf`:

```
EARLY="dvfs display gpu battery pen"
DEVICES="sound camera accelerometer light wireless"
```

`touch` fica de fora no meu tablet porque o painel está quebrado. Se o seu estiver
bom, pode acrescentar `touch`.

Para ligar na mão:

```sh
sudo /opt/wisdom/bin/wisdom-devices early
sudo /opt/wisdom/bin/wisdom-devices
sudo /opt/wisdom/bin/wisdom-wireless
sudo /opt/wisdom/bin/wisdom-sound
```

Wi-Fi e Bluetooth usam o firmware de `/opt/wisdom/firmware`. O
`wisdom-wireless` reinicia o chip algumas vezes porque o S-Boot o deixa
energizado pela metade; isso é normal.

## 8. Atualizar

Para uma atualização do kernel:

```sh
bash scripts/build-kernel.sh wisdom
bash scripts/build-bootimg.sh wisdom
```

Grave a nova BOOT como no passo 3 e reinicie. Para atualizar módulos, overlays e
arquivos do sistema, refaça o `target.tar.gz`, monte a partição do sistema e rode
o `mkimage` de novo:

```sh
sudo mount /dev/sdX2 /mnt
sudo target/image/mkimage /mnt build/out/target.tar.gz
sudo umount /mnt
```

## Se der errado

| Sintoma | O que fazer |
|---|---|
| Nenhuma porta serial aparece | confira o cabo (A para C), espere 60 s, veja se o tablet está ligado; tente outro PC |
| Logo da Samsung parado | o kernel não chegou ao USB; espere 60 s e leia o log da RECOVERY |
| Reinicia em laço | o guarda está devolvendo ao recovery; leia `/sys/fs/pstore/` antes de outro reboot |
| Bootloop depois de gravar | restaure a BOOT do seu backup pelo TWRP |
| TWRP não abre | modo download e grave o seu `boot.img` pelo Odin, sem Re-Partition |
| Wi-Fi não sobe | confira `/opt/wisdom/firmware`; rode `wisdom-wireless` e veja a mensagem |
| DVFS não carrega | seu chip não é ASV 7/tabela 20; os clocks ficam fixos, e isso é seguro |
| eMMC somente leitura | é o comportamento esperado, exceto na partição `wisdom-root` |

O caminho de volta completo está em [RECOVERY.md](RECOVERY.md). Se o tablet
travar de vez, Volume Down + Power por cerca de 7 segundos e depois Volume Up +
Power para entrar no recovery.
