# Android Squad

Orquestrador de engenharia Android com economia de tokens.

| Parte | Função |
|---|---|
| Skill `android-squad` | Supervisor: triagem, especialistas sob demanda, consolidação |
| 8 especialistas | UX, UI, front-end, back-end, banco, engenharia reversa, recompilação, programação |
| Agente `android-auditor` | Revisão independente em mudanças grandes ou de risco |

## Uso
Peça normalmente ("corrige esse crash", "audita meu app", "analisa esse APK") ou chame a skill `android-squad`.

## Comportamento
- A stack é detectada no projeto; sem projeto, assume Kotlin, Compose, Room, Ktor/Retrofit, Android 14-16, ARM64.
- A saída é um relatório YAML seguido dos diffs mínimos.
- Mudanças pequenas são auditadas no mesmo contexto; as de risco vão para o auditor separado.
- Engenharia reversa e recompilação: apps próprios, laboratório/CTF/estudo e clientes com autorização.

## Ferramentas opcionais
Android SDK e Gradle para compilar e testar; jadx, apktool, Ghidra ou Rizin, Frida e build-tools 35+ para engenharia reversa.
