# Contexto para continuar o port do Black 2 / White 2

Este documento resume o estado do trabalho para quem continuar (pessoa ou agente). O detalhe técnico de cada etapa
está em `docs/port-bw2.md`.

## Objetivo

O Eidos (`eidos/`) é um port nativo de Pokémon Black/White: o código C do jogo, vindo de uma decompilação, vira
wasm32, depois C de novo (wasm2c) e por fim um binário nativo, empacotado num APK Android com SDL3. Hoje ele roda só
o BW1. O objetivo é o mesmo app rodando **Black 2 / White 2**, até um **APK que o dono do repositório possa testar**.

## Regras do repositório (seguir sempre)

- Responder ao usuário **em português**.
- `AGENTS.md`: usar o fluxo do Android Squad (skill em `plugins/android-squad/`). O auditor independente é obrigatório
  em mudanças grandes, nativas ou de engenharia reversa.
- **Nunca commitar ROM, save ou dados extraídos** (`*.nds` e `*.sav` estão no `.gitignore`). As decompilações
  (aletheia, pokebw2) são IP da Nintendo e ficam fora do repositório. Só código e ferramentas entram.
- Não colocar identificadores de modelo de IA em commits nem em PRs.
- Fluxo de PR usado até aqui: branch de trabalho, PR para `main` com descrição em português, CI verde (jobs `bw2-port`
  e `debug`), `mergeable_state` clean, merge com `merge_method=merge`, depois resetar o branch a partir de `main`.

## Versões fixadas

| Repositório | Uso | Revisão |
|---|---|---|
| aletheia (`Project-Holon/aletheia`) | decomp do BW1 | `4b68101e880fc0f8dae6565a4ebf6a8fc88bd491` |
| pokebw2 (`fuddlesworth/pokebw2`) | decomp do BW2 | `0d9be105b563c48dbff260a1e8d2e127f91ae35b` |

O pokebw2 está quase todo em C: 1790 unidades (arm9 535, ITCM 5, overlays 1225, twl 25) e só 163 corpos em asm. Os
arquivos `.s` restantes são scripts e animações do jogo (`res/`).

## Estrutura que importa

- `app/`: TwilightLibrary, um launcher Android que identifica ROMs. O job `debug` do CI gera `app-debug.apk`.
- `eidos/`: o port.
  - `eidos/android/build.py` empacota `libmain.so`, SDL3 e o módulo num APK arm64.
  - `eidos/tools/build64.py` faz o build em dois estágios: o módulo `eidos_boot.wasm` e depois o host.
- `eidos/cmake/bw2.cmake`: modo BW2 do CMake. O `CMakeLists.txt` inclui esse arquivo e faz `return()` quando recebe
  `-DPOKEBW2_ROOT=...`.
- Ferramentas em `eidos/tools/`:
  - `bw2_boot.py`: listas do boot;
  - `bootlink.py`: `plan` e `generate`;
  - `closure.py`: fecho de referências;
  - `gamecut.py`: corta das cópias o que o port define e o asm;
  - `dsaddr.py`: reescreve endereços nas cópias;
  - `gamespell.py`: grafias do BW1 para nomes do BW2;
  - `bw2_addrmap.py` / `bw2_addrmap.tsv`: endereços BW1 para BW2 (versão `b2_us`);
  - `bw2_headers.py`: cabeçalhos gerados do pokebw2, sem ROM.
- `eidos/sdk/inline/`: corpos em C para asm que fica dentro da unidade (ex.: `RtcWaitBusy.c`).
- `eidos/cmake/msl_renames.cmake`: renomes `MSL_*` da libc do jogo, usados por BW1 e BW2.

## O que já foi feito

1. **#13 e #14:** pares do declared set de mods; endereços do declared set traduzidos para o BW2 (50 slots, 6
   pulados); o `ovlink` busca tipos nos diretórios de include do pokebw2.
2. **#15:** mecanismo `sdk/inline/` (asm `static` mantido como C na própria unidade).
3. **#16 e #17:** dados que um shim também define viram `extern` na cópia (`OSi_ThreadInfo`, `OSi_IrqThreadQueue`,
   `cardi_common`). O `bootlink.py generate` do BW2 passou a terminar com rc=0.
