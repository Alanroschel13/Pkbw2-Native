# Port do Eidos para Black 2 / White 2

Este repositório traz o [Eidos](https://github.com/Project-Holon/eidos) (MIT) em `eidos/` e o adapta para o
decomp [pokebw2](https://github.com/fuddlesworth/pokebw2). A análise que motivou isso está em
[analise-eidos.md](analise-eidos.md).

## Versões fixadas

| O quê | Revisão | Onde |
|---|---|---|
| Eidos (upstream) | `66c38fb44a3ecf40509e9b9c7cc2c8e932a3d56b` | `eidos/`, importado como subtree squash |
| pokebw2 | `0d9be105b563c48dbff260a1e8d2e127f91ae35b` | `POKEBW2_REV` em `.github/workflows/android.yml` |

O `gradle-wrapper.jar` de `eidos/android/` não veio junto: o checksum dele não está na lista oficial do Gradle, e o
CI (`gradle/actions/setup-gradle`) recusa wrappers desconhecidos. Antes de usar `eidos/android/build.py`, gere um
wrapper oficial com `gradle wrapper --gradle-version 8.12` dentro de `eidos/android/`.

Para trazer uma versão nova do Eidos sem perder as mudanças daqui (remova o jar de novo se ele voltar):

```sh
git subtree pull --prefix=eidos https://github.com/Project-Holon/eidos.git main --squash
```

## O que está feito

| Etapa (de analise-eidos.md) | Estado | Arquivos |
|---|---|---|
| 2. Build: ler o layout do pokebw2 | **primeira peça**: o manifesto de módulos, arquivos e funções | `eidos/tools/bw2_manifest.py` |
| 2. Build: o que o Eidos cita do Black | **medido**: o mapa por nome e a lista do que falta | `eidos/tools/bw2_portmap.py` |
| 2. Build: parear funções sem o mesmo nome | **107 de 110** nomes do boot pareados (73 pelo código, 34 à mão); os 3 restantes só servem a um teste | `eidos/tools/bw2_namematch.py`, `eidos/tools/bw2_names.tsv` |
| 2. Build: as unidades do pokebw2 no formato do Eidos | **feito**: as entradas que `tools/gametree.py` dá para o aletheia | `eidos/tools/bw2_gametree.py` |
| 3. ROM: reconhecer Black 2 e White 2 | **feito no instalador**, com `-DEIDOS_FAMILY_BW2` | `eidos/install/game_family.h`, `ndsrom.c`, `setup.c` |

### Família de jogos

Um build joga um par de versões. Sem a macro, o comportamento do Eidos não muda. Com `EIDOS_FAMILY_BW2`:

- `IREO` (Black 2) ocupa o slot `BW_GAME_BLACK` e `IRDO` (White 2) ocupa o slot `BW_GAME_WHITE`;
- os dumps conhecidos são os SHA-1 do README do pokebw2;
- Black e White viram "outro jogo", e regiões diferentes de USA/Europa não são suportadas, como no pokebw2;
- um código de jogo com a letra de região zerada (`IRE\0`) é recusado. Sem a macro, o comportamento do upstream
  continua: esse caso passa pela checagem de região.

O lado do jogo ainda assume Black e White: `sdk/langmap.c`, `sdk/mod_v6.c` e `sdk/save_move.c` usam `IRBO`, e as
pastas de perfil e o menu de título dizem Black e White. Isso entra quando o jogo do BW2 compilar.

### Manifesto do pokebw2

```sh
python3 -I eidos/tools/bw2_manifest.py --root ../pokebw2 --version b2_us --summary
```

Na revisão fixada, ele lê 350 módulos (main, 5 autoloads e 344 overlays), 1.792 arquivos-fonte, todos `complete`, e
43.402 funções. O JSON (`-o manifest.json`) traz, por módulo, as seções e endereços, os intervalos de cada arquivo e
as funções com endereço, modo (ARM ou Thumb) e tamanho.

### Unidades no formato do Eidos

O build do Eidos compila o `src/game/` do aletheia, um `.c` por arquivo original (`eidos/docs/game-tree.md`). Os
geradores (`closure.py`, `bootlink.py`, `ovlink.py`, `armdata.py`, `gamespell.py`) não leem os arquivos direto: leem
`gametree.entries()`, uma entrada por unidade com nome, região, modo, funções e endereços. O pokebw2 já tem um arquivo
por unidade, então o port precisa das mesmas entradas, não de outro formato de build.

```sh
python3 -I eidos/tools/bw2_gametree.py --pokebw2 ../pokebw2 --stats
```

O `bw2_gametree.py` monta essas entradas a partir do manifesto. As funções de uma unidade são os símbolos dentro das
suas seções de código. Uma seção de outro módulo (o `.ltdmain` que arquivos do main têm na região TWL) é procurada no
módulo que a declara. As regiões levam o nome que o aletheia usa: `arm9`, `arm9_autoload0_ITCM`, `twl` e `ovNNN`.

Na revisão fixada saem 1.790 unidades C (535 do main, 5 do ITCM, 25 da TWL e 1.225 em overlays), com 43.337 das
43.402 funções. As 65 restantes estão nos dois arquivos `.s` (`secure_area.s`, com as `SVC_*`, e `fp_fastI.s`), que
ficam de fora como no `gametree.py`. Nenhuma função cai em duas unidades. 41 unidades só têm dados e 71 misturam ARM
e Thumb.

## Mapa das referências do Eidos

O Eidos cita funções do Black em três lugares: os arquivos do aletheia listados no `cmake/`, os `stubs/reimpl_<endereço>.c`
e os `stubs/ov/*.c` (as funções que substituem e os símbolos que chamam). `eidos/tools/bw2_portmap.py` resolve cada
citação para um nome pelo `layout/function_addrs.tsv` do aletheia e procura esse nome no pokebw2:

```sh
python3 -I eidos/tools/bw2_portmap.py --eidos eidos --aletheia ../aletheia --pokebw2 ../pokebw2 --summary -o portmap.json
```

Resultado nas revisões fixadas (aletheia `4b68101e8`, pokebw2 `0d9be105b`):

| Onde | Mesmo nome no pokebw2 | Nome que não existe no pokebw2 | Sem nome (`func_`, `d_`) | Total |
|---|---|---|---|---|
| `cmake/` (boot, shims) | 186 | 110 | 0 | 296 |
| `stubs/reimpl_*` | 3 | 22 | 0 | 25 |
| `stubs/ov/*` (funções substituídas) | 0 | 312 | 0 | 312 |
| `stubs/ov/*` (símbolos chamados) | 25 | 1.111 | 40 | 1.176 |

As citações do `cmake/` incluem os arquivos ITCM (`itcm_sdk/`) e TWL (`twl/`, `twl_sdk/`), procurados nas regiões
`arm9_autoload0_ITCM` e `twl` do aletheia. As árvores de teste do próprio Eidos (`tests/ovl_synth`) ficam de fora.

O que isso mostra:

- **O SDK passa pelo nome.** Quase todos os 214 acertos são `OS_*`, `GX_*`, `FS_*`, `NNS_*`, `DWC_*`.
- **O código do jogo não passa.** O aletheia tem nomes próprios (`GFL_HEAP_Free`, `FLDMMDL_*`). O pokebw2 usa os do
  swan (`GFL_HeapFree`, ...).
- **O caminho crítico são os 110 nomes do `cmake/`** que o boot e os shims usam: heap (`GFL_HEAP_*`), tarefas
  (`TCBL_*`), entrada (`KEY_*`, `TOUCHPANEL_*`) e inicialização (`GFL_USE_*`). A seção seguinte pareia a maioria.
  Os 312 patches de overlay são features (tela única, batalha no mapa, mods) e podem ficar de fora no primeiro boot,
  porque com a feature desligada o jogo roda o próprio código.

## Pareamento pelo código

`eidos/tools/bw2_namematch.py` pareia as funções do Black que não têm o mesmo nome no pokebw2 (35 s):

```sh
python3 -I eidos/tools/bw2_namematch.py --aletheia ../aletheia --pokebw2 ../pokebw2 -o eidos/tools/bw2_names.tsv
```

Ele usa dois métodos:

1. **Corpo da função:** compara os tokens do C (identificadores viram um token só, números e operadores ficam) com
   todas as funções do ARM9 do pokebw2. Vira `candidate` com nota ≥ 0,80 e pelo menos 0,10 acima da segunda melhor.
2. **Posição da chamada:** dentro de funções já pareadas, alinha as listas de chamadas e pareia por posição os
   trechos diferentes de mesmo tamanho (`callsite`; a nota mostrada é a do corpo desse par). Foi assim que `GFL_USE_PollFrameInput` caiu em `GFLAppUpdate`,
   comparando `NitroMain` com o `main` do BW2. O corpo também precisa ter nota ≥ 0,50: sem essa trava, uma função
   que o Black faz inline fez o alinhamento escorregar (`POKE_TOOL_ApplyNatureModifier` → `PokemonParty_SetParam`).

Resultado para os 111 nomes de `cmake/` e `reimpl` (os de `reimpl` também aparecem no `cmake/`): 29 `candidate`,
45 `callsite` e 37 `weak`. Os `weak` não são usados. Muitas vezes acertam o arquivo, mas confundem funções irmãs
(as três `CLACT_Set*AnimSeq` caíam na mesma). Conferi todos os 74 pares `candidate` e `callsite` lendo os dois lados,
e todos estão certos (`review` = `ok`). Entre eles estão `NitroMain` → `main`, o laço principal inteiro (`GFL_USE_*` →
`GFLAppUpdate`, `GameUpdate`, `GameUpdateVBlank`...), o heap (`GFL_HEAP_*` → `GFL_Heap*`), o `TCBL` e o NVRAM.

Os 37 `weak` foram revistos à mão, lendo os dois lados. 34 viraram `manual`: partículas, `CLACT`, `TCBL`, `ARC_TOOL`,
expheap, `GFL_USE_*`, personal etc. Alguns exemplos:

- `GFL_USE_VBlankHandler` → `GFLAppIRQVBlank`
- `GFL_USE_AddMainTask` → `GFL_VBlankTCBAdd` (a lista que o aletheia chama de "main" roda no VBlank)
- `MSL_C_LIB_EmptyStub` → `CTRDGi_DummyCallback`
- `POKE_PERSONAL_LoadData` → `PML_PersonalFetchBW2`

Os 3 restantes (`APP_POWER_IsReady`, `APP_POWER_IsSupported`, `OVERLAY_LAUNCH_Driver`) estão como `wrong`. Eles só
servem ao teste `test_armdata_real`, que lê a tabela de procs em 0x020A0480 do Black, e não ao boot. O port escolhe
amostras próprias do BW2 para esse teste.

Para marcar um par, troque `review` para `ok` ou `wrong`. Um par achado à mão entra com `verdict` = `manual` e
`review` = `ok`. Rodar a ferramenta de novo mantém as revisões dos pares que não mudaram e as linhas `manual`, e o
`bw2_portmap.py` ignora os `wrong`. Um nome estático que mais de um arquivo do pokebw2 define vira `nome@arquivo`
(`AllocFromHead@lib/nnsys/src/fnd/expheap.c`).

Com a tabela, o mapa fica assim:

| Onde | Mesmo nome | Pela tabela | Falta | Total |
|---|---|---|---|---|
| `cmake/` | 186 | 107 | 3 (só teste) | 296 |
| `stubs/reimpl_*` | 3 | 22 | 0 | 25 |

A comparação já mostra diferenças reais do BW2. O `GameInit` carrega os overlays 12 e 27, enquanto o
`GFL_USE_InitGameSystems` do Black carrega o 10 e o 11. O `PML_PersonalLoadBW2` existe ao lado de um
`PML_PersonalLoadBW1`.

## Testes

Os dois rodam no job `bw2-port` do CI, sem ROM:

```sh
cd eidos
cc -std=c99 -Wall -Wextra -Werror -DEIDOS_FAMILY_BW2 -Iinstall -Isdk tests/test_rom_family.c \
   install/ndsrom.c install/sha1.c install/fsutil.c install/blz.c -o /tmp/trf && /tmp/trf /tmp
python3 -I -m unittest discover -s tests -p 'test_bw2_*.py'   # 30 testes
```

O CI também compila o teste sem a macro, para garantir que o build de Black/White continua igual, e roda o
manifesto e o mapa nas revisões fixadas (do aletheia baixa só o `layout/function_addrs.tsv`).

## Próximos passos

1. **Build:** ligar o `bw2_gametree.py` aos geradores. O `closure.py`, o `ovlink.py` e os outros chamam
   `gametree.entries(ROOT)` e leem também `layout/symbols_sdk.txt`, `layout/runtime_arm9.txt` e os cabeçalhos
   `symbols:` dos arquivos do aletheia. Com a família BW2, `entries()` deve vir do pokebw2, e as tabelas de SDK e de
   runtime devem sair do `symbols.txt` do pokebw2. Depois disso, as sementes do `boot.cmake` e a lista
   `EIDOS_BOOT_SHIM_REPLACED` passam pela tabela de nomes (`bw2_names.tsv`).
2. **Extração:** testar `bw_rom_extract` numa ROM de Black 2. É um cartucho NDSi Enhanced: confirmar que a região
   TWL é ignorada e que a FAT/FNT da parte NTR é lida inteira.
3. **SDK:** listar as funções do SDK que o BW2 chama e que o `sdk/` ainda não tem. Os dois jogos linkam o mesmo
   TWL-SDK híbrido, então a lista deve ser curta.

As etapas 2 e 3 precisam de uma ROM sua, que nunca entra no repositório (`*.nds` está no `.gitignore`).
