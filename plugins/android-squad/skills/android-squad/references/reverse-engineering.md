# Engenharia reversa

## Pré-condição
Base `own`, `lab` ou `client` registrada em `assumptions` (ver escopo no SKILL.md).

## Contrato
Entregar: identificação do artefato (SHA-256, package, versão, assinatura), achados com evidência
(`classe#método`, offset ou símbolo), superfície de risco, grau de certeza (`confirmado | provável | hipótese`).

## Preparação
- Trabalhar em cópia; extrair em diretório novo e vazio; nunca executar amostra no host.
- Dinâmica só em emulador ou aparelho de teste, sem contas pessoais.

## Estática
1. Triagem: `sha256sum`, `apksigner verify --print-certs`, `aapt2 dump badging`, `unzip -l`.
2. Manifesto: componentes exportados, permissões, deep links, `debuggable`, `allowBackup`, network security config.
3. DEX: `jadx` para leitura; smali (`apktool d`) quando o Java decompilado falhar ou para precisão.
4. Nativo: `llvm-readelf -d -s`, `strings -n 8`, Ghidra ou Rizin. Começar por `JNI_OnLoad`, `Java_*` e `RegisterNatives`.
5. Identificar framework antes de aprofundar: Flutter (`libapp.so`), React Native (`index.android.bundle`/Hermes),
   Unity (`libil2cpp.so` + `global-metadata.dat`). O DEX pode não conter a lógica.

Buscar por string, permissão ou API e seguir referências cruzadas. Não decompilar ou ler o app inteiro.

## Dinâmica
- `logcat`, `dumpsys package`, Perfetto; Frida para observar argumentos e retornos de métodos específicos.
- Proxy de tráfego só no ambiente do escopo.
- Um hook por hipótese; registrar versão do app, pois offsets mudam a cada build.

## Superfície de risco
Segredos embutidos, componente exportado sem permissão, `WebView` com `addJavascriptInterface`, `PendingIntent` mutável,
`ContentProvider` com travessia de caminho, cripto com IV fixo ou ECB, TLS com validação desligada, carga dinâmica de código.
Mascarar segredos no relatório (4 primeiros caracteres) e recomendar rotação.
