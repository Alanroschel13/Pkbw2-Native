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
| 2. Build: parear funções sem o mesmo nome | **234 de 238** nomes pareados e revistos: 108 da primeira tabela (`cmake/` e `reimpl`), 85 grafias `func_` do port, 39 funções do declared set dos mods e 2 nomes iguais que apontam para outra função; 4 sem par |  `eidos/tools/bw2_namematch.py`, `eidos/tools/bw2_names.tsv` |
| 2. Build: as unidades do pokebw2 no formato do Eidos | **feito**: as entradas que `tools/gametree.py` dá para o aletheia | `eidos/tools/bw2_gametree.py` |
| 2. Build: os geradores do Eidos sobre o pokebw2 | **o configure do CMake planeja o boot do BW2** (`-DPOKEBW2_ROOT`): 548 unidades, 156 funções cortadas pelos shims, `crt0.c` e `game_dsi.c` substituídos inteiros | `eidos/tools/gametree.py`, `closure.py`, `bootlink.py`, `eidos/tools/bw2_addrmap.py`, `eidos/tools/bw2_boot.py`, `eidos/cmake/bw2.cmake` |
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

### Os geradores do Eidos sobre o pokebw2

Com três ajustes, o `tools/bootlink.py plan` do Eidos roda sem outras mudanças numa checkout do pokebw2. Os três só
valem quando a raiz é um pokebw2. Sobre o aletheia, o plano do Black continua idêntico: mesma closure e mesmos cortes,
conferidos com `cmp`.

1. **Unidades.** `gametree.entries()` reconhece o pokebw2 (`config/b2_us/arm9/config.yaml`) e devolve as entradas do
   `bw2_gametree.py`. A versão vem de `EIDOS_BW2_VERSION` (`b2_us` por padrão).
2. **Declarações em headers.** O aletheia declara os `extern` em cada arquivo, e o pokebw2 os declara em headers.
   Sem ajuste, a walk via as chamadas (como chamadas implícitas) mas não as variáveis globais (`g_GFLSoundThread`).
   O `closure.py` passa a ler os headers incluídos com `included_declarations()`, usando os `-I` do
   `compile_flags.txt` do pokebw2. O `bw2_gametree.py` lista os dados de cada unidade (`objects`), e uma global é
   ligada à unidade que a define, como uma função. O pokebw2 define os dados em C; o aletheia deixa a maioria na
   imagem do jogador.
3. **Grafias por endereço.** O port nomeia muitas funções pelo endereço do Black: `sdk/asm/func_0207ADC4.c` é o
   `MTX_Identity33_`. Lido como endereço do BW2, isso aponta para outra função. Num primeiro ensaio, o `func_0206CB8C`
   de um shim (o `NNSi_G3dFuncSbc_NODEMIX` do Black) cortava o `NNS_SndArcInitOnMemory` do BW2. O
   `tools/bw2_addrmap.tsv` traduz cada endereço que `sdk/` e `stubs/` escrevem: endereço do Black, nome no aletheia,
   mesmo nome ou par da `bw2_names.tsv` no pokebw2, e endereço no Black 2. São 451 endereços, e 443 caem num módulo
   estático do BW2 (282 pelo mesmo nome, 162 pela tabela de nomes). Ficam de fora 1 nome sem par e 6 endereços que o
   aletheia não lista. O `closure.py` usa a tabela, e o
   `bootlink.py` deixa de escrever o endereço do BW2 como `func_`. Os 382 nomes `func_`/`sub_` que o próprio
   pokebw2 mantém (50 no `main` e 332 no `ltd_autoload_0`; um deles é o `func_02005420`, que um shim também escreve) são lidos como endereços do BW2, sem tradução.
   A tabela vale para o `b2_us`; com outra versão em `EIDOS_BW2_VERSION`, o `closure.py` para com erro.

```sh
python3 -I eidos/tools/bw2_addrmap.py --aletheia ../aletheia --pokebw2 ../pokebw2 -o eidos/tools/bw2_addrmap.tsv
cd eidos && EIDOS_SOURCE_TREE=game python3 tools/bootlink.py plan --aletheia-root ../../pokebw2 --seed-file seeds.txt ...
```

Ensaio a partir do `main` do BW2, com todos os `.c` de `sdk/` e `stubs/` como shims (o CI roda o mesmo):

| | Black (aletheia, a partir de `NitroMain`) | Black 2 (pokebw2, a partir de `main`) |
|---|---|---|
| Unidades na closure | 314 | 383 |
| Funções cortadas porque o port as define | 175 | 133 (33 pelo endereço traduzido) |
| Corpos `asm` (com substituto em `sdk/asm`) | 96 (51) | 105 (50) |

O que fica aberto no BW2 é pouco: as constantes de linker (`SDK_*`, que já têm valor; veja abaixo), as `SVC_*` dos dois arquivos `.s` e alguns
rótulos (`OS_IRQTable`, `ARM9_CTOR_START`, `_fp_init`). Os 55 `asm` sem substituto se concentram no `crt0.c`, que o
Black também deixa de fora inteiro, e em `os_protectionRegion.c`.

### As listas do boot

Com `EIDOS_SOURCE_TREE=game`, o plano lê três listas do `cmake/boot.cmake`: as sementes, as unidades que o port
substitui inteiras e as fontes do próprio port compiladas no boot. As linhas `src/matched/` de
`EIDOS_BOOT_SHIM_REPLACED` só documentam o que o plano já corta pelo nome. O `eidos/tools/bw2_boot.py` escreve as
mesmas três listas nos caminhos do pokebw2:

| Lista | Black (`cmake/boot.cmake`) | Black 2 (`tools/bw2_boot.py`) |
|---|---|---|
| Sementes | `NitroMain` e, com `EIDOS_BOOT_ALL_GAME`, `src/game/arm9/*.c` (407) | `main` e as 532 unidades C do módulo `main` |
| Substituídas inteiras | `crt0.c`, `app_env.c` | `lib/nitro/src/init/crt0.c`, `src/system/game/game_dsi.c`, `lib/nitro/src/fs/fs_overlay_digest.c` (sem substituto) |
| Fontes do port | `sdk/boot/*.c`, `stubs/game_crt0.c`, `stubs/game_app_env.c`, os `stubs/reimpl_*` | `sdk/boot/*.c`, `stubs/game_crt0.c`, `stubs/game_dsi_bw2.c` |

O `game_dsi.c` do BW2 é o `app_env.c` do Black, função por função (`APP_ENV_IsRunOnTwl` → `isRunningOnDSi`,
`APP_ENV_IsWirelessAvailable` → `isWirelessEnabled` etc.). O `stubs/game_dsi_bw2.c` responde o mesmo que o
`stubs/game_app_env.c`, com os nomes do BW2: sem sessão Link, o jogo fica sabendo que não há rádio. O
`stubs/game_crt0.c` serve aos dois, porque só define o `OSi_ReferSymbol` do SDK. O `bootlink.py` aceita como unidade
substituída qualquer caminho do pokebw2 (no aletheia, só as linhas `src/game/`).

Como no `cmake/boot.cmake`, as fontes do port entram duas vezes no plano: como shims (o plano corta das unidades do
pokebw2 o que elas definem, como o `OS_InitException` e os `GX_ResetBankFor*` de `sdk/boot`) e como chamadoras. Com
essas listas, o plano do BW2 fica assim (o CI roda o mesmo e falha se o `crt0.c` ou o `game_dsi.c` voltarem, ou se
um nome de `sdk/boot` não for cortado):

| | Só `main` | Com o módulo `main` inteiro |
|---|---|---|
| Unidades na closure | 380 | 548 |
| Funções cortadas porque o port as define | 152 | 156 |
| Corpos `asm` (com substituto em `sdk/asm`) | 87 (50) | 90 (51) |

Os 39 `asm` sem substituto que restam são do SDK: 16 de `os_protectionRegion.c`, 4 das chamadas de sistema TWL, e os
de `os_exception.c`, `os_context.c`, `os_cache.c` e afins. Ainda ficam de fora das listas do BW2 os `stubs/reimpl_*`
(que substituem funções do Black com os nomes do Black), as chaves do heap e do TCBL, e as funções da API de estado
que vivem nos overlays do Black.

### O configure do Black 2

```sh
cmake -S eidos -B build-bw2 -DPOKEBW2_ROOT=/caminho/do/pokebw2   # -DEIDOS_BW2_VERSION=b2_us
```

