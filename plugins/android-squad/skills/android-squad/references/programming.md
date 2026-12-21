# Programação

## Contrato
Entregar: diff atômico, testes do comportamento alterado, comando de verificação com resultado.

## Implementação
- Menor mudança que resolve a causa. Sem refatoração oportunista nem reformatação.
- Seguir estilo, nomes e bibliotecas do projeto. Dependência nova só se necessária, via version catalog.
- Erros esperados como tipo (`sealed interface`); exceções para o inesperado. Sem `!!` sem invariante evidente.
- Correção de bug: reproduzir (teste que falha ou stack trace localizado), corrigir, confirmar.

## Testes
- Unitário (JVM) para regra e ViewModel: `runTest`, `Dispatchers.setMain`, fakes em vez de mocks quando possível.
- Instrumentado para migração, Compose crítico e integração com o sistema.
- O teste deve falhar sem a mudança. Não testar o mock.

## Verificação, do mais barato ao mais caro
`./gradlew :modulo:compileDebugKotlin` → `:modulo:testDebugUnitTest` → `:modulo:lintDebug` →
`:app:assembleRelease` (quando R8, recursos ou nativo mudarem) → `connectedDebugAndroidTest`.
Com flavors, ajustar o nome da variante.

## Nativo (NDK/C++)
- `arm64-v8a` obrigatório; alinhar a páginas de 16 KB (padrão no NDK r28+; antes, `-Wl,-z,max-page-size=16384`).
  Vale também para `.so` de terceiros.
- Conferir: `llvm-readelf -lW lib.so` mostra `LOAD` com alinhamento `0x4000` ou maior.
- JNI: checar exceção pendente, liberar referências locais em laço, `JNIEnv*` nunca cruza threads.
- Validar tamanho e limites de todo buffer recebido do Java. Rodar HWASan em debug.
