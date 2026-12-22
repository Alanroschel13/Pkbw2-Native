# Metodologia de economia de tokens e eficiência

Como o trabalho do port do Black 2 / White 2 é conduzido para gastar menos tokens sem perder qualidade.
O usuário aprovou o plano de redução (itens 1 a 3). Os demais itens são hábitos adotados durante o trabalho.

## 1. Comandos agrupados

Compilar, rodar e checar vão num único script, em vez de várias chamadas pequenas. Um mesmo comando pode, por exemplo:

- recompilar o módulo wasm32 (`cmw2`) e o host (`cmh2`);
- rodar N frames;
- filtrar o log;
- gerar a captura da tela.

## 2. PRs maiores

Um PR junta etapas relacionadas, com um ciclo só de CI, auditoria e merge. Exemplo: o PR #29 levou o White 2 da tela
de copyright até a tela de título e cobriu som, celular, botões na tela e o APK no CI.

## 3. Auditor só no que é arriscado

O auditor independente (`android-auditor`) roda em mudanças de risco:

- código nativo;
- geradores compartilhados com o BW1 (gamecut, bootlink, ovlink, closure);
- heap e memória;
- build do Android;
- mudanças de tamanho L.

Correções pequenas de CI, de configuração ou de documentação recebem revisão inline. Os avisos do auditor que são
defeitos de verdade são corrigidos no mesmo PR, sem uma segunda auditoria completa.

## 4. Esperas em segundo plano

Compilações longas (cerca de 10 minutos), execuções longas do jogo e o CI rodam em background e avisam quando terminam.
Não há consulta repetida. Os eventos do PR (CI e revisões) chegam por assinatura, e um check-in agendado serve de
rede de segurança.

## 5. Leitura só do necessário

- Procurar com `grep` antes de abrir arquivos e ler só os trechos que importam.
- Nos logs do CI, filtrar as linhas de erro (`What went wrong`, `error:`, `##[error]`), nunca o log inteiro.
- Não reler um arquivo que acabou de ser editado.

## 6. Diagnóstico direto

Quando o jogo trava ou cai, o primeiro passo é tirar amostras da pilha com o `gdb` (`thread 1`, `bt`) e localizar o
endereço da queda (`addr2line`, `nm`). Isso substitui encher o código de prints e recompilar várias vezes. Exemplos:

- o som preso em `SND_WaitForCommandProc`;
- a queda em `g3d_light_normal`.

Quando um print temporário é inevitável, ele é desfeito antes do commit.

## 7. Testes pequenos em C

Peças isoladas são testadas num programa nativo que compila em segundos, sem rodar o jogo:

- os botões na tela: `tests/test_bw2_pad.py`;
- o cálculo da luz 3D, com UBSan: `tests/test_g3d_light.py`.

A execução completa do jogo fica para confirmar o resultado.

## 8. Respostas curtas

- Sem repetir código, diff ou diagnóstico já enviados.
- Relatórios ao usuário em português, com o resultado e o próximo passo.

## O que ainda custa mais

- Cada compilação completa do White 2 e do host leva cerca de 10 minutos.
- Cada execução longa do jogo leva de 3 a 5 minutos (1200 a 3000 frames).
- O job `bw2-apk` do CI leva cerca de 30 minutos.

Por isso a correção é pensada antes de recompilar, e o jogo só roda para confirmar.
