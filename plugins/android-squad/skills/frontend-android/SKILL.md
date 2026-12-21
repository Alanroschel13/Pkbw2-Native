---
name: frontend-android
description: Define arquitetura de app Android, ciclo de vida, concorrência e DI.
---

- **when_to_activate:** Novos módulos, StateFlow/UDF, escopo de Coroutines, navegação entre features ou DI.
- **skip_if:** Ajuste pontual de layout, migração SQL isolada ou patch binário.
- **inputs_required:** Requisitos funcionais, `refs` de ViewModel/UseCase/DI.
- **non_negotiable_rules:**
  - Impor separação estrita de camadas (UI -> State/UseCase -> Data) e cancelamento estruturado.
  - Amarrar fluxos a ciclo de vida (`repeatOnLifecycle`/equivalente) para evitar leaks.
  - Declarar fronteiras de módulo e dependências antes da implementação.
- **forbidden_actions:** Gerar boilerplate repetitivo de telas, SQL bruto ou alterar binários.
- **output_contract:** `arch_delta_id`, contratos de estado/DI e `handoff` para `programmer-android`.