Com `POKEBW2_ROOT`, o `CMakeLists.txt` inclui o `cmake/bw2.cmake` e para logo depois: o resto do arquivo ainda lê o
`src/matched` e o `layout/` do aletheia. O `bw2.cmake` roda o `tools/bw2_boot.py`, junta os shims (`sdk/*.c` e
`stubs/*.c`, menos os `stubs/game_*`) e planeja o boot com o `bootlink.py plan`, como o `cmake/boot.cmake` faz para o
Black. As listas e o plano ficam em `build-bw2/bw2boot/`. `-DEIDOS_BOOT_ALL_GAME=OFF` semeia só o `main`. Sem
`POKEBW2_ROOT`, o configure do Black não muda. O CI usa esse configure no passo do plano do BW2.

### As constantes de linker

O aletheia dá as linhas `SDK_*` de cada unidade no comentário do cabeçalho. O pokebw2 guarda os tamanhos das pilhas e
a arena estendida do DSi em `config/linker_symbols.toml` e os `SDK_*` que a ROM posiciona nos `symbols.txt` da
versão. O `closure.py` (`pokebw2_link_constants`) lê os dois, e as constantes do BW2 saem com valor:

| Constante | Valor | Quem usa no boot do BW2 |
|---|---|---|
| `SDK_IRQ_STACKSIZE` | `0x800` | `sdk/asm/OS_GetInitArenaHi.c` |
| `SDK_SYS_STACKSIZE` | `0x1800` | `sdk/asm/OS_GetInitArenaHi.c` |
| `SDK_MAINEX_ARENA_LO` | `0x0D000000` | `os_arena.c` |
| `SDK_AUTOLOAD_DTCM_START` | `0x02FE0000` | `os_reset_itcm.c`, `sdk/os_interrupt.c` |
| `SDK_OVERLAY_DIGEST`, `SDK_OVERLAY_DIGEST_END` | `0x0209BC48`, `0x0209D728` | `fs_overlay.c` |

Ficam sem valor só os `SDK_AUTOLOAD_*` e `SDK_LTDAUTOLOAD_*` do `crt0.c`, que o port substitui inteiro.

No BW2, o `SDK_OVERLAY_DIGEST` é um vetor de verdade (`fs_overlay_digest.c`), mas o `SDK_OVERLAY_DIGEST_END` é um
rótulo do linker. A conta `SDK_OVERLAY_DIGEST_END - SDK_OVERLAY_DIGEST` do `fs_overlay.c` só dá certo se os dois forem
do mesmo tipo. Por isso o `tools/bw2_boot.py` deixa o `fs_overlay_digest.c` fora do boot (ele só reserva o espaço da
tabela), e no pokebw2 o `closure.py` trata todo `SDK_*` com valor como constante, mesmo que uma unidade o defina. Os
dois nomes apontam para a tabela na imagem ARM9 do próprio jogador, como no Black. O port sempre inicia como
cartucho (`OS_GetBootType` devolve `OS_BOOTTYPE_ROM`), então essa verificação nem roda.

### As grafias do port (`gamespell.h`)

O código do port (os `stubs/reimpl_*`, os shims, `tests/`, `demo/`) chama e define funções do jogo pelos nomes do
Black: `sub_02030734`, `TCBL_PopFreeTask`. No Black, o `tools/gamespell.py` escreve um cabeçalho de `#define` que leva
essas grafias aos nomes do `src/game`. No pokebw2, ele faz o mesmo com os nomes do BW2:

- uma grafia `func_`/`sub_` é um endereço do Black, traduzido pela `tools/bw2_addrmap.tsv` (os 382 nomes `func_`/`sub_` que o
  próprio pokebw2 mantém são lidos como endereços do BW2). A tabela cobre `sdk/` e `stubs/`: as 68 grafias de
  `tests/`, `demo/` e `engine/platform` sem linha ficam com o nome do Black, e a ferramenta as lista;
- um nome descritivo é pareado pela `tools/bw2_names.tsv` (só linhas revistas; um `static` qualificado com `@` fica
  de fora);
- o que conta como SDK (para decidir se uma cópia do port representa outra função) são as funções das unidades em
  `lib/`, menos o NitroSystem (`lib/nnsys/`), como o `layout/symbols_sdk.txt` do Black.

O configure do BW2 escreve o `build-bw2/bw2boot/gamespell.h`: 117 grafias, entre elas `sub_02030734 GFL_HeapAllocate`,
`func_02030F04 GFL_TCBExManagerGetReadyTask` e `func_0206CB8C NNSi_G3dFuncSbc_NODEMIX` (o CI confere essas três). Sem a
tradução, a mesma ferramenta daria `sub_02030734 TrainerClass_GetSex`, a função que ocupa esse endereço no BW2. No
aletheia, o cabeçalho continua igual (59 grafias, conferido antes e depois).

Ainda falta conferir no `generate`: alguns alvos são funções `static` do BW2 (`InitMBlock`, `AllocFromHead`,
`copyEmptyOAM`...). A cópia do port as define com ligação externa, e o plano corta a cópia da unidade pelo nome.

### Asm que fica na unidade (`sdk/inline/`)

O plano corta todo corpo asm do mwcc e põe no lugar o arquivo de `sdk/asm/` com o mesmo nome. Isso não serve quando o
asm do pokebw2 é `static` e lê um dado `static` da própria unidade. É o caso de `RtcWaitBusy`, em
`lib/nitro/src/rtc/rtc_api.c`, que espera o `rtcWork.lock`. No BW1, o `sdk/asm/func_02088ED4.c` alcança essa palavra
pelo símbolo de `.bss` `g_02151428`. No BW2 esse símbolo não existe, e o `generate` acusava `g_02151428` sem
armazenamento.

`sdk/inline/RtcWaitBusy.c` traz, entre `#if 0` e `#endif`, o corpo asm do pokebw2, palavra por palavra, e depois a
definição em C. O `gamecut.cut` troca o asm por essa definição quando o nome e o corpo (sem comentários, com espaços
normalizados) batem. A cópia da unidade mantém a função `static`, lendo o mesmo campo do mesmo objeto, com o mesmo
número de linhas. O plano registra a troca como `inline` em `boot_asm.txt` e não usa o arquivo de `sdk/asm/`. O asm do
aletheia lê `g_0215142C`, então no BW1 nada casa e o corte continua igual. `sdk/inline/` fica fora do glob `sdk/*.c`
dos shims, e o configure do BW2 roda de novo quando um arquivo de lá muda.

Com isso o `generate` não tem mais dado sem armazenamento. Se uma definição de `sdk/inline/` for mais longa que o asm
que substitui, o `gamecut` para com erro em vez de deslocar as linhas seguintes. O `dsaddr.cmake`, o `overlays.cmake`
e o `boot.cmake` refazem a cópia cortada e o plano quando um arquivo de lá muda.

### Dados que o shim define

No BW1, as unidades de `src/game` deixam os dados do SDK para os nomes `g_` da imagem, e o shim guarda o estado do port
(`OSi_ThreadInfo` em `sdk/os_thread.c`, `OSi_IrqThreadQueue` em `sdk/os_interrupt.c`, `cardi_common` em
`sdk/boot/card_state.c`). No pokebw2, as unidades do SDK definem esses mesmos objetos, e o `generate` acusava três
definições duplicadas.

No pokebw2, o plano põe na lista de cortes todo objeto de arquivo que a unidade define e que um shim também define.
O `gamecut.cut` troca essa definição por uma declaração `extern`, sem o inicializador e com o mesmo número de linhas
(`gamecut.data_definitions` e `extern_data`). Um nome definido mais de uma vez (a definição provisória e a real, os
dois ramos de um `#if`) tem todas as definições trocadas, e o `extern` sai do texto sem comentários. Só entram
definições com um declarador. Ficam como estão: `static` (em qualquer posição), `extern`, `typedef`, ponteiros de
função, listas (`int a, b;`), arrays de tamanho implícito (`int t[] = {...}`, cujo `extern` seria incompleto) e
declarações com uma linha de pré-processador dentro. Um caso desses que colida com um shim continua aparecendo como
`DUPLICATE` no `generate`. O resumo do plano conta esses objetos à parte. No BW1 a
regra não roda, e as 55 unidades cortadas do plano saem iguais byte a byte.

Com isso, o `generate` do BW2 termina com rc=0 pela primeira vez: 546 unidades do pokebw2, 60 do port, nenhum dado sem
armazenamento e nenhuma definição duplicada. Ainda faltam:

