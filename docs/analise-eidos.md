# Análise do Eidos e caminho para Black 2 / White 2

Data: 2026-12-21. Artefato analisado: `eidos-android.apk`
(SHA-256 `19de95b649ccb45a1c1eba1ae313c965fcf9fc4042421c79b36c45de15aad2a3`).

## 1. O que o APK é

| Item | Achado | Certeza |
|---|---|---|
| Pacote | `org.projectholon.eidos`, activity `EidosActivity` estende `org.libsdl.app.SDLActivity` | confirmado (`classes.dex`) |
| Java | Só o template do SDL3 (input, áudio, HID, file dialog). Nenhuma lógica de jogo | confirmado |
| Nativo | `lib/arm64-v8a/libSDL3.so` (2,6 MB) + `libmain.so` (64 MB, **com `.symtab`**, 174 mil símbolos) | confirmado |
| Toolchain | clang 21/22 do NDK, LTO, AGP 8.7.3, só arm64-v8a | confirmado (`.comment`) |
| Código do jogo | 111.777 símbolos `w2c_game_*`: funções com nome do jogo (`FIELD_*`, `BTLV_*`, `GFL_*`, `ov021_FLDMMDL_*`...) | confirmado |
| Pipeline | C do decomp → **wasm32** → **wasm2c** → C → clang arm64. Prefixos `w2c_`, `byn$fpcast-emu$` (Binaryen) | confirmado |
| Host | `host_*`, `w2c_eidos_*` (fibers, sockets, heap, `pick_rom`, `pick_save`), `w2c_wasi_*` | confirmado |
| ROM | Códigos aceitos: `IRBO/IRAO` (EN), `IRBF/IRAF`, `IRBD/IRAD`, `IRBI/IRAI`, `IRBS/IRAS`. Valida SHA-1 (`bw_rom_known_sha1`) | confirmado |
| Mods | `https://raw.githubusercontent.com/Project-Holon/katalogos/main/index.json` | confirmado |

**Não é um emulador.** O APK roda o código decompilado do jogo compilado como código nativo. Os assets
(gráficos, mapas, textos, som) vêm da ROM do usuário, extraída na primeira execução.

## 2. O projeto é open source

A engenharia reversa levou ao código-fonte, o que muda a estratégia: não é preciso fazer RE do binário.

