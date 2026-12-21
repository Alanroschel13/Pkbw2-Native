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

## Testes

Os dois rodam no job `bw2-port` do CI, sem ROM:

```sh
cd eidos
cc -std=c99 -Wall -Wextra -Werror -DEIDOS_FAMILY_BW2 -Iinstall -Isdk tests/test_rom_family.c \
   install/ndsrom.c install/sha1.c install/fsutil.c install/blz.c -o /tmp/trf && /tmp/trf /tmp
python3 -I -m unittest discover -s tests -p test_bw2_manifest.py
```

O CI também compila o teste sem a macro, para garantir que o build de Black/White continua igual, e roda o
manifesto no pokebw2 fixado.

## Próximos passos

1. **Build:** o `cmake/boot.cmake` compila um arquivo por função a partir de `src/matched/` do aletheia e percorre as
   chamadas a partir de `NitroMain`. O pokebw2 tem um arquivo por unidade de código. O próximo trabalho é gerar, a
   partir do manifesto, a lista de fontes e a tabela de overlays que o `boot.cmake`, o `overlays.cmake` e o
   `tools/ovlink.py` esperam. Isso substitui `ALETHEIA_ROOT` por uma raiz de decomp com a família escolhida.
2. **Extração:** testar `bw_rom_extract` numa ROM de Black 2. É um cartucho NDSi Enhanced: confirmar que a região
   TWL é ignorada e que a FAT/FNT da parte NTR é lida inteira.
3. **SDK:** listar as funções do TWL-SDK que o BW2 chama em modo NTR e que o `sdk/` ainda não tem.

As etapas 2 e 3 precisam de uma ROM sua, que nunca entra no repositório (`*.nds` está no `.gitignore`).