- 251 funções sem definição viram stub (`open`), e 31 asm ainda não têm substituto;
- `OS_IRQTable` e `OSi_IrqCallbackInfo` de `os_irqTable.c` eram uma segunda cópia das tabelas do shim (feito, ver
  "As tabelas de IRQ");
- ligar o `generate` ao `cmake/bw2.cmake` e compilar (feito, ver abaixo).

### A compilação das unidades do BW2

O `cmake/bw2.cmake` compila as 546 unidades do boot na biblioteca de objetos `eidos_bw2_boot_game`, como o `cmake/boot.cmake` faz para o Black: cópia do `dsaddr.py` com o corte do `gamecut.py`,
cabeçalho de link do `bootlink.py generate` e um wrapper por unidade.

```sh
cmake -S eidos -B build-bw2 -G Ninja -DPOKEBW2_ROOT=/caminho/do/pokebw2
cmake --build build-bw2 --target eidos_bw2_boot_game
```

O que precisou mudar para as unidades compilarem:

- **Cabeçalhos gerados.** As unidades incluem `constants/*.h`, `text/<arquivo>/<banco>.h`, `constants/pms_words.h` e
  `constants/script_ids.h`, que o `configure.py` do pokebw2 gera (alvo `constants_headers`), mas ele exige o `dsd` e a
  ROM extraída. O `tools/bw2_headers.py` roda as mesmas ferramentas do pokebw2 sobre os arquivos de texto do checkout
  e grava os 1225 cabeçalhos em `build-bw2/bw2boot/include/generated`, sem ROM. Os de `rom/` (programas do DSP) ficam
  de fora.
- **`static asm` em protótipo.** `static asm void OSi_AlarmHandler(void *arg);` perdia o `static` mas mantinha o `asm`.
  O `gamecut.py` agora tira o `asm` também depois de `static`, `inline` ou `extern`.
- **Declarações implícitas.** O pokebw2 tem libc própria em `include/` (`string.h`, `math.h`...). O
  `closure.included_declarations` passou a seguir também os `#include <...>`, mas só pelos diretórios de include do
  pokebw2. Com isso o `generate` não declara mais `int memcpy();` por cima do protótipo do cabeçalho: as declarações
  implícitas caíram de 4923 para 5. No BW1 (sem diretórios de include) nada muda.
- **MSL.** As unidades da libc do jogo usam os mesmos renomes `MSL_*` do Black, agora em `cmake/msl_renames.cmake`,
  compartilhado pelos dois builds.
- **Detalhes do mwcc.** `-D__thumb` faz o `nitro/math.h` usar o caminho em C (o outro é asm ARM), e o wrapper esvazia
  `__declspec(section "version")` das strings de assinatura do SDK.

Resultado: as 546 unidades compilam sem erro com o gcc do host (LP64) e com o clang do wasi-sdk (`wasm32`, `-c
-O1`). O plano do BW2 não muda, e o corte do `gamecut.py` sai igual byte a byte nos 35088 arquivos `.c` do aletheia.

### Link parcial do boot no Linux

O alvo `eidos_bw2_boot_link` reúne os objetos de `eidos_bw2_boot_game`, as unidades de `port_sources.txt` e o
`boot_link.c` gerado em um ELF relocável. Assim, definições duplicadas entre esses grupos falham no linker, e as
referências ao restante da plataforma ficam disponíveis para análise. A leitura das fontes segue o ramo sem
`BUGFIX` do build de BW2: ler ambos os ramos escondia definições após chaves alternativas e produzia stubs
duplicados. A análise de BW1 mantém os mesmos ramos.

```sh
cmake --build build-bw2 --target eidos_bw2_boot_link
nm -u build-bw2/bw2boot/boot_combined.o
```

O alvo também incorpora as 50 substituições em C listadas em `boot_asm_subst.txt`, com os mesmos wrappers,
cabeçalhos gerados e grafias das unidades de suporte. No Linux, o grupo `eidos_bw2_boot_platform` acrescenta
a memória, a reserva de endereços no host e os diagnósticos do Eidos. O CI verifica que o ELF define
`MI_Copy48B`, `MTX_Identity33_`, `bw_ds_ptr` e `bw_panic`, além dos pontos de entrada do link anterior.

Na revisão fixada, o PR #19 deixou 209 símbolos externos no link parcial x86-64. As 50 substituições
reduziram o total a 181. Com memória e diagnósticos, o total ficou em 224, pois essa camada inclui novas
referências ao host. O gerador passou a usar os nomes do BW2 nas substituições confirmadas pelo mesmo nome
de SDK. O objeto do substituto exporta `MTX_Identity33_` diretamente, o que o CI verifica. Dos 50 objetos
incluídos, 45 exportam o nome esperado no plano. A geração ainda registra 138 stubs abertos e 31 rotinas
assembly pendentes.
O link intermediário roda sem ROM. Ainda não há executável do jogo.

### As tabelas de IRQ

No BW2, o boot mantém o `OS_SetIrqFunction`, o `OS_GetIrqFunction` e os `OSi_Enter*Callback` do pokebw2, que gravam em
`OS_IRQTable` (DTCM `0x02FE0020`) e `OSi_IrqCallbackInfo` (`0x0214C178` em `b2_us`). O despachante do shim
(`sdk/os_interrupt.c`) lia as tabelas com os nomes do BW1, `g_02FE0020` e `g_02150F38`. Sem a unificação, um handler
registrado pelo jogo nunca seria chamado.

Com `EIDOS_FAMILY_BW2`, o `sdk/os.h` dá às duas tabelas do shim os nomes do pokebw2, e o `sdk/bw2/os_irq_tables.c`
as define com esses nomes. O plano lê esse arquivo como shim, e o corte de dados transforma as definições do
`os_irqTable.c` em `extern`. O resumo passou de 3 para 5 objetos. As structs são iguais nos dois jogos (`func`,
`enable`, `arg`; 12 slots).

A definição fica em `sdk/bw2/` e não em `sdk/*.c` porque os geradores do Black (`armdata.py`, `bootlink.py`) leem
`sdk/*.c` sem avaliar `#ifdef`, com os dois ramos. Uma definição de `OSi_IrqCallbackInfo` ali faria o BW1 parar de
ligar esse nome ao endereço da imagem (`g_02150F38`), e o `os_irqtable.c` do Black ficaria com uma referência
indefinida. O teste `Bw2OnlySourcesTest` impede isso. Toda fonte do port que cita `g_02FE0020` ou `g_02150F38`
(`os_interrupt.c`, `os_alarm.c`...) precisa de `EIDOS_FAMILY_BW2` quando entra num alvo do BW2.

Quanto ao reset: o pokebw2 inicializa a `OS_IRQTable` com `OS_IrqDummy` e os `OSi_IrqDma*`/`OSi_IrqTimer*`/`OSi_IrqNDma*`,
enquanto o `bw_os_reset` zera a tabela. O comportamento é o mesmo, porque o despachante do shim leva as interrupções de
DMA, NDMA e timers direto aos slots de callback (o papel do `OSi_IrqCallback`) e trata uma entrada vazia como o
`OS_IrqDummy`. A diferença visível é que o `OS_GetIrqFunction` de uma interrupção sem handler devolve `NULL` em vez de
`OS_IrqDummy`.

O `sdk/os_interrupt.c` e o `sdk/bw2/os_irq_tables.c` entram no link parcial (`eidos_bw2_boot_platform`, com
`EIDOS_FAMILY_BW2`). O CI confere que cada tabela tem uma única definição, a do objeto do shim. No BW1 nada muda: o
plano do boot e a saída do `armdata.py` saem idênticos.

### O SDK do Eidos e o heap no link parcial

O `eidos_bw2_boot_platform` compila, além da base, as fontes do SDK do Eidos que o boot chama, listadas em
`eidos/tools/bw2_platform.txt` (uma por linha). A lista saiu de rodadas de `nm -u` sobre o `boot_combined.o`, cada
nome indefinido levado ao `sdk/*.c` que o define, até não aparecer fonte nova. Ficam de fora a camada de mods
(`sdk/mod_*`), que traria o sistema de mods inteiro com a semântica do BW1, e o `sdk/langmap.c`, que depende de
um cabeçalho gerado (`langmap_table.h`).

