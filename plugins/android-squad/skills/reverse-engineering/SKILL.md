---
name: reverse-engineering
description: Executa análise estática e dinâmica autorizada de artefatos Android.
---

- **when_to_activate:** Inspeção de APK/DEX/ELF/SO/JNI, símbolos, hooks, ofuscação ou superfície de ataque.
- **skip_if:** Código-fonte completo disponível sem necessidade de inspeção de binário/bytecode.
- **inputs_required:** Escopo autorizado (`[ESCOPO_RE_EX]`), hash/ID do artefato, ferramentas `[TOOLING_RE]`.
- **non_negotiable_rules:**
  - Registrar evidência exata (offset, símbolo, seção ELF, chamada JNI) sem extrapolar hipóteses como fato.
  - Separar achados verificados de suposições de runtime.
  - Restringir saída ao recorte necessário para diagnóstico ou patch.
- **forbidden_actions:** Aplicar patches diretos fora do escopo autorizado ou despejar dumps inteiros.
- **output_contract:** `re_finding_id`, tabela de símbolos/offsets/riscos e `handoff` para `recompilation-android` ou `process-auditor`.
