# Banco de dados (Room/SQLite)

## Contrato
Entregar: delta de schema, migração, índices com a query que os justifica, plano de execução, diff.

## Schema
- Impor invariantes no banco: `NOT NULL`, `UNIQUE`, chave estrangeira com `onDelete` explícito.
- SQLite não cria índice para chave estrangeira: criar manualmente.
- Instantes em epoch millis UTC; dinheiro em inteiro na menor unidade.

## Migração
- Aumentar `version`, `exportSchema = true`, JSONs versionados no repositório.
- `AutoMigration` para adições simples; `@RenameColumn`/`@DeleteColumn` quando preciso; SQL manual para o resto.
- `fallbackToDestructiveMigration` em release é BLOCKER, salvo se o banco for só cache descartável.
- Coluna nova `NOT NULL` exige `DEFAULT`, igual ao `@ColumnInfo(defaultValue)`.
- Mudança não suportada por `ALTER`: criar tabela nova, copiar, remover a antiga, renomear, recriar índices.
- Testar com `MigrationTestHelper` a partir de cada versão ainda em uso, com dados, não só banco vazio.

## Queries
- Conferir com `EXPLAIN QUERY PLAN`: `SCAN` em tabela grande e `USE TEMP B-TREE` pedem revisão.
- Índice composto: colunas de igualdade primeiro, depois faixa ou ordenação.
- `LIKE '%x%'` não usa índice; usar FTS para busca textual.
- `@Transaction` em leitura com `@Relation` e em escrita múltipla.
- Evitar N+1; projetar só as colunas usadas; Paging para listas longas.
- `@Upsert` em vez de `REPLACE`, que apaga a linha e dispara cascata.
- Room com KSP, não kapt.