Os shims do BW2 não incluem mais `stubs/*.c` nem `sdk/aliases.c`. Um shim corta da cópia do pokebw2 a função que
define, também pelo endereço do BW1 traduzido pelo `bw2_addrmap.tsv`. Os `stubs/reimpl_*` e `stub_*` ocupam
endereços do Black, e com eles o plano cortava funções reais do BW2 que nada no link substituía: o
`GFL_HeapFreeCore`, o `GFL_HeapCreateRoot` e o `GFL_TCBEx*`, entre outras, viravam stubs que travam. O `aliases.c`
só repassa grafias antigas (`sub_02060CA0`) para a definição, que no pokebw2 é da própria unidade; por causa dele
o `NNS_FndAllocFromExpHeapEx` era cortado. Um stub que o boot compila de fato entra como fonte do port
(`port_sources.txt`, que o plano também lê como shim).

O heap expandido usa blocos do host, como o boot do BW1 com `EIDOS_HEAP_MATCHED` desligado. O
`NNS_FndAllocFromExpHeapEx` do pokebw2 arredonda o pedido e chama `AllocFromHead`/`AllocFromTail`, que vêm do
`stubs/reimpl_02060A08.c` e do `stubs/reimpl_02060ABC.c` (`bw_block_alloc`). O `NNS_FndFreeToExpHeap` vem do
`stubs/reimpl_02060E30.c` (`bw_block_free`). Os três entram juntos (`HEAP_FLOOR` em `eidos/tools/bw2_boot.py`),
porque um bloco precisa voltar ao alocador de onde saiu.

O `bootlink.py generate` passou a ler cada fonte do port do BW2 com as grafias do `gamespell.h` aplicadas, como o
compilador a vê. Antes, o `func_02060A08` do arquivo não contava como definição de `AllocFromHead` e o link ganhava
um stub duplicado. No BW1 nada muda: o boot dele lê as fontes do port como estão escritas.

O tamanho e o resize de um bloco (`NNS_FndGetSizeForMBlockExpHeap`, `NNS_FndResizeForMBlockExpHeap`, chamados pelo
`GFL_HeapResizeCore`) vêm do `sdk/bw2/expheap_host.c`. Os do pokebw2 leriam um cabeçalho MBlock que o bloco do host
não tem e poriam um bloco livre dentro do payload, na lista livre da arena. O `bw_block_alloc` guarda o tamanho pedido
na guarda do bloco (`bw_block_size`). Reduzir mantém o bloco no lugar, e aumentar falha com 0, como no DS quando o
bloco seguinte está em uso.

Os shims do BW2 são exatamente as fontes que o link compila (`_bw2_platform_sources` em `cmake/bw2.cmake`, mais
as fontes do port). Antes, todo `sdk/*.c` contava como shim, e uma fonte fora do link cortava funções que viravam
stub (`GFL_HeapGetLastResult` pelo `sub_02030524` do `sdk/gx.c`, `MIi_CpuClearFast`...). O alvo da plataforma
compila com o `gamespell.h` forçado, como as fontes do port, e o `bootlink.py generate` lê os shims com as mesmas
grafias. Assim, um shim que define `sub_02086788` exporta o `OS_AllocFromArenaLo` que o plano cortou. A varredura
do `gamespell.py` no BW2 não inclui `tests/` nem `demo/`, que o boot não compila.

Falta o `PXI_InitFifo`. O `sdk/pxi.c` o define como `func_020884A4`, mas o `gamespell.py` decide se um shim
substitui outra função pelas chamadas do arquivo inteiro, e o `pxi.c` chama outras funções do jogo. Por isso o
shim mantém a grafia do BW1 e o nome do BW2 continua stub.

O CI confere que as funções do heap são do port e que nenhuma delas é stub no `boot_link.c`. Os stubs abertos
caíram de 138 para 109.

### As camadas do Eidos no link parcial e as constantes do linker

O link parcial traz as camadas de hardware do Eidos: o ARM7 inteiro (`sdk/arm7/`), o 3D por hardware e o raster
(`engine/g3d/`), o loop de quadros (`engine/frame/`), o 2D (`engine/g2d/`) e o áudio que o boot chama. A lista fica
em `eidos/tools/bw2_platform.txt`.

Três camadas do Black ficam desligadas no BW2, cada uma com um substituto em `sdk/bw2/`:

- **Link e multijogador:** o `sdk/bw2/link_off.c` responde `bw_link_wireless_on() = 0`, que é o que o
  `stubs/game_dsi_bw2.c` pergunta. O `sdk/link.c` trazia o `sdk/mp.c`, e com ele os save slots, os avatares e os mods,
  tudo sobre as estruturas de campo e de save do Black. Saíram da lista `link.c`, `mp.c`, `save_slots.c`,
  `save_games.c` e `preview_save.c`.
- **Mods:** o `sdk/bw2/mod_off.c` faz cada slot gerado (`boot_link.c`) chamar a função do próprio jogo. O lookup
  devolve `NULL` e nenhum evento tem handler. Os pacotes `.bw` são recusados com uma mensagem.
- **Idioma:** o `sdk/bw2/lang_off.c` responde como o `sdk/langmap.c` responde sem mapa: inglês (2), nenhum relayout.

As referências que sobram para camadas ausentes (`avatar_*`, `bw_slots_dropped`, `bw_mod_savedata_crc`) são fracas
(`weak`), e o código as testa antes de usar.

As constantes do linker vêm do pokebw2. O `closure.pokebw2_link_constants` lê o `config/linker_symbols.toml`, os
`SDK_*` do `symbols.txt` e agora os limites de seção de cada módulo, a partir do cabeçalho de cada `delinks.txt`
(`OV290_BSS_END`, `ITCM_BSS_END`, `LTD_AUTOLOAD_0_BSS_END`, `ARM9_CTOR_START`...). As unidades leem essas constantes
por macros do SDK (`HW_IRQ_STACK_SIZE` é `(u32)SDK_IRQ_STACKSIZE`), que o scan não expande. Por isso o `bootlink.py
generate` do BW2 põe no cabeçalho de toda unidade do pokebw2 as constantes que algum fonte do checkout cita
(`used_link_constants`; são 11 em `b2_us`), na forma que o BW1 já usa: `#define X (*bw_lc_X)`.

O que ainda está indefinido no `boot_combined.o` é a libc, que o link final resolve, e o que fica fora do módulo
`main`: os símbolos de overlay (`OVERLAY_*_ID`, `*_PROC_FUNCTIONS`), os comms de rede (`UnionComm_*`,
`GameBeaconSearch_*`...) e as bibliotecas TWL e Wi-Fi (`SNDEXi_*`, `SOCLi*`, `WCM_*`, `MATH_CountLeadingZerosFunc`).
Também falta a tabela de overlays do Eidos (`bw_overlay_table_generated`), que hoje sai do layout do aletheia. Tudo
isso fica para o passo dos overlays.

### Os overlays: o índice do pokebw2 no `ovlink.py`

O `ovlink.py` liga os overlays e lia só o aletheia (`layout/layout.json`, `symbols_sdk.txt` e as listagens asm). A
classe `Pokebw2` lê a mesma informação do `config/<versão>/arm9` do pokebw2. O `Link` a escolhe quando a raiz tem
`config/` e não tem `layout/`.

- A janela de cada overlay vem das seções do `delinks.txt`. O `.ctor` não conta o zero final, então
  `static_init_count` soma 1, como no aletheia.
- Funções e dados vêm do `symbols.txt` e as unidades vêm do `tools/bw2_gametree.py`.
- As palavras de ponteiro vêm do `relocs.txt` (`kind:load`). As que caem nas seções de uma unidade C ficam de fora,
  porque a tabela compilada já é dado do host. Só ficam as dos `.s` e as de seções sem unidade.
- Os veneers de interworking do mwldarm (`func_[ovNNN_]XXXXXXXX`) são reconhecidos e resolvidos para o alvo da
  palavra de carga. Os ARM têm 12 bytes (`ldr ip`/`bx ip`) ou 8 bytes (`ldr pc, [pc, #-4]`), e os Thumb, 2 bytes. Nenhum C os define, e eles não viram stub.
- As funções `static` que a unidade define contam como definidas. O pokebw2 deixa quase tudo local ao arquivo.
- O scan descarta o ramo `#ifdef BUGFIX`, como o boot faz. Sem isso, um `for (...) {` em cada ramo desalinha as chaves
  (`view_upper_screen.c`), e o resto do arquivo some do scan.
- Os includes vêm de `include/` e `lib/*/include` (`closure.pokebw2_include_dirs`).
- Os patches e stand-ins de `stubs/ov/` e `sdk/asm/ov/` são do Black, numerados pelos overlays do Black. No BW2
  ficam desligados, a menos que se passe um diretório próprio.