4. **#18** (integrado à main): **as 546 unidades do boot do BW2 compilam.**
   - Alvo CMake `eidos_bw2_boot_game` (biblioteca de objetos), compilado no CI.
   - `bw2_headers.py` gera 1225 cabeçalhos (`constants/`, `text/`, `pms_words.h`, `script_ids.h`).
   - `gamecut`: `static asm` em protótipo perde o `asm`.
   - `closure.included_declarations` segue `#include <...>` pelos include dirs do pokebw2. As declarações implícitas
     caíram de 4923 para 5.
   - Compila sem erro com gcc 13 (LP64) e com o clang do wasi-sdk 25 (`wasm32`, `-c -O1`).
   - BW1 sem regressão: o `gamecut` dá saída idêntica nos 35088 `.c` do aletheia.

5. **#19** (integrado à main em `3e1f241`): primeiro link ELF relocável do boot no Linux. O parser e o
   cortador passaram a usar o ramo sem `BUGFIX`, que o compilador de BW2 também usa. O baseline ficou
   em 209 símbolos externos. Os jobs `bw2-port` e `debug` passaram.
6. **Branch `bw2/boot-asm`**: o alvo inclui as 50 fontes de `boot_asm_subst.txt`, levando o total a
   181 externos antes da plataforma. Memória, VM e diagnósticos do Eidos foram adicionados ao link
   Linux. O ELF inclui `main`, `bw_boot_link_init`, `MI_Copy48B`, `MTX_Identity33_`, `bw_ds_ptr` e
   `bw_panic`. O CI verifica a origem de `MTX_Identity33_` no objeto do substituto para detectar stubs.
   O gerador resolve por nome as substituições com par exato de SDK. Ao todo, 45 dos 50 objetos exportam
   a grafia esperada no plano. O total passou a 224 após as novas dependências do host. O link local CMake/Ninja
   passou com a revisão fixada de pokebw2, sem ROM. O PR #20 (Cost Guard) também está na main.

## Como reproduzir

```sh
# pokebw2 na revisão fixada
git init -q build/pokebw2
git -C build/pokebw2 fetch -q --depth 1 https://github.com/fuddlesworth/pokebw2.git 0d9be105b563c48dbff260a1e8d2e127f91ae35b
git -C build/pokebw2 checkout -q FETCH_HEAD

cd eidos
python3 -I -m unittest discover -s tests -p 'test_*.py'          # todos os testes (skipped=7 é normal)
cmake -S . -B ../build/bw2 -G Ninja -DPOKEBW2_ROOT=$PWD/../build/pokebw2
cat ../build/bw2/bw2boot/boot_plan.txt                            # o plano do boot
cmake --build ../build/bw2 --target eidos_bw2_boot_link -j 8     # Linux, sem ROM
readelf -h ../build/bw2/bw2boot/boot_combined.o                  # REL
nm -u ../build/bw2/bw2boot/boot_combined.o                       # dependências restantes
```

O `bootlink.py generate`, quando roda fora do CMake, exige a variável de ambiente `EIDOS_SOURCE_TREE=game`. Sem ela,
ele usa endereços do BW1.

Toolchain do wasm (usado no build do BW1 e no futuro módulo BW2):

- `tools/fetch_*` baixam wasi-sdk 25, binaryen 123 e wabt (wasm2c) para `~/.cache/eidos/`.
- SDL3 para Linux sem X11:
  `fetch_sdl.py --flavor source --build --tag linux --cmake-arg=-DSDL_UNIX_CONSOLE_BUILD=ON --cmake-arg=-DSDL_X11=OFF --cmake-arg=-DSDL_WAYLAND=OFF`.
- O build do BW1 sem ROM para em `build/gen/words_sha1_*.inc`, um arquivo derivado da ROM. Isso é esperado.

## O que falta até um APK do BW2

Em ordem:

1. **IRQ (feito).** Com `EIDOS_FAMILY_BW2`, as tabelas do shim levam os nomes do pokebw2 (`OS_IRQTable`,
   `OSi_IrqCallbackInfo`), definidas em `sdk/bw2/os_irq_tables.c`, e o corte de dados torna `extern` as do
   `os_irqTable.c`. O `sdk/os_interrupt.c` entra no link parcial, e o CI confere que há uma única definição.
   Regra: fontes só do BW2 com nomes do pokebw2 ficam em `sdk/bw2/`, nunca em `sdk/*.c`, que os geradores do BW1
   leem sem avaliar `#ifdef`. Fonte do port que usa `g_02FE0020`/`g_02150F38` precisa de `EIDOS_FAMILY_BW2` nos
   alvos do BW2. Detalhes: "As tabelas de IRQ" em `docs/port-bw2.md`.
   Falta testar DMA, NDMA e timers em execução, o que exige o módulo linkado.
