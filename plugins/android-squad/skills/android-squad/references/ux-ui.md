# UX e UI

## Contrato UX
Entregar: fluxo em uma linha (`A → B → C`), tabela de estados, riscos de acessibilidade. Nada além disso.

- Cobrir loading, vazio, erro (com ação de recuperação), offline, conteúdo parcial e permissão negada.
- Latência percebida: sem indicador abaixo de ~300 ms; skeleton ou progresso acima disso; UI otimista só se reversível.
- Preservar entrada do usuário em rotação, morte de processo e erro de envio.
- Acessibilidade: alvo mínimo 48dp, contraste 4.5:1 (texto normal), `contentDescription` só em imagem informativa,
  ordem de foco, fonte em 200%, sem depender só de cor.

## Contrato UI
Entregar: componentes criados/alterados, tokens usados, diff.

- Usar `MaterialTheme` ou os tokens do projeto; nada de cor, tamanho ou string fixos no composable.
- Composable de tela recebe estado e callbacks; estado elevado; `Modifier` como primeiro parâmetro opcional.
- `targetSdk` 35+: edge-to-edge é imposto; tratar `WindowInsets`. Em 36 não há opt-out, e em telas sw ≥ 600dp
  restrições de orientação e redimensionamento são ignoradas: usar layout adaptativo.

## Recomposição e overdraw
- Medir antes de otimizar (Layout Inspector, relatórios do compilador Compose, Macrobenchmark em release).
- Listas lazy com `key` estável e `contentType`.
- Adiar leitura de estado que muda a cada frame: `Modifier.offset { }`, `graphicsLayer { }`, `drawBehind { }`.
- `derivedStateOf` só quando a entrada muda mais que o resultado.
- Coleções do Kotlin são instáveis para o compilador; com strong skipping (padrão desde Kotlin 2.0.20)
  a comparação é por referência: manter a instância ou usar coleções imutáveis.
- Evitar fundos opacos empilhados, `alpha` em grupos grandes e blur em GPU de entrada.