`--summary` em todos os overlays de `b2_us` (cerca de 100 s sem cache do scan):

| Medida | Valor |
|---|---|
| Overlays com código | 261 (os outros 83 do config não têm função; somam 2656 bytes) |
| Unidades | 1214 |
| Funções definidas (exportadas) | 13876 |
| Funções `static` | 18911 |
| Stubs | 148 |
| Declarações implícitas fora dos headers | 1 (`NNS_G3dGlbFlush`) |
| Unidades excluídas (corpo asm do mwcc) | 11 |

As unidades excluídas são as do DSProt (`lib/dsprot`: 5 no ov165 e as 5 `*_multi.c` no ov337) e o `crypt.c` da DWC
(ov189). As funções delas são quase todos os stubs (ov189 69, ov337 41, ov165 34). Uma `static` citada de fora da unidade
seguiria por um stub e aparece no resumo. Hoje a contagem é 0. A saída do BW1 continua idêntica byte a byte.

### Os overlays compilados

O `cmake/bw2.cmake` roda o `ovlink.py` no configure (`--set-name bw2`, em `build/.../bw2ovl`) e compila cada unidade
como no boot: cópia pelo `dsaddr.py` (asm cortado, sem `BUGFIX`) e um wrapper que inclui o cabeçalho de link da
unidade antes. O alvo `eidos_bw2_overlays` tem os 1213 objetos. O CI confere que cada unidade planejada vira um
objeto. Ajustes que a compilação pediu:

- `closure._header`: uma função `static inline` de um header também declara o nome. Antes o `ovlink` dava a
  `NNS_G3dGlbFlush` (`nnsys/g3d.h`) um protótipo próprio que conflitava com a definição. O BW1 sai idêntico.
- `-fshort-wchar` nos overlays: o `wchar_t` do DS tem 16 bits (`mb_wm.c` enche um `u16[]` com `L"multiboot"`).
- `dsaddr.py`: o `REBATTLE_TRAINER_COUNT` de `script_trainer_script.c` vira `enum`. O mwcc dobra o `const int`
  que dimensiona o array, e o C não.
- `tools/ovlink_exclusions_bw2.txt`, a lista padrão para uma raiz do pokebw2: `dsprot_cipher_entry.c`, cujo header
  traz o `asm` de cache do DS Protect. São 12 unidades excluídas no total.

### A tabela de overlays do Black 2

`tools/bw2_overlay_table.py` gera a `bw_overlay_table_generated` (`sdk/overlay.h`) a partir do config do pokebw2. Usa o
mesmo emissor do BW1 (`overlay_table.emit`). O CMake a gera em `bw2ovl/overlay_table.c`.

- Cada id do config tem uma linha: 344 overlays, de 0 a N-1, inclusive os que não têm código. A tabela é indexada
  por id, como a do jogo.
- O config não traz a tabela de overlays da ROM. O `file_id` é o próprio id, já que na FAT de uma ROM NDS os
  arquivos de overlay vêm primeiro e em ordem de id. A palavra de compressão é 0. O port lê o arquivo
  descomprimido (`extract/overlays_dec/y9_NNNN.bin`) e nunca usa esses dois campos.
- Uma função é `MATCHED` quando uma unidade C do overlay a contém, e `OPEN` caso contrário (veneers do linker).
  Nenhuma é `PRESENT`: quem responde pela presença são os overlays compilados.
- Os inicializadores estáticos vêm das palavras da seção `.ctor` (`Pokebw2.sinits`). São 5, todos no ov165
  (DSProt). A lista `KNOWN_SINIT` do BW1 só vale para o aletheia (`Aletheia.sinits`).
- `sdk/bw2/overlay_ids.h` redefine `OVERLAY_ID(n)` como o número `n`. No pokebw2 ele é o endereço do símbolo de
  linker `OVERLAY_<n>_ID`, que fica no endereço n. O header entra nos wrappers do boot e dos overlays, depois do
  header de link.

### O link dos overlays com o boot

O alvo `eidos_bw2_link` junta com `ld -r` o boot (`boot_combined.o`), os 1213 objetos dos overlays e o suporte
(`ovl_dispatch.c` com os trampolins, `ovl_arm9_stubs.c`, os `ovl_c.txt` e a tabela) em `bw2boot/bw2_combined.o`.
O `ld -r` falha se dois objetos definem o mesmo nome. O CI roda esse alvo e põe um teto no número de indefinidos.

- **Nomes de outro overlay:** o pokebw2 chama uma função de outro overlay pelo nome dela, onde o aletheia
  escreveria `func_XXXXXXXX`. Com o índice do pokebw2, o `Link.address` usa o endereço desse outro overlay e a
  chamada passa por um trampolim. Isso gera 3813 trampolins.
- **Declarações nos headers:** o pokebw2 declara nos headers o que os arquivos do aletheia declaram em si mesmos.
  Por isso, nomes que uma unidade usa sem chamar (uma função numa tabela, como `AspertiaCity_Init` em `gimmick.c`,
  ou os dados de outro overlay, como `BAG_PROC_FUNCTIONS`) também contam como referências (`Link.header_refs`).
  O symbols.txt diz se cada um é código ou dado (`Link.index_is_code`). Uma função ganha trampolim. Um dado é
  lido pelo ponteiro `bw_dsref`, ligado no carregamento. Isso vale para as unidades dos overlays e para as fontes
  do boot.
- **Boot e overlays:** os trampolins são definidos pelo dispatch. O `ovl_tramp_names.txt` vai para o
  `bootlink.py generate --overlay-names`, e o boot não gera stub para esses nomes (sem isso, o `ld -r` acusava
  definições duplicadas). Os dados de overlay que o boot lê (`TITLE_PROC_FUNCTIONS` e outros 18) vêm em `ovl_boot_data.txt`
  e vão para o `--overlay-data`. O boot os lê no endereço DS como constante de link (`(*bw_lc_X)`,
  `bw_ds_ptr(endereço)`), já que a imagem do overlay é carregada ali.
- **BW1 sem regressão:** tudo isso fica atrás de `CONFIG_INDEX` (só o pokebw2). O `ovlink --overlays ALL` do
  aletheia gera os mesmos arquivos de antes.

- **Janelas sobrepostas:** os overlays dividem faixas de endereço. O endereço de `TrainerAI_Think` (ov170) cai
  dentro da janela do ov036. Com o índice do pokebw2, só o overlay que define o nome é dono dele
  (`Link.foreign`), e só esse overlay ganha o alvo do trampolim (`_finish_stubs`). Sem essa regra, os stubs iam
  de 149 para 26235.

Resultado local: 176 indefinidos no objeto combinado, 149 stubs de overlay, e nenhum nome de outro overlay
indefinido. Os que faltam:

- bibliotecas TWL/DSi que o modo DS nunca chama (`CAMERA_*Core`, `DSPi_*`, `WCMi_Nwmif*`, `PhotoSign_*`);
- chamadas de BIOS (`SVC_*`);
- a camada de plataforma do Eidos (avatar, mods);
- libc;
- DSProt (`DSProt_Callbacks` chega a uma unidade pela macro `DSPROT_CHECKED_CALL`, que o scan não expande).

Alguns indefinidos não são para stub, porque um stub entraria em pânico numa chamada real:

- `bw_slot_arm9_020074D8` e `bw_slot_arm9_02018328`: o `ovlink` renomeia `SaveControl_GetMemoryLink` e
  `BattleSetup_SetTrainerRotation` para slots ARM9 que o `bootlink` não emite;
- `ov194_BackupMail` e `ov194_BackupRecords`: o `pokemon_trade_save.c` os define como `inline` do C99, que no gcc
  não gera definição externa;
- nomes que os overlays citam direto, sem os vínculos do boot: `SDK_AUTOLOAD_DTCM_START`, `__memcpy`,
  `_u32_div_f`, `OS_IrqHandler`, `AutoloadCallback`, `New/Free/DumpBucketSet`, `gsCryptRSAEncryptBuffer` e
  `bw_mod_manifest_publish_types`.

O link do módulo (passo 4) resolve esses casos um a um. Os demais, TWL e DSProt, recebem stubs e no-ops.

### O executável do Black 2

O alvo `eidos_bw2_boot` é o primeiro programa do Black 2. Ele junta o runner `engine/boot_bw2/main.c` ao objeto
combinado (boot e overlays).

