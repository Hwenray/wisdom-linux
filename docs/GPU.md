# GPU.md — Mali-G71 MP2 no SM-P205

## 1. Identificação `[CONFIRMADO]`

| Item | Valor |
|---|---|
| Modelo | ARM Mali-G71 MP2 |
| Detecção no kernel stock | `GPU identified as 0x0 arch 6.0.10 r0p0 status 2` |
| DDK do Android | `r26p0-01eac0` (`CONFIG_MALI_TMIX_R26P0=y`) |
| MP | 2 núcleos de shader |
| Base MMIO | `0x11500000` (0x5000) |
| IRQs | GIC 190 (job), 191 (mmu), 192 (gpu) |
| IOMMU | MMU interno do G71 (não o SYSMMU do SoC) |
| Domínio de energia | `pd-g3d` |
| Regulador | `vdd_g3d` |
| Clock | `dout_core_g3d` (CMU core) |

## 2. Estado no mainline `[CONFIRMADO]`

A GPU funciona com o **Panfrost** do kernel (`arm,mali-bifrost`) e o Mesa. O
Xorg roda deitado com aceleração na Mali-G71, e o desktop é utilizável.

| Item | Valor |
|---|---|
| Frequências | 343–845 MHz, tabela ASV desta unidade |
| Teste | 3217 imagens renderizadas, 0 erros |
| Consumo/limite | `GPU_MAX=HZ` no `devices.conf` limita a frequência máxima |
| Firmware | nenhum; o shader é compilado no espaço do usuário |

O WebRender do Firefox tem defeitos visuais na Mali-G71 (quadriculado nos
cantos). Desligar o WebRender contorna, com custo de desempenho. `[CONFIRMADO]`

## 3. Como é carregado

`wisdom-devices` aplica um overlay e carrega o `panfrost`:

- com o `wisdom-dvfs` ativo (chip ASV 7, tabela 20), aplica `gpu-dvfs.dtbo` e
  usa a tabela de OPPs com as tensões medidas;
- em qualquer outro chip, o `wisdom-dvfs` não carrega e o overlay `gpu.dtbo`
  mantém a GPU nos clocks fixos.

Os dois caminhos usam o mesmo driver; muda apenas a tabela de operating points.
**Nunca remova a verificação do `wisdom-dvfs`** para habilitar a tabela de OPPs
em outro chip: as tensões não correspondem ao silício.

## 4. O que falta

| Item | Estado |
|---|---|
| `pd-g3d` e `vdd_g3d` | no fork da base; carregam no boot |
| DVFS da GPU | funciona no chip previsto; faltam as tabelas dos outros grupos ASV |
| Vulkan (PanVK) | não testado |
| IOMMU do SoC para a GPU | não é usado; a GPU usa o MMU interno |

O driver proprietário usa o `kbase` com JIT e DVFS próprios; o Panfrost usa
`drm_sched` e `devfreq` genéricos. Por isso o comportamento térmico e de
frequência não é idêntico ao do Android.
