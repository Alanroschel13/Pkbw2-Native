---
name: cost-guard
description: AI usage cost analysis — analyzes session patterns, recommends model/effort per task type, estimates token usage. Use when the user asks about Claude Code cost, token usage, rate limits, compactions, or which model/effort to use ("quanto estou gastando", "reduzir custo", "cost guard").
allowed-tools: Read, Grep, Glob, Bash
effort: low
---

# Vibing Cost Guard

Analisar o uso do Claude Code e recomendar ajustes que reduzam custo sem perder qualidade. Responder no idioma do
usuário. Só ler: esta skill não altera configurações; quem decide aplicar uma recomendação é o usuário.

## 1. Medir (sempre primeiro)

Rodar o medidor da skill na raiz do projeto. Ele lê os transcripts do Claude Code
(`~/.claude/projects/<projeto>/*.jsonl`) e os logs dos hooks:

```sh
python3 "${CLAUDE_PLUGIN_ROOT}/skills/cost-guard/scripts/analyze.py" --project . --days 30
python3 "${CLAUDE_PLUGIN_ROOT}/skills/cost-guard/scripts/analyze.py" --project . --json   # para cálculos
```

Se `CLAUDE_PLUGIN_ROOT` não estiver definido, procurar o script com Glob (`**/cost-guard/scripts/analyze.py`).
Opções: `--days 0` para todo o histórico; `--transcripts DIR` para outra pasta de transcripts.

O medidor entrega:

- sessões, horas ativas, turnos da API e prompts do usuário;
- tokens de entrada sem cache, de escrita e de leitura de cache, de saída e de raciocínio;
- modelos usados e ferramentas mais chamadas;
- compactações: quantidade, gatilho e média de tokens antes e depois;
- contexto inicial: CLAUDE.md/AGENTS.md, `.claude/rules/`, servidores MCP do projeto, skills (descrição carregada sempre
  e corpo só quando usada);
- logs dos hooks.

Usar só números medidos. O que for estimado deve ser marcado como estimativa. Não inventar preços: se o usuário quiser
o valor em dinheiro, pedir a tabela de preços que ele usa ou apontar a página oficial de preços.

## 2. Logs dos hooks

O plugin instala dois hooks (`hooks/hooks.json`), que gravam no projeto:

- `.claude/session-log.md` (SessionEnd): uma linha por sessão com motivo do fim, turnos e tokens;
- `.claude/compaction-logs/AAAA-MM-DD.md` (PreCompact): uma linha por compactação com o gatilho (`auto`/`manual`).

Se não existirem, o plugin foi instalado há pouco: usar os transcripts. Sugerir adicionar os dois caminhos ao
`.gitignore` do projeto.

## 3. Ler os padrões

- **Frequência:** sessões por semana = sessões / (janela em dias / 7).
- **Tipos de tarefa:** inferir das ferramentas (muito `Edit`/`Write` = feature/refactor; `Bash` com testes = bug fix;
  só `Read`/`Grep` = review) e dos títulos e prompts, se o usuário permitir ler.
- **Cache:** leitura de cache acima de ~90% da entrada é saudável. Escrita de cache alta e frequente indica contexto
  mudando muito (arquivos grandes relidos, sessões curtas recomeçadas).
- **Compactação:** mais de ~1 por sessão, ou `preTokens` perto do limite, indica sessões longas demais ou leituras
  grandes (logs, arquivos inteiros, saídas de comando sem filtro).
- **Saída e raciocínio:** raciocínio alto em tarefas mecânicas indica esforço acima do necessário.

## 4. Recomendar modelo e esforço

Ponto de partida, ajustado ao que foi medido:

| Tipo de tarefa      | Modelo | Esforço | Motivo                                   |
| ------------------- | ------ | ------- | ---------------------------------------- |
| Code review         | Sonnet | medium  | Reconhecimento de padrões basta          |
| Bug fix             | Opus   | high    | Exige raciocínio profundo                |
| Refactor simples    | Sonnet | low     | Mudança mecânica                         |
| Revisão de segurança | Opus  | high    | Crítico, exige cuidado                   |
| Geração de testes   | Sonnet | medium  | Segue modelos                            |
| Documentação        | Haiku  | low     | Geração de texto simples                 |

Usar os nomes de modelo atuais que o usuário tem disponíveis. Não prometer economia exata: dar a faixa e a base do
cálculo (por exemplo, "parte X dos turnos foi de tarefas mecânicas").

## 5. Otimizar o contexto

Verificar e quantificar, em tokens estimados (caracteres / 4):

- tamanho do CLAUDE.md/AGENTS.md e das regras: o que é longo demais ou poderia virar skill carregada sob demanda;
- quantidade de servidores MCP e se as ferramentas são carregadas sob demanda (deferred);
- skills com descrição longa (a descrição entra em toda sessão);
- hábitos que inflam o contexto, vistos nas ferramentas: ler arquivos inteiros em vez de trechos, saídas de comando
  sem `tail`/`grep`, polling repetido.

## 6. Estimar

- **Custo de partida:** contexto inicial medido, mais o prompt de sistema e as ferramentas (não medidos aqui:
  declarar como desconhecidos ou estimados).
- **Custo médio por tarefa:** tokens por sessão, ou por prompt do usuário, medidos.
- **Projeção mensal:** tokens por semana × 4,3, separando leitura de cache (mais barata) da entrada sem cache e da
  saída.

## Formato da saída

```
Cost Guard Report
=================

Usage Patterns:
  Sessions/week:       [medido]
  Avg session length:  [medido]
  Compactions/session: [medido]
  Cache read share:    [medido]

Model Recommendations:
  [tipo de tarefa] → [modelo] / [esforço] — [economia estimada e base]

Context Optimization:
  Startup tokens: [atual] → [otimizado]
  [oportunidades]

Monthly Estimate:
  Current:   ~[tokens] tokens (entrada / cache / saída)
  Optimized: ~[tokens] tokens
  Savings:   ~[percentual]%

Top 3 Cost Reduction Actions:
  1. [ação] — [economia estimada]
  2. [ação] — [economia estimada]
  3. [ação] — [economia estimada]
```

Depois do relatório, uma linha dizendo o que foi medido e o que foi estimado.
