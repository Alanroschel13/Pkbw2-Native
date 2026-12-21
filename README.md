# Twilight Library

Protótipo de launcher Android inspirado na arquitetura do Eidos, com biblioteca local para Black 2 e White 2. Cada edição mantém sua própria referência ao arquivo selecionado. Nenhum arquivo de jogo é distribuído com o launcher.

Esta versão identifica as duas revisões USA/Europe de referência listadas pelo [pokebw2](https://github.com/fuddlesworth/pokebw2). A seleção usa o seletor de documentos do Android. O app lê o arquivo localmente e mantém o acesso concedido pelo usuário. Remover uma edição da biblioteca preserva o arquivo original.

A execução dos jogos depende de uma integração futura com um motor nativo compatível. O launcher atual cobre a biblioteca e a identificação dos arquivos.

## Compilar

Abra a raiz no Android Studio com Android SDK 35 e JDK 17 ou superior. Com Gradle 8.11.1 e o SDK configurados, execute `gradle :app:assembleDebug`. O APK de depuração será gerado em `app/build/outputs/apk/debug/app-debug.apk`.

## Verificar a identificação sem o SDK Android

Com JDK 17 ou superior, compile e execute os testes locais:

```sh
mkdir -p build/rom-check
javac -d build/rom-check app/src/main/java/dev/twilight/library/Edition.java app/src/main/java/dev/twilight/library/RomFile.java tests/RomCheck.java
java -ea -cp build/rom-check dev.twilight.library.RomCheck
```