2. **Restante do link.** Usar `nm -u` para reunir os grupos de SDK e host em lotes pequenos. As
   referências `FS_*`, `OS_*` e os símbolos de overlay são pontos de partida. Integrar a biblioteca
   da plataforma ao alvo do módulo e resolver dependências de `armdata.py`, `ovlink.py` e
   `sdk/mod_v6.c`, ainda ligados ao layout do BW1. Feito: as fontes do SDK que o boot chama
   (`eidos/tools/bw2_platform.txt`, sem `sdk/mod_*`) e o heap em blocos do host; os shims do BW2 não incluem
   mais `stubs/*.c` nem `sdk/aliases.c` ("O SDK do Eidos e o heap no link parcial" em `docs/port-bw2.md`).
   O relatório registra 109 stubs abertos e 32 rotinas assembly pendentes; o `PXI_InitFifo` segue stub (heurística do
   `gamespell.py`). Feito também: camadas de hardware do Eidos (ARM7, g3d, frame, g2d), mod/idioma/link desligados
   em `sdk/bw2/`, e as 11 constantes do linker do pokebw2 ("As camadas do Eidos no link parcial e as constantes do
   linker" em `docs/port-bw2.md`). O que falta indefinido é libc e o que está fora do módulo `main` (passo 3).
3. **Overlays:** as 1225 unidades `ovNNN` via `ovlink.py`. Feito: o índice do pokebw2 no `ovlink.py`. São 261
   overlays e 1214 unidades, com 148 stubs e 11 unidades asm excluídas (DSProt e o `crypt.c` da DWC) ("Os overlays: o índice do pokebw2" em
   `docs/port-bw2.md`). Feito também: os 1213 objetos compilam no CI (alvo `eidos_bw2_overlays`, "Os overlays
   compilados"). Feito também: a tabela de overlays gerada do config (`tools/bw2_overlay_table.py`, 344 overlays)
   e o link dos overlays com o boot (`eidos_bw2_link`). Os nomes de outro overlay e os nomes declarados só em
   headers viram trampolins ou ponteiros `bw_dsref`. Os dados de overlay que o boot lê entram por `--overlay-data`.
   Restam 176 indefinidos, nenhum de outro overlay ("A tabela de overlays do Black 2" e "O link dos overlays com o
   boot" em `docs/port-bw2.md`). Falta dar no-ops do port às funções DSProt: os inicializadores estáticos do ov165
   são stubs.
4. **Executável e módulo (feito).** O alvo `eidos_bw2_boot` (runner `engine/boot_bw2/main.c`) linka nativo e em
   wasm32 (`eidos_bw2_boot.wasm`). O `host/` do BW1 o converte e roda. Com raiz vazia, o boot faz o `SystemInit`
   inteiro e para no overlay 12, que vem da ROM. O job `bw2-module` do CI confere essa parada ("O executável do
   Black 2" em `docs/port-bw2.md`). Ainda fica para decidir com o dono o DSProt: o checksum do código nunca bate num
   port recompilado.
5. **Instalação do BW2:** escolher a ROM e extrair `extract/` (`overlays_dec/`, `layout.json`, arquivos), como o
   `install/` faz para o Black. Depois, rodar com os dados e corrigir as próximas paradas.
6. **APK:** levar o módulo ao `eidos/android/build.py` e publicar o APK do BW2 como artefato do CI.
7. **Teste com ROM real:** só o dono tem a ROM. Validar `bw_rom_extract` num cartucho NDSi Enhanced (a região TWL
   deve ser ignorada) e ver até onde o boot chega.

Expectativa realista: um APK que abre e para cedo deve sair antes. Jogar de verdade exige as etapas 1 a 3 completas.

## Desenho pela GPU (3D na resolução da tela)

O runner do BW2 (`engine/boot_bw2/main.c`) abre a janela com OpenGL e usa o apresentador do eidos
(`engine/platform/plat_gl*.c`, API `eidos_gl_view_*`). Sem OpenGL, ou com `EIDOS_BW2_NOGL=1`, volta ao
renderer do SDL e ao 3D da CPU.

- A GPU desenha o 3D a partir do snapshot do quadro (`g3d_hw_snapshot`) no tamanho em que ele aparece na janela.
  A CPU deixa de rasterizar o 3D (`g3d_hw_skip_raster`), exceto quando o snapshot usa algo que a GPU não cobre.
- O 2D da tela principal é composto duas vezes no mesmo passe: sobre um 3D branco opaco e sobre um preto
  (`g2d_hw_main_zero_request`). A diferença dá, por pixel, quanto do 3D aparece. O 2D vira uma imagem com
  alfa = 1 − k e cor = preto / (1 − k), desenhada sobre o 3D da GPU. Assim valem a mistura de 2D sobre 3D e os
  fades.
- Com a captura de tela ligada (`DISPCAPCNT`), o quadro 1x vem da GPU (`eidos_gl_read3d_1x`) e a tela é mostrada
  como composta.
- O 3D da GPU deixa a viewport no tamanho dele. `eidos_gl_view_keep3d` devolve a viewport da janela.
- As 4 funções do cenário de batalha refeito do Black (`bmap_leaf_*`, `bmap_mount_hidden`) respondem
  "nenhum" em `engine/boot_bw2/bmap_off.c`.
- Teste local com GPU simulada (Mesa llvmpipe): `SDL_VIDEO_DRIVER=offscreen` com `libegl1` e `libegl-mesa0`.

## Controles da tela única (controle escondido)

Na tela única, o controle completo fica escondido, como no eidos original do Black. No lugar dele aparecem:

- **Direcional flutuante:** aparece onde o dedo toca na metade esquerda e tem 8 direções. Se o dedo passa do anel, o anel acompanha.
- **A e B:** no canto de baixo à direita.
- **L, Y ITEM, SELECT, START, X MENU e R:** numa barra no topo. Se sobra espaço dos lados da imagem 4:3 do DS, ficam em colunas nessas faixas, fora das caixas de texto do jogo.
- **CONTROLE, TELA 2 e ☰:** embaixo à esquerda.
  - CONTROLE traz o controle completo (pad.h) de volta e esconde de novo.
  - TELA 2 abre o painel da tela de baixo.
  - ☰ é o menu LOG.

Onde está no código:
- Desenho em `bw2_hud_draw` (pad.c), com alpha próprio sobre fundo transparente.
- Posições em `bw2_layout`, tabela `g_hud`.
- Toque em `bw2_window_input`.
- `EIDOS_BW2_PADS=1` começa com o controle completo.

## Telas do eidos e história testadas com a ROM (dezembro de 2026)

Telas que já usam o visual do eidos no White 2, todas testadas com a ROM:

- Tela inicial e menu de continuar (overlay 162).
- Menu X.
- Equipe (165) e resumo (207), com as 4 páginas sobre o campo desfocado.
- Bolsa (142).
- Entrada de nome (280).
- Salvar.
- Loja / Poké Mart (36). A receita do BW1 lê o `ShopScriptWork` pelo leitor
  `engine/boot_bw2/unit_exports/src_field_script_script_command_shop.inc`.
- Batalha (167/168): selvagem, captura e subida de nível.

Telas que funcionam mas ainda mostram as duas telas do DS lado a lado (o modo
padrão do eidos para telas sem receita):

- Pokédex (299).
- Cartão de treinador.
- Opções.
- PC / caixas.

Trecho da história percorrido sem travar:

1. Aspertia: Centro Pokémon, evento da mãe e da irmã.
2. Portaria (Potion do guarda).
3. Rota 19: demonstração de captura da Bianca, batalhas selvagens.
4. Floccesy: evento do Alder.

Correções feitas nesse caminho:

- **Divisão por zero:** segue o DS (resultado é o dividendo), em `sdk/bw2/game_off.c`.
- **Zona do topo e do log:** lê a zona do jogador
  (`Field_GetPlayerStateZoneID`), não `Field.zoneId`, que não muda ao cruzar
  uma borda sem portaria.
- **EXP do próximo nível:** `POKE_TOOL_GetExpForLevel` e
  `POKE_TOOL_GetLevelMinExp` chamam `PML_UtilGetPkmLvExp` e
  `getExpForPkm_Wrapper` (`engine/boot_bw2/ui_bridge.c`).

Para planejar caminhos em testes sem tela: a matriz de mapas fica em
`a/0/0/9`, com o arquivo 0 sendo o mundo. Cada bloco tem 32×32 casas e indica
a zona. A colisão vem dos arquivos de bloco em `a/0/0/8` (cabeçalho `WB` ou
`GC`, seção de terreno com `u16 w,h` e casas de 8 bytes). No tipo da casa, o
bit 16 é colisão e o bit 18 é grama.