- [Project-Holon/eidos](https://github.com/Project-Holon/eidos) (MIT): o port. Lido em `66c38fb`.
- [Project-Holon/aletheia](https://github.com/Project-Holon/aletheia): decomp **byte-matching** de Black/White (100%).
- [fuddlesworth/pokebw2](https://github.com/fuddlesworth/pokebw2): decomp de Black 2/White 2. Lido em `0d9be105b`:
  `docs/nonmatching-functions.md` diz que **todas as funções estão em C e batem**, exceto uma função mantida em asm.
  São 1.795 arquivos `.c` e 344 overlays.

O passo que torna o Eidos possível (um decomp completo) **já existe para o BW2**.

### Arquitetura do Eidos (de `docs/architecture.md`)

```
jogo          aletheia src/game + stubs/ (funções substituídas)
sdk/          o que o jogo chama: arquivos, threads, heap, IRQ, ARM7 em HLE, mapa de memória do DS
engine/       g2d, g3d, audio (hardware do DS em C), world (batalha no mapa), ui (tela única),
              boot (frame), platform (SDL3)
host/         só em 64 bits: o programa em volta do módulo wasm (fibers, WASI, GL ES)
```

- O jogo escreve nos registradores e na VRAM simulados (`sdk/dsmem.c`). Depois do frame, `engine/g2d` e `engine/g3d`
  leem essa memória e desenham. O código de desenho do jogo não muda.
- **Por que wasm:** as structs do jogo assumem ponteiros de 4 bytes. Em LP64 elas quebram. O wasm32 é ILP32 em
  qualquer plataforma e, depois do wasm2c, vira C portável (`docs/lp64.md`). Mediram 0 structs com layout diferente
  do ARM.
- Android: `android/` é o `android-project` do SDL3. `host/pick_mobile.c` usa o SAF para pedir a ROM.

## 3. O que muda para Black 2 / White 2

Medido no código do Eidos e nos dois decomps:

| Camada | Tamanho | Reuso para BW2 |
|---|---|---|
| `host/` (wasm2c, fibers, WASI, GL ES) | 11 mil linhas, 0 referências a endereços do jogo | **direto** |
| `engine/platform`, `engine/boot` | 4 de 38 e 3 de 17 arquivos acoplados | quase direto |
| `engine/g2d`, `g3d`, `audio` | hardware do DS, mas 22 de 28 arquivos citam endereços ou overlays do BW1 | adaptar os pontos de contato |
| `sdk/` + `sdk/arm7` | 149 mil linhas, a maioria acoplada | o SDK é o mesmo: os dois jogos linkam o TWL-SDK híbrido (`layout/symbols_sdk.json` do aletheia: `Rom/TWL.HYB`; correção de 2026-12-21). Faltam as funções que só o BW2 chama |
| `stubs/` | 38 `reimpl_<endereço BW1>` + 119 `patch_ovNNN_*` | **refazer**: endereços e overlays são do BW1 |
| `engine/ui`, `engine/world` | 43 de 54 e 8 de 20 arquivos acoplados; câmeras de ~150 locais do BW1 | refazer depois. São features, não são necessários para jogar |
| `install/ndsrom.c` | tabela de SHA-1 e extração do BW1 | trocar pelos SHA-1 que já estão em `Edition.java` |
| Build (`cmake/boot.cmake`, `overlays.cmake`, `tools/ovlink.py`) | lê o `layout/` do aletheia | escrever um adaptador para o `config/b2_us/` (dsd: `delinks.txt`, `symbols.txt`) do pokebw2 |

Nomes: dos 33 mil nomes de função do BW1 no APK, só **2.684** existem igualmente no pokebw2, quase todos do SDK
(`DWC*`, `NNS*`, `OS*`, `GX*`). O código de jogo usa outra convenção (o pokebw2 segue o
[swan](https://github.com/ds-pokemon-hacking/swan), por exemplo `GFL_HEAP_Alloc` não existe lá). Portar cada stub
exige achar a função equivalente pelo comportamento, não pelo nome.

## 4. Caminho recomendado

Fazer um fork do Eidos (MIT) apontado para o pokebw2, em vez de reescrever a engine. Com cada feature desligada, o
jogo roda o próprio código (regra 2 do Eidos). Por isso o primeiro alvo é o **layout clássico de duas telas**, sem
batalha no mapa, tela única, mods ou multiplayer.

1. **Base:** compilar o Eidos original para desktop 64 bits com uma ROM de Black, para ter uma referência que funciona.
2. **Build:** `DECOMP_ROOT` no lugar de `ALETHEIA_ROOT` e um adaptador `config/b2_us` → manifesto de fontes, overlays
   e endereços que o `boot.cmake` e o `ovlink.py` esperam.
3. **ROM:** `install/ndsrom.c` com `IREO` (Black 2) e `IRDO` (White 2) e os SHA-1 do pokebw2. Extrair só a parte NTR
   (ignorar ARM9i/ARM7i do DSi).
4. **SDK:** completar os shims com as chamadas TWL que o BW2 faz em modo NTR, até `NitroMain` chegar à tela de título.
5. **Stubs:** portar só os stubs que o boot e o overworld exigem. Usar os testes de impressão digital do Eidos
   (`patch_originals`, `check_game_layout`) para manter cada um ligado à função certa.
6. **Jogo:** título → overworld → batalha → save (compatível com `.sav` de emulador).
7. **Android:** reaproveitar `android/` do Eidos com um `applicationId` próprio.
8. **Features:** tela única, batalha no mapa e mods, uma por vez.

Estimativa: as etapas 1 a 4 são o grosso do risco e levam semanas a meses de trabalho dedicado. O Eidos levou meses
com um decomp já pronto.

### O que fazer com este repositório

O `Edition.java` e o leitor NitroFS (`rom_reader.cpp`) estão corretos, mas o Eidos já faz essa verificação e
extração no nativo (`install/`, `host/pick_mobile.c`). No modelo do Eidos o launcher Java some: o SDL abre a
`libmain.so`, e ela pede a ROM. O valor deste repositório está em virar o fork do Eidos para BW2, e o leitor atual
pode servir de teste para a extração da ROM do BW2.

## 5. Limites e cuidados

- O `src/` dos decomps não tem licença (é propriedade da Nintendo, conforme o `LEGAL.md` do aletheia). O Eidos
  distribui só o binário e nenhum asset. Siga o mesmo modelo: nunca inclua a ROM nem dados extraídos.
- O `libmain.so` do APK tem símbolos e serve para comparar comportamento, mas o código-fonte é a referência.
- Não foi executado nada do APK. Toda a análise foi estática.
