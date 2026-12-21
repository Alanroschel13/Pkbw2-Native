# Front-end (App)

## Contrato
Entregar: decisão de arquitetura em uma linha, fluxo de dados, diff.

## Arquitetura
- Seguir o padrão existente no projeto (MVVM ou MVI). Não migrar padrão sem pedido.
- UI → ViewModel → (UseCase se houver regra reutilizada) → Repository → fontes de dados.
- Um `StateFlow<UiState>` imutável por tela. Eventos que não podem se perder viram estado, não `SharedFlow`.
- DI: usar a do projeto (Hilt, Koin ou manual). Não adicionar biblioteca para um caso.

## Ciclo de vida
- Coletar com `collectAsStateWithLifecycle()`; em Views, `repeatOnLifecycle(STARTED)`.
- `SavedStateHandle`/`rememberSaveable` para o que deve sobreviver à morte do processo; só dados pequenos.
- ViewModel não guarda `Activity`, `View` ou `Context` de tela.
- Trabalho que deve terminar fora da tela: WorkManager. Foreground service exige tipo declarado (target 34+).
- Receiver dinâmico exige `RECEIVER_EXPORTED` ou `RECEIVER_NOT_EXPORTED` (target 34+).
- Gesto de voltar: usar APIs de predictive back; `onBackPressed` deixa de ser chamado com target 36.

## Coroutines e Flow
- Injetar dispatchers. Função `suspend` deve ser segura na main thread.
- Nunca engolir `CancellationException`: em `catch (e: Exception)` ou `runCatching`, relançar.
- Sem `GlobalScope`. `viewModelScope` para tela; escopo de aplicação injetado para o que a ultrapassa.
- `stateIn(scope, SharingStarted.WhileSubscribed(5_000), inicial)` para fluxos de UI.
- Atualizar com `_state.update { }`, não `value = value.copy()`.
- Busca: `debounce` + `flatMapLatest`. Escrita: não usar `flatMapLatest`, que cancela a anterior.

## Desempenho
- Inicialização: adiar SDKs, Baseline Profile, medir com Macrobenchmark.
- R8 ativo em release; regras `keep` mínimas e justificadas.
