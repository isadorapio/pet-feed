# PetFeed
PUC Goiás — Sistemas Operacionais II

Isadora Pio Souza — 20262002800529
Gabriel Fonseca Custódio — 20241002802090

Simulador de alimentador automático em C para Linux. Execute apenas uma instância por pasta.

## Compilar e executar
No Linux ou WSL, abra o terminal na pasta do projeto:

```bash
# Apenas na primeira execucao, se config.txt ainda nao existir:
if [ ! -e config.txt ]; then cp config-exemplo.txt config.txt; fi
make
./petfeed
```

Caso necessário: `sudo apt install build-essential`.

## Configuração
A primeira linha de `config.txt` contém capacidade (g), estoque (g), limite de alerta (g), intervalo de consulta (segundos) e número de horários. Cada linha seguinte contém hora, minuto, gramas e identificador do último dia de atendimento (0 para novo horário). O programa atualiza o arquivo automaticamente. Para restaurar o exemplo, copie `config-exemplo.txt` para `config.txt` com o programa fechado.

## Testar
- Consulte o estado (1).
- Cadastre (2), altere (3) e remova (4) horários. Use o horário local atual ou o próximo minuto para observar a alimentação automática. Aguarde alguns segundos.
- Libere ração manualmente (5); tente liberar uma quantidade maior que o estoque (mas menor ou igual à capacidade).
- Reabasteça (6), consulte o histórico (7) e encerre (0).
- Digite uma opção inválida e verifique o log. O encerramento aguarda os eventos pendentes.

O arquivo `eventos-exemplo.log` é um resultado de teste real em Linux, com estoque inicial de 100 g e horário automático de 30 g no minuto corrente. Os horários do log seguem o relógio do ambiente de teste. O exemplo é preservado como evidência; o programa cria e atualiza um histórico separado em `eventos.log`.

Para executar a verificação automatizada no Linux ou WSL:

```bash
python3 verificacao-local/verificar.py
```

O script compila o projeto e testa estado, entradas inválidas, horários, liberação manual e automática, estoque, persistência e encerramento. As configurações de teste ficam em pastas temporárias. O resultado é salvo em `verificacao-local/resultado.txt`.

## Para que serve cada arquivo

| Arquivo | Função |
| --- | --- |
| `main.c` | Inicia o programa, lê e valida o menu, recebe os comandos e coordena o encerramento das threads. |
| `petfeed.c` | Implementa configuração, persistência, histórico, fila, monitor de horários e processamento dos eventos. |
| `petfeed.h` | Declara as estruturas `Horario` e `Evento`, os limites de 32 horários e 64 eventos, as funções e o estado compartilhado entre os dois arquivos C. |
| `Makefile` | Compila os arquivos C com GCC, suporte a threads e avisos de compilação. `make clean` remove o executável. |
| `config-exemplo.txt` | Modelo inicial de configuração, mantido no projeto para iniciar ou restaurar uma simulação. |
| `config.txt` | Estado local: capacidade, estoque, limite de alerta, intervalo e horários. É atualizado pelo programa e ignorado pelo Git. |
| `eventos-exemplo.log` | Evidência fixa da execução que veio no ZIP original. |
| `eventos.log` | Histórico da execução local, criado pelo programa e ignorado pelo Git. |
| `relatorio.pdf` | Relatório entregue com o projeto. |
| `verificacao-local/verificar.py` | Testes automatizados que podem ser executados novamente. |
| `.gitignore` | Impede que o executável, o estado local, os logs de execução e os resultados regeneráveis entrem em novos commits. |
| `README.md` | Instruções de uso, explicação dos arquivos, arquitetura e limitações. |

## Configuração de exemplo explicada

```text
1000 1000 200 1 2
8 0 30 0
19 0 40 0
```

A primeira linha significa: reservatório de 1000 g, estoque inicial de 1000 g, alerta a partir de 200 g ou menos, consulta dos horários a cada 1 segundo e 2 horários cadastrados. As linhas seguintes definem 30 g às 08:00 e 40 g às 19:00. O último número de cada horário guarda o dia da tentativa automática; 0 indica que ainda não houve atendimento registrado.

## O que colocar no commit

Mantenha código, `Makefile`, `.gitignore`, configuração de exemplo, documentação, relatório, evidência fixa e script de testes. O executável `petfeed`, `config.txt`, `config.tmp`, `eventos.log`, os resultados dos testes e caches ficam fora do commit. O `config.txt` local pode permanecer no computador para continuar a simulação; em uma cópia nova, crie-o a partir do exemplo antes de executar.

## Arquitetura
A thread principal atende o menu; o monitor verifica horários; o atuador consome eventos FIFO. Mutex protege estado, fila e acesso aos arquivos. A variável de condição bloqueia o atuador quando não há eventos e permite despertar no encerramento; o monitor usa espera temporizada.

O fluxo é: um comando manual ou um horário automático gera um evento; `enfileirar` o coloca na fila; `atuar` retira os eventos na ordem de chegada e verifica o estoque. Uma liberação aceita desconta a quantidade, enquanto reabastecer completa o reservatório até a capacidade. O resultado vai para o histórico e o estado atualizado é salvo.

O mutex permite que uma thread por vez acesse os dados protegidos. A espera na variável de condição libera esse mutex enquanto a thread dorme e o adquire novamente ao acordar. Assim, aguardar novos eventos não impede as outras threads de trabalhar. O monitor espera até a próxima consulta, sem ocupar continuamente o processador.

`carregar` valida a configuração inicial; `salvar` escreve em `config.tmp` e depois substitui `config.txt`; `registrar` acrescenta data, tipo e valor ao log. Ao sair, o programa interrompe o monitor, acorda as threads e aguarda o atuador terminar os eventos que já estavam na fila.

## Limitações
Simulação sem hardware. Não recupera refeições perdidas enquanto desligado. Uma tentativa automática sem estoque é registrada e não repetida naquele dia. A fila é volátil: uma interrupção abrupta pode perder eventos pendentes. Horários usam o relógio local. O estoque é atualizado ao processar o evento, não ao enfileirar. A persistência é voltada ao encerramento normal, não a falhas de energia.
