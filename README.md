# Twilight Library

> **Rumo novo:** o port nativo de Black 2/White 2 está sendo construído sobre o [Eidos](https://github.com/Project-Holon/eidos), importado em `eidos/`. Veja [docs/port-bw2.md](docs/port-bw2.md) e a análise em [docs/analise-eidos.md](docs/analise-eidos.md). O launcher abaixo continua no repositório até o port substituí-lo.

Protótipo de launcher Android inspirado na arquitetura do Eidos, com biblioteca local para Black 2 e White 2. Cada edição mantém sua própria referência ao arquivo selecionado. Nenhum arquivo de jogo é distribuído com o launcher.

Esta versão identifica as duas revisões USA/Europe de referência listadas pelo [pokebw2](https://github.com/fuddlesworth/pokebw2). A seleção usa o seletor de documentos do Android. O app lê o arquivo localmente e mantém o acesso concedido pelo usuário. Remover uma edição da biblioteca preserva o arquivo original.

Ao importar uma ROM compatível, o launcher verifica pelo JNI se o leitor C++ consegue acessar o cabeçalho, os limites das imagens ARM9 e ARM7 e o primeiro arquivo interno da ROM. O leitor expõe leitura por ID NitroFS, com limites por entrada da tabela FAT. O arquivo original permanece em modo de leitura. Se o provedor não permitir acesso por posição, tente selecionar uma cópia local.

A execução dos jogos depende de uma integração futura com um motor nativo compatível. O leitor nativo verifica o acesso ao arquivo, sem iniciar o jogo.

## Compilar

Abra a raiz no Android Studio com Android SDK 35, NDK 27.0.12077973, CMake 3.22.1 e JDK 17 ou superior. Com Gradle 8.11.1 e o SDK configurados, execute `gradle :app:assembleDebug`. O APK de depuração será gerado em `app/build/outputs/apk/debug/app-debug.apk`.

## Verificar a identificação sem o SDK Android

Com JDK 17 ou superior, compile e execute os testes locais:

```sh
mkdir -p build/rom-check
javac -d build/rom-check app/src/main/java/dev/twilight/library/Edition.java app/src/main/java/dev/twilight/library/RomFile.java tests/RomCheck.java
java -ea -cp build/rom-check dev.twilight.library.RomCheck
```
