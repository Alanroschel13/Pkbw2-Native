# Cost Guard

Plugin do Claude Code para analisar o custo do uso de IA no projeto.

## O que tem

- **Skill `cost-guard`** (`skills/cost-guard/SKILL.md`): gera o relatório com padrões de uso, recomendação de modelo e
  esforço por tipo de tarefa, otimizações de contexto e projeção mensal de tokens.
- **Medidor** (`skills/cost-guard/scripts/analyze.py`): lê os transcripts do Claude Code
  (`~/.claude/projects/<projeto>/*.jsonl`) e reporta tokens (entrada, cache, saída, raciocínio), modelos, ferramentas,
  compactações e o contexto inicial do projeto. Só lê; não usa tabela de preços.
- **Hooks** (`hooks/hooks.json`):
  - `SessionEnd` grava `.claude/session-log.md`;
  - `PreCompact` grava `.claude/compaction-logs/AAAA-MM-DD.md`.

  Um erro no hook nunca interrompe a sessão.

## Instalação

```
/plugin install cost-guard --marketplace Alanroschel13/Pkbw2-Native
```

## Uso

Peça "cost guard", "quanto estou gastando" ou "como reduzir o custo". Também dá para rodar o medidor direto:

```sh
python3 plugins/cost-guard/skills/cost-guard/scripts/analyze.py --project . --days 30
python3 plugins/cost-guard/skills/cost-guard/scripts/analyze.py --project . --json
```

Os logs dos hooks ficam em `.claude/` do projeto e estão no `.gitignore`.
