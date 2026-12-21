---
name: recompilation-android
description: Orquestra patching, rebuild, assinatura, empacotamento e validação de integridade Android.
---

- **when_to_activate:** Rebuild de APK/AAB, aplicação de patches em smali/recursos/nativos, alinhamento e assinatura.
- **skip_if:** Mudanças compiláveis via pipeline padrão de projeto sem artefato recompilado.
- **inputs_required:** `re_finding_id` ou `diff` de patch, `[MIN_SDK]`, perfil de assinatura/ambiente.
- **non_negotiable_rules:**
  - Manter patches atômicos e reversíveis com checksum/hash antes e depois.
  - Validar manifesto, recursos, ABI (`[ABI_LIST]`), assinatura e smoke test de boot.
  - Reportar falhas de build com causa raiz e linha/comando exato.
- **forbidden_actions:** Alterar lógica de negócio não aprovada ou mascarar erros de verificação de assinatura.
- **output_contract:** `build_artifact_id`, status de integridade/hash e `handoff` para `process-auditor`.
