# Recompilação e empacotamento

## Pré-condição
Base registrada e cobrindo **modificação**. Se houver código-fonte, recompilar pelo Gradle; patch em smali é o último recurso.

## Contrato
Entregar: patch mínimo, SHA-256 antes/depois, esquema de assinatura, resultado da validação e da regressão.

## Fluxo
Guardar o original intacto. Validar primeiro o ciclo sem patch, para separar falha de ferramenta de falha do patch.

```bash
apktool d original.apk -o work          # -r se os recursos não mudam
# aplicar patch mínimo
apktool b work -o unsigned.apk
zipalign -P 16 -f 4 unsigned.apk aligned.apk     # build-tools 35+; antes: zipalign -p -f 4
apksigner sign --ks lab.keystore --out signed.apk aligned.apk
apksigner verify --verbose --print-certs signed.apk
zipalign -c -P 16 4 signed.apk
```

- `zipalign` sempre **antes** de `apksigner`; qualquer alteração depois invalida a assinatura v2+.
- `jarsigner` só gera v1; com target 30+ é exigida v2 ou superior.
- `resources.arsc` sem compressão e alinhado em 4 bytes (target 30+).
- `.so` sem compressão se `extractNativeLibs="false"`.
- App dividido (split APKs): assinar todos com a mesma chave e usar `adb install-multiple`.
- Smali: ao usar registrador extra, ajustar `.locals`/`.registers`; conferir pares `long`/`double`.

## Chaves
- Usar chave de laboratório; a de produção nunca entra no fluxo, no repositório ou na conversa.
- Senha por prompt ou `--ks-pass env:VAR`, nunca literal no comando.
- Assinatura diferente impede atualizar sobre o original: exige desinstalar, o que apaga os dados. Avisar antes.
- Login Google, App Links, Maps e Play Integrity podem falhar com a nova assinatura: efeito esperado.
  Em app próprio ou de cliente, registrar o certificado de teste no console; não burlar a verificação.

## Regressão
Instalar, abrir a frio, percorrer o fluxo alterado e um não alterado, conferir `logcat` por
`VerifyError`, `UnsatisfiedLinkError` e `Resources$NotFoundException`. Comparar a lista de arquivos dos dois APKs:
só o esperado pode mudar.