- **O runner:** é mínimo de propósito. O `engine/boot` do BW1 puxa todo o sistema de mods (batalha, lojas,
  treinadores). O do BW2 faz só o essencial: reset da máquina (`sdk/bw2/port_reset_bw2.c`, a parte de máquina do
  `bw_port_reset`), instalação dos overlays (`bw_ovl_set_bw2`), `g3d_hw_reset`, constantes de link, o loop de
  frames como halt hook e o `NitroMain`. O `void main(void)` do `game_main.c` do pokebw2 é compilado como
  `NitroMain` (`main=NitroMain` só naquele wrapper).
- **O que faltava no link** está em `sdk/bw2/game_off.c`:
  - as chamadas de BIOS `SVC_CpuSet`, `SVC_GetCRC16` (o laço da BIOS) e `SVC_WaitByLoop`;
  - o runtime ARM: `_u32_div_f`, `__memcpy` e `MATH_CountLeadingZerosFunc`;
  - as bibliotecas só de TWL (câmera, DSP, Wi-Fi novo, `PhotoSign`, SNDEX, autoload TWL), que entram em pânico
    com o nome se forem alcançadas, já que o jogo só as chama com `OS_IsRunOnTwl`;
  - o RSA/hash da GameSpy (unidades asm excluídas);
  - o armazenamento do DSProt;
  - dois slots ARM9 que o `ovlink` usa e o `bootlink` não emite.

  O `sdk/cp.c` (o divisor) também entrou na lista da plataforma.
- **A MSL do pokebw2 tem mais que a do aletheia:** `malloc`, `calloc`, `free`, `realloc`, `exit`, `errno` e outros
  substituíam os do host (o `malloc` do host recursava no do jogo). Por isso recebem a grafia `MSL_`
  (`EIDOS_BW2_MSL_RENAMES`). O `memset` da MSL preenche com aritmética de ponteiro de 32 bits, então só a
  definição dele é renomeada, e o jogo usa o do host.
- **`PXI_InitFifo`:** o shim `func_020884A4` (`sdk/pxi.c`) agora leva o nome do pokebw2. O `gamespell.py` passou a
  ler `tools/bw2_platform.txt` como fontes do port do BW2 e tem uma exceção explícita para esse shim
  (`BLACK2_SHIM_COPIES`). A checagem de "substituto" o descartava porque ele chama outras funções do jogo.
- **Os asm do boot:** `sdk/bw2/asm_bw2.c` traz corpos C para os asm do pokebw2 que o boot alcança:
  - `MIi_CpuClearFast`, `MI_CpuComp8` e `OSi_CpuClear32`;
  - os registros de cache e de proteção do CP15;
  - `OS_GetDTCMAddress`;
  - o RC4 e o SHA-1 (`sha1_block`);
  - o leitor de NARC do GFL (`ArchiveMoveImageTop`).

  Os outros (troca de contexto, que o `sdk/os_thread.c` substitui; exceções; SHA-1 do TWL; espera do microfone)
  continuam como stubs nomeados. As funções ficam escritas por extenso, porque o `bootlink.py` lê as definições
  no texto: uma macro que gera funções deixa o stub no lugar e duplica o nome no link.
  O `tests/test_bw2_asm.c` (no CI) confere SHA-1, RC4, o laço do `CpuClearFast` e o leitor de NARC com vetores conhecidos.
- **PXI:** o `pxi_fifo.c` do pokebw2 guarda a tabela de callbacks como `static`, enquanto o `sdk/pxi.c` lê a sua
  (global no BW1). O `sdk/bw2/pxi_bw2.c` dá o `PXI_SetFifoRecvCallback` sobre a tabela do port. Sem ele, o
  callback do `PM_Init` não era visto, a resposta do ARM7 voltava com o bit de erro e o `PMi_WaitBusy` girava
  para sempre.
- **`PMi_WaitBusy`:** o laço só lê o `OS_GetProcMode` entre os testes da trava. No DS, a interrupção da FIFO chega
  no meio do laço. No port, a interrupção espera um ponto seguro, então no BW2 o `OS_GetProcMode` é um ponto
  seguro (`sdk/os_irq.c`, fora de handlers). O `OS_GetCpsrIrq` também é, para o método do `PMi_ForceToPowerOff`. O BW1 não muda.
- **Onde roda:** o jogo acessa os registradores por endereço fixo, o que exige o espaço do DS mapeado na
  identidade. Isso vale para o módulo wasm32, que é o que vai para o APK. No x86-64 nativo, o executável linka sem
  indefinidos, mas não roda: entra no `NitroMain` e cai no primeiro acesso a `REG_IME`. O BW1 também só confere
  uma recusa limpa em LP64.
- **wasm32:** com o toolchain do wasi-sdk, o mesmo alvo gera `eidos_bw2_boot.wasm`, com as opções de memória,
  imports e heap do `eidos_boot` do BW1. Os links relocáveis usam o `wasm-ld`. O módulo importa só a interface do
  host do Eidos, a WASI e o SDL. O programa do `host/` (o mesmo do BW1) o converte com wasm2c e o roda.
- **Janela:** com o SDL3 (`EIDOS_BW2_WINDOW`, ligado quando o `cmake/sdl3.cmake` o encontra), as duas telas
  aparecem empilhadas (composição do `g2d_hw_render_dsmem`).
  - Teclado: setas; Z = A, X = B, A = Y, S = X; Q = L, W = R; Enter = START; Shift direito = SELECT.
  - Clique ou toque na tela de baixo é a caneta.
- **Até onde chega sem dados:** com uma raiz de dados vazia, o boot roda o `SystemInit` inteiro (OS, PXI e o ARM7
  de mentira, o gerenciador de energia, os heaps). Ele para no `FS_LoadOverlay` do overlay 12, cuja imagem vem da
  ROM do jogador. O job `bw2-module` do CI confere exatamente essa parada.

### Com a ROM: o White 2 até a tela de copyright

A extração é a do BW1: `eidos_extract` compilado com `EIDOS_FAMILY_BW2` reconhece o White 2 (`IRDO`) e o Black 2
(`IREO`) pelo SHA-1 e gera `extract/`, com `data/`, os overlays e o ARM9 descomprimido. O runner recebe
`extract/data`. Com a ROM do White 2 (`-DEIDOS_BW2_VERSION=w2_us`), o boot passa a tela de copyright e entra na
demo do logo. O que foi preciso para chegar lá:

- **Tabela de endereços por versão:** o código do White 2 fica em outros endereços. `bw2_addrmap.table_path` dá
  `tools/bw2_addrmap.tsv` para o `b2_us` e `tools/bw2_addrmap_w2_us.tsv` para o `w2_us`. Uma versão sem tabela é
  recusada.
- **Chave de versão:** o pokebw2 compila com `BLACK2` ou `WHITE2` (o `configure.py` dele). O `cmake/bw2.cmake`
  escolhe pela versão. O endereço do `cardi_common` também é lido do `symbols.txt` da versão.
- **Shims do `sdk/boot/` que o BW2 dispensa** (`bw2_boot.NOT_FOR_BLACK2`). Eles resolvem divisões do aletheia, mas
  o pokebw2 tem as unidades inteiras, e alguns usam endereços do Black que no BW2 são outros dados:
  - `dwc_memfunc.c`: o setter do pokebw2 é `DWC_SetMemFunc` e preenchia a tabela da unidade, enquanto o
    `DWC_AllocEx` do shim chamava um alocador nulo;
  - `gx.c`: usa os campos do `gGXState` do Black e o `resetBankForX_`, que no BW2 é estático e virou stub;
  - `os.c`: escrevia no bss de exceção do Black (0x02151290).
- **VBlank:** o runner não tinha a metade "hardware" do VBlank (flag do DISPSTAT, VCOUNT, contador do ARM7 e o
  pedido de interrupção), que o BW1 faz no `boot_vblank`. Sem ela, o laço principal do jogo esperava no
  `OS_WaitIrq` para sempre depois da primeira volta, e nada era desenhado.
- **Objetos de overlays residentes:** o ov012 fica carregado e guarda cópias de dados de outros overlays
  (`BAG_PROC_FUNCTIONS` e similares) registradas nos endereços deles. A retirada só valia para overlays já
  descarregados. Agora `bw_data_withdraw_range` também retira, de um overlay residente, os objetos que caem na
  janela do overlay que vai carregar. Antes o ov162 (tela de abertura) não carregava.
