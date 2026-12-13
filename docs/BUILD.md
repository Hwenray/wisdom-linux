# Compilar e validar

Nada aqui grava no tablet. Compilar e testar são operações offline; a gravação,
quando autorizada, está em [FIRST-BOOT.md](FIRST-BOOT.md).

## Requisitos

- Linux com `clang`, `lld`, `llvm`, `make`, `flex`, `bison`, `bc`, `perl`,
  `python3`, `git`, `curl`, `patch`, `rsync`, `cpio`, `gzip`, `xz`, `lz4`,
  `libelf` e `libssl` de desenvolvimento.
- Ou Windows 10/11 com Git Bash. `setup-env.sh` instala um Cygwin portátil em
  `~/wisdom-toolchain`, sem administrador; nada é instalado globalmente.
- `dtschema` (opcional): sem ele, a checagem de bindings é pulada.
- QEMU `aarch64` (opcional): sem ele, os testes de boot são pulados. Não é
  baixado pelo script; extraia o instalador em `~/wisdom-toolchain/qemu`.
- Espaço em disco para o kernel e os objetos de build. O build não usa a rede
  depois de buscar as fontes fixadas.

## Primeira compilação

```sh
bash scripts/setup-env.sh            # ferramentas + fontes fixadas + patches
bash scripts/build-kernel.sh wisdom  # initramfs, Image, DTBs e módulos da árvore
bash scripts/build-dtb.sh            # DTBs e checagem de bindings
bash scripts/build-bootimg.sh wisdom # imagem Android v1 com o uniLoader
```

Resultados em `build/out/`, logs em `build/logs/`. `scripts/build-kernel.sh t510`
recompila a referência SM-T510. `scripts/clean.sh` limpa somente `build/`.

Para o sistema instalável, na ordem:

```sh
bash scripts/build-modules.sh        # módulos para /opt/wisdom/modules no cartão
bash scripts/build-wlbt.sh           # Wi-Fi e Bluetooth (módulos do ztOS)
bash scripts/build-overlays.sh       # overlays/*.dtso e wisdom-overlay.ko
bash scripts/build-target.sh         # target.tar.gz com módulos, overlays e programas
```

Depois, no próprio tablet ou numa Debian arm64: `target/image/mkrootfs`,
`target/image/mkimage`. O `mkrootfs` monta um Debian 13 com XFCE; o `mkimage`
instala o `target.tar.gz` por cima e ajusta locale, hostname e fstab.

### Wi-Fi e Bluetooth

`scripts/build-wlbt.sh` compila os módulos SCSC do ztOS (Galaxy M20, mesmo SoC)
contra o kernel do wisdom. O fonte não é distribuído aqui; clone na revisão
fixada:

```sh
git clone https://github.com/madesh-ops/ztOS research/ztos/ztOS
git -C research/ztos/ztOS checkout 9c61302
```

O script se recusa a rodar em outra revisão. `research/` está no `.gitignore`.

## Ambiente usado no desenvolvimento

Windows 11, Cygwin portátil, clang/lld 22.1.8, make 4.4.1, dtschema 2026.12,
QEMU 11.1.93. Referência SM-T510: 7 min; wisdom: 5 min.

## Resultados (2026-12-13)

| Verificação | Resultado |
|---|---|
| Referência SM-T510 (Image 23,3 MB + DTB), sem alterações | compila |
| Kernel wisdom (14,0 MB), sem avisos do compilador | compila |
| Patches reproduzem a árvore exata | passa |
| `dtbs_check` dos dois DTBs | 2 achados em cada, ambos herdados do `.dtsi` |
| Layout de memória e conteúdo da imagem | passa |
| Kernel + initramfs no QEMU `virt` até o shell | passa |
| uniLoader → kernel → shell no QEMU, nos endereços reais | passa |
| Panic e boot sem shell: reinicia só, arma recovery, log legível (QEMU) | passa |
| Sentido do console deitado, num framebuffer 1200x1920 (QEMU) | passa |
| Cartão com sistema: inicia como PID 1; sem ele, fica no shell (QEMU) | passa |
| Boot no SM-P205 até o shell | passa, ver [FIRST-BOOT.md](FIRST-BOOT.md) |
| Wi-Fi, Bluetooth, som, câmeras, caneta, vibração | passam, ver [DRIVER-STATUS.md](DRIVER-STATUS.md) |

O QEMU não emula o Exynos 7904: prova kernel, initramfs e passagem de controle,
**não** clocks, USB, tela, eMMC nem o S-Boot. A cadeia usa a placa `virt` do
uniLoader.

## Erros encontrados e correções

| Erro | Causa | Correção |
|---|---|---|
| `Documentation/Changes: Function not implemented` | symlinks no Git do Windows | usar o Git do Cygwin |
| arquivos que só diferem em maiúsculas | NTFS | diretório com distinção de maiúsculas |
| `scripts/dtc/dtc` não encontrado | sufixo `.exe` | `cygwin-hostcc.sh` |
| vDSO não linka | `ld.lld` escolhe o formato PE | `cygwin-ld.sh` (`-m aarch64elf`) |
| `gen_init_cpio`: `copy_file_range`, `O_LARGEFILE` | ausentes no Cygwin | `cygwin-compat.h` |
| `modpost`: `strchrnul` | o header acima vinha antes de `_GNU_SOURCE` | o header passa a defini-lo |
| compilação parada numa pergunta | `syncconfig` interativo | `olddefconfig` sempre, stdin fechado |
| chave USB sumia do kernel | `MULTIPLEXER` e `MFD_SIMPLE_MFD_I2C` não têm prompt | símbolo `MFD_S2MU004` que os seleciona; o script falha se uma opção pedida sumir |
| panic congelava o sistema e o log se perderia ao desligar | `PANIC_TIMEOUT=0` | reinício por software após 10 s |
| uniLoader não compila com `O=` | defeito dele | compila numa cópia descartável |

## Verificações offline

```sh
bash scripts/validate-build.sh
```

Roda `tests/check_artifacts.py` nas imagens construídas e os testes de QEMU
(`qemu-boot.sh`, `qemu-chain.sh`, `qemu-ramoops.sh`, `qemu-fbcon.sh`,
`qemu-rootfs.sh`). Não toca no aparelho. A mensagem final é explícita: as
verificações offline não substituem um boot em hardware.

Os scripts de coleta (`scripts/device-*.sh`, `scripts/collect-device.ps1`) são
somente leitura e servem para levantar dados de um SM-P205 equivalente; eles não
fazem parte do build.
