# Back-end e integração de API

## Contrato
Entregar: tabela `método | rota | request | response | erros`, política de auth/cache/retry, diff.

## API
- Separar DTO de modelo de domínio; mapear na camada de dados. Campo novo ausente não pode quebrar o app antigo.
- Erro com corpo estável (`code`, `message`, `requestId`); o app decide por `code`, nunca por texto.
- Paginação por cursor em listas que mudam.

## Auth
- Token de acesso curto + refresh com rotação. Renovar uma única vez sob concorrência (`Mutex` ou `Authenticator`).
- O servidor autoriza cada recurso pelo usuário da sessão; nunca confiar em `userId` vindo do app.
- Segredo no APK é público: nenhuma chave privilegiada em código, `BuildConfig`, recursos ou `.so`.
- Guardar token cifrado com chave do Android Keystore. `EncryptedSharedPreferences` está obsoleta: não usar em código novo.
- OAuth em app: Authorization Code com PKCE, via navegador ou Credential Manager.

## Resiliência
- Timeouts explícitos de conexão e leitura.
- Retry só para falha de rede, 408, 429 e 5xx; backoff exponencial com jitter, limite e `Retry-After`.
- POST com efeito só é repetido com chave de idempotência, gerada antes da primeira tentativa e persistida.
- Offline-first: Room como fonte da verdade; fila de escrita com WorkManager.
- Cache HTTP com `ETag`/`Cache-Control` antes de cache manual.

## Rede
- HTTPS em tudo; `cleartextTrafficPermitted` só em debug.
- Log de rede sem `Authorization`, cookies ou dados pessoais, e desligado em release.
- Certificate pinning só com pin reserva e plano de rotação.