- **Dados de overlay lidos pelo boot:** o `game_boot_proc.c` usa `TITLE_PROC_FUNCTIONS`,
  `BOOT_SCREENS_PROC_FUNCTIONS` e similares de overlays. A cópia no endereço DS guarda os ponteiros ARM da ROM,
  porque as seções das unidades C não são relocadas (os inicializadores são compilados). O `ovlink.py` agora dá
  ao `ovl_boot_data.txt` uma terceira coluna com o objeto compilado do overlay (`ov162_TITLE_PROC_FUNCTIONS`), e o
  `bootlink.py` renomeia o nome para ele: o boot lê o mesmo objeto que o código do overlay usa. Sem a terceira
  coluna, o comportamento anterior (constante de link no endereço DS) é mantido.
- **Som:** o ARM7 de mentira só confirma as listas de comandos do ARM9 (`finishCommandTag`) com o driver instalado,
  então o alvo de plataforma do BW2 compila `sdk/arm7/snd.c` com `BW_ARM7_SND_DRIVER=1`, como a biblioteca. O
  transporte acha cada lista pelos bits baixos do endereço, dentro de um pool. O do Black é o endereço DS do
  `sCommandArray`, mas o do pokebw2 é um `static` compilado. Por isso `sdk/bw2/snd_bw2.c` define o array (o corte
  passa a aceitar um estático que um shim define, `gamecut.data_definitions(statics=True)`) e liga o pool a ele.
  Sem isso, a demo do logo travava no `SND_WaitForCommandProc`.
- **Tela de título:** a abertura fica branca até alguém apertar um botão. Com START e A (`EIDOS_BW2_INPUT`, abaixo)
  o White 2 chega à tela de título, com o logo em cima e o Kyurem em 3D embaixo. Antes, uma leitura fora do limite
  em `g3d_light_normal` (engine/g3d/light.c) derrubava o host: o quadrado do brilho especular estourava, e o índice
  negativo da tabela de brilho agora satura em 127.
- **Toques programados:** `EIDOS_BW2_INPUT="1300 press START 6;1450 press A 6"` é o script do `sdk/input.h`, com
  `;` entre as linhas, para uma execução sem ninguém nas teclas.
- **No celular:** sem raiz de dados, ou com as opções que o host do Android passa, o runner procura a extração do
  jogador em `<EIDOS_HOME>/extract-bw2-<código>` (por exemplo `extract-bw2-IRDO`). Na primeira vez, abre o seletor de arquivos do sistema para a ROM, confere
  o código do cartucho da versão compilada (IRDO no White 2, IREO no Black 2) e extrai de forma atômica
  (`install/`). Numa janela em retrato, os botões do DS ficam na tela, abaixo das duas telas
  (`engine/boot_bw2/pad.c`, testado em `tests/test_bw2_pad.py`). Um dedo na tela de baixo é a caneta.
- **Paisagem:** o app do eidos trava o celular deitado (manifest e host). Nesse caso as duas telas ficam empilhadas
  no meio, com a cruz, L e SELECT à esquerda e A/B/X/Y, R, START e LOG à direita (`BW2_PAD_LEFT/RIGHT`). No
  primeiro teste no aparelho, o layout só existia em retrato: o jogo ficou pequeno, sem botões, e a abertura branca
  nunca avançava porque não havia como apertar START.
- **Log de depuração:** no celular, `Documents/eidos/w2-debug/log.txt` (com o acesso a todos os arquivos; senão,
  a pasta do app) recebe a saída e os erros do jogo, mais uma linha a cada 5 segundos com frame, FPS, teclas e
  DISPCNT. O log da execução anterior fica em `log.last.txt`. O botão LOG grava o estado e uma captura
  (`shot-NNN.bmp`). A contagem de frames e o FPS aparecem embaixo dos botões. O host deixa o `stdout` com buffer
  por linha no celular, para um jogo que trava manter as últimas linhas no arquivo.
- **APK:** o job `bw2-apk` do CI compila o módulo do White 2 e roda
  `android/build.py --app-id org.projectholon.eidos.w2 --app-name "eidos White 2"`, que instala ao lado do eidos
  do BW1. O artefato é `eidos-white2-debug`. Ele não leva dados do jogo: a ROM é do jogador.
- **Captura sem janela:** `EIDOS_BW2_SHOT=<arquivo.ppm>` grava as duas telas no último frame de uma execução com
  limite. `EIDOS_BW2_REGS=1` imprime DISPCNT, brilho mestre, POWCNT e VRAMCNT nesse momento.

### O DS Protect: emulação fiel

Depois do nome do rival, o `GameSystem_Init` carrega o ov337 e chama o DS Protect, a biblioteca anticópia da
Nintendo. No pokebw2 ela é asm do mwcc, e o código no overlay é cifrado e se modifica ao rodar. O port não a desliga
nem finge que ela passou. Ele roda o próprio código do overlay, com os bytes do cartucho do jogador, e responde ao
hardware que as checagens consultam como o console e o cartucho reais responderiam. As checagens decidem sozinhas.

- **Interpretador ARM** (`sdk/armint.[ch]`, testado em `tests/test_armint.c` e no CI): ARMv5TE em modo ARM, com a
  memória por callbacks.
- **Runtime** (`sdk/bw2/dsprot_bw2.c`):
  - roda a função pelo endereço dela na janela do overlay;
  - ponteiros do host cruzam como handles;
  - a pilha é um buffer próprio;
  - antes de rodar, troca os callbacks que o jogo gravou em `DSProt_Callbacks` (no endereço DS) por handles, e
    depois os devolve.
- **Pontes do SDK:** `OS_GetMacAddress`, `OS_GetOwnerInfo`, as travas e o `CARDi_ReadRom` respondem pelo endereço
  da versão (`cmake/bw2.cmake` lê do `symbols.txt`).
- **Porta do cartucho:** ROMCTRL, os bytes de comando e o registro de dados respondem com os bytes do dump do
  jogador (`header.bin`, `arm9.bin`, `arm7.bin`), com a decodificação de uma ROM de máscara:
  - o endereço dá a volta na capacidade do chip;
  - abaixo de 0x8000 lê a página em `0x8000 + (end & 0x1FF)`;
  - o ID do chip (B8) é o que o boot deixou em 0x02FFFC00.
- **O SDK do jogo usa a mesma porta:** um gancho de acesso no ROMCTRL entrega uma palavra a cada consulta. O host do
  wasm repassa 0x040001A0..A8.
- **Cabeçalho no boot:** o firmware copia o cabeçalho do cartucho para 0x02FFFE00, e o `CARD_Init` o copia para
  0x02FFFA80. O `bw_port_reset` do BW2 faz a parte do firmware (`bw2_card_boot_reset`). Sem o cabeçalho, a
  proteção lia o endereço errado e concluía "adulterado".
- **A soma de verificação do jogo** (`sdk/bw2/dsprot_port.h`, aplicada pelo `dsaddr.py` em quem inclui
  `dsprot/dsprot.h`):
  - lê os bytes do stub na janela, e não o endereço da função do host;
  - usa a semântica de deslocamento do ARM. O laço desloca de 37 até 1, e um deslocamento de 32 ou mais dá 0 no ARM
    e dá a volta no wasm.
- **Substitutos:** `stubs/ov_bw2/ov337_dsprot.c` e `ov165_dsprot.c` só repassam as chamadas (`--port-ov-dir`).
- **Rastreamento:** `EIDOS_DSPROT_TRACE=1` mostra os saltos para fora do overlay, os comandos do cartucho, os
  callbacks e a soma de cada stub.

Resultado com o White 2 do jogador: `DSProt_Init` (10842 instruções), `CallRunChecks2` e `CallRunChecks1` (495344
cada) rodam, e o jogo segue pelo callback "nop", o de cartucho legítimo.

Logo depois vem a demo 3D de abertura (ov293). O ov012 enfileira a `gDemo3DProcFunctions` do ov293 pelo endereço DS
e lia as palavras cruas da janela, que são endereços de funções `static` que nenhuma tabela resolve. Agora o
`ovlink.py` (só no pokebw2) liga a referência de um overlay a um dado que outro overlay define em C ao objeto do
overlay que o define, que é o que o código desse overlay lê. Isso vale para 174 nomes.

Pendente: os 0x88 bytes depois do programa (a assinatura que o `CARD_Init` lê em `rom_size`) não estão no extract.
Hoje a leitura dá zeros, com um aviso no log.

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

### As grafias `func_` do port

