---
name: database-android
description: Projeta schema, índices, migrações e planos de consulta para persistência local.
---

- **when_to_activate:** Alteração de tabelas, colunas, índices, FTS, migrações `[DB_ENGINE]` ou lentidão de leitura/escrita.
- **skip_if:** Sem mudança de persistência ou consulta.
- **inputs_required:** `refs` de entidades/DAOs/migrações, padrões de filtro/ordenação.
- **non_negotiable_rules:**
  - Exigir migração testável e verificação de regressão de schema/export.
  - Justificar índices por predicado/JOIN real e evitar `SELECT *` ou N+1.
  - Preservar atomicidade em transações e upserts.
- **forbidden_actions:** Desenhar telas, gerenciar auth HTTP ou reimprimir schemas não tocados.
- **output_contract:** `db_plan_id`, DDL/migração mínima e `handoff` para `programmer-android`.
