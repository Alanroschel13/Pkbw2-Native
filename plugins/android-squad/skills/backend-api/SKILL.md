---
name: backend-api
description: Especifica contratos API, auth, idempotência, cache e resiliência para o app Android.
---

- **when_to_activate:** Endpoints, payloads, versionamento, tokens/auth, rate-limit, sync ou erros HTTP.
- **skip_if:** Tarefas exclusivamente offline, locais em Room/SQLite ou de RE/recompilação.
- **inputs_required:** `refs` de client/DTO, SLA de latência, requisitos de consistência.
- **non_negotiable_rules:**
  - Definir schemas mínimos, códigos de erro determinísticos e chaves de idempotência.
  - Especificar políticas de `ETag`/cache, timeout, backoff com jitter e paginação.
  - Sinalizar breaking changes explicitamente.
- **forbidden_actions:** Escrever UI Android, detalhes de layout ou repetir payloads inalterados.
- **output_contract:** `api_contract_id`, diff de schema/headers e `handoff` para `frontend-android`/`programmer-android`.