O `bw2_namematch.py` também procura par para as funções que `sdk/` e `stubs/` escrevem pelo endereço do Black
(`--kinds` inclui `spelling` por padrão) e que não têm o mesmo nome no pokebw2. São 86 nomes. Saíram 23 `candidate`,
22 `callsite`, 39 `weak` e 2 sem corpo. Revisei todos lendo os dois lados:

- Dos 45 `candidate` e `callsite`, 44 estão certos. `NNS_G2dResetOamSoftEmuAutoZOffset` → `OS_FinalizeDeliverArg` era
  só a mesma forma de uma linha; o par certo é `NNSi_G2dResetOamSoftEmuAutoZOffset`.
- Dos 41 `weak`, 40 viraram `manual`. Saíram pela ordem das funções nos arquivos (as três `NNSi_G2dFixup*` → os
  `Unpack*` do NCE, do NMC e do `g2d_Load.c`; `CLACT_SetAnimSeq` → `CellActorAnim_SetSequence`), pela ordem do runtime
  de ponto flutuante (`_s32_to_float` → `_fflt`, `__fmul` → `_fmul`) e por trechos únicos do corpo (a semente
  `0xc35ffb` de `GAMESYSTEM_ProcInit` → `GameSystem_Init`).
- `GFL_NET_SAVE_CreateScreenWork` fica `wrong`: nenhuma função do BW2 tem o mesmo corpo. O port só o cita num
  comentário.

Também comparei os corpos dos 283 pares feitos pelo mesmo nome. Dois nomes iguais apontam para outra função. O
`NNSi_GfdAllocLnkVram` do Black recebe o alinhamento: é o `NNSi_GfdAllocLnkVramAligned` do BW2. O
`CARDi_IdentifyBackupCore` do Black é o `CARDi_IdentifyBackupTask` do BW2. Os dois entram como `manual`, e uma linha
`manual` revista (`ok`) vale mais que o mesmo nome. Os outros pares de nota baixa são funções do SDK que um lado escreve em `asm` ou
com outra função inline.

### O declared set dos mods

`mod/declared_set.txt` lista as funções que um mod pode interceptar, com o endereço e o nome do Black e os eventos
que o port liga a cada uma (`save.begin`, `item.add`, `money.change`...). O `bootlink.py generate` emite um slot por
linha `arm9`; no BW2, ele procurava esses endereços do Black no espaço do BW2 e parava em 50 linhas. O
`bw2_portmap.py` agora lê as linhas `arm9` como mais um tipo de referência (`declared`), e o `bw2_namematch.py` as
pareia por padrão. As 56 linhas resolvem: 15 pelo mesmo nome (o SDK: `WM_*`, `DWC_*`, `FS_*`) e 41 pela tabela.

Das 39 funções do jogo, 16 saíram `candidate` ou `callsite` e estão certas. As 23 `weak` viraram `manual`, lendo os
dois lados: metade tinha par errado de mesma forma (`POKE_TOOL_RecoverAllPP` → `CancelFileStream`). Alguns pares:

- `SAVE_CONTROL_StartSave` → `SaveControl_StartSave`; `SAVE_CONTROL_MainSave` → `SaveControl_ContinueSave` (o mesmo
  apagar dos presentes de fora antes do passo do save);
- `MYITEM_SAVEDATA_AddItem` → `BagSave_AddItem`; `MISC_SetBadge` → `addBadge`; `GAME_DATA_GetMiscSave` →
  `getTrainerCardDataBlkAddress` (o bloco das insígnias e do dinheiro);
- `POKE_TOOL_PushMove` → `PokemonParty_SetLastMove`, `POKE_TOOL_RecoverAllPP` → `PokemonParty_PPRecover`,
  `POKE_TOOL_SetMoveSlot` → `PokemonParty_SetMove` (corpos iguais, campo a campo);
- `GAME_COMM_CallHandler` → `GameCommSystem_FieldCreate` e `GAME_COMM_CallKindNotify` → `GameCommSystem_FieldDelete`
  (nos dois jogos, quem chama é a criação e a destruição do campo);
- `COMM_PLAYER_SUPPORT_SetSeason` → `Season_Set` (chamado pela troca de mapa nos dois);
- `ZUKAN_SAVE_RegisterSeen` → `PokemonDex_RegistPkm`, `ZUKAN_SAVE_RegisterCaught` → `addPkmToDex`.

`GAME_DATA_LoadFromSave` → `GameData_LoadBackup` é `static` no BW2; o `generate` vai dizer se o slot aceita isso. As
linhas dos overlays (251) ficam para quando o `ovlink.py` ler o pokebw2: os overlays do BW2 são outros.

#### Os slots no BW2

O `bw2_addrmap.py` também traduz os endereços das linhas `arm9` do declared set (56 linhas a mais em
`tools/bw2_addrmap.tsv`). No pokebw2, o `bootlink.py` lê essas linhas pelo endereço do BW2 e mantém o nome e os
eventos do arquivo, que são o que o mod declara: `SAVE_CONTROL_StartSave` em `0x02007150` vira o slot de
`SaveControl_StartSave` em `0x020073AC`, com o evento `save.begin`. As 251 linhas dos overlays ficam fora da tabela
por enquanto, e o relatório conta quantas. No BW1 nada muda.

Com isso, o `generate` emite 50 slots (21 com evento) e pula 6. Os pulos são avisos e não param o link. Nos 6, nada
no link define o nome: `GameData_LoadBackup` (estático no BW2), `PML_MoveIsHM`, `DWCi_Init`, `WmReceiveFifo`,
`WmDataSharingReceiveData` e `WmDataSharingSendDataSet`.

Os protótipos dos slots usam os tipos dos headers do pokebw2 (`HeapID`, `PkmField`, `WMErrCode`). Esses headers ficam em
`include/` e `lib/*/include`, e não ao lado da unidade como no aletheia. Por isso o `ovlink.py` procura um `#include "..."`
primeiro na pasta do arquivo e depois em `ovlink.INCLUDE_DIRS`, que o `bootlink.py generate` preenche com os `-I` do
`compile_flags.txt`. Sem isso, 18 linhas paravam em "prototype does not normalise". No BW1, a lista fica vazia.

No BW2, o slot leva o endereço do BW2 no nome (`bw_slot_arm9_020073AC`). O `ovlink.py`, o `armdata.py` e o
`sdk/mod_v6.c` (que tem fixo `bw_slot_arm9_0200C248`, o `MISC_SetBadge` do BW1) ainda usam os endereços do Black.
Quando eles passarem a ler o pokebw2, esses endereços também precisam passar pelo `declared_rows`.

Para marcar um par, troque `review` para `ok` ou `wrong`. Um par achado à mão entra com `verdict` = `manual` e
`review` = `ok`. Rodar a ferramenta de novo mantém as revisões dos pares que não mudaram e as linhas `manual`, e o
`bw2_portmap.py` ignora os `wrong`. Uma linha `manual` também fica quando o nome não está entre os procurados, para
corrigir um par feito pelo mesmo nome. Um nome estático que mais de um arquivo do pokebw2 define vira `nome@arquivo`
(`AllocFromHead@lib/nnsys/src/fnd/expheap.c`).

Com a tabela, o mapa fica assim:

| Onde | Mesmo nome | Pela tabela | Falta | Total |
|---|---|---|---|---|
| `cmake/` | 185 | 108 | 3 (só teste) | 296 |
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
python3 -I -m unittest discover -s tests -p 'test_bw2_*.py'   # 67 testes
```

O CI também compila o teste sem a macro, para garantir que o build de Black/White continua igual, e roda o
manifesto e o mapa nas revisões fixadas (do aletheia baixa só o `layout/function_addrs.tsv`).

## Próximos passos

1. **Build:** integrar o restante da biblioteca do Eidos e linkar o módulo. A camada de IRQ já tem um único dono
   ("As tabelas de IRQ"). Seguem as dependências de FS, `armdata.py` e `ovlink.py`.
2. **Extração:** testar `bw_rom_extract` numa ROM de Black 2. É um cartucho NDSi Enhanced: confirmar que a região
   TWL é ignorada e que a FAT/FNT da parte NTR é lida inteira.
3. **SDK:** listar as funções do SDK que o BW2 chama e que o `sdk/` ainda não tem. Os dois jogos linkam o mesmo
   TWL-SDK híbrido, então a lista deve ser curta.

As etapas 2 e 3 precisam de uma ROM sua, que nunca entra no repositório (`*.nds` está no `.gitignore`).
