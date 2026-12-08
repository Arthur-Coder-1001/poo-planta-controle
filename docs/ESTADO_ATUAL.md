# Estado atual do desenvolvimento

Documento de retomada. Serve para qualquer sessão futura — este chat, um chat
novo, ou o Claude Code — saber onde o projeto está sem reconstruir o raciocínio.

**Atualizado em:** 2026-12-08 (revisão parte por parte com comentários para a defesa; 11 defeitos novos corrigidos — 5 a 15 em `DECISOES.md`)
**Base do professor:** commit `35b102b` de `rafaelrezo/poo-planta-controle`
**Fork de entrega:** `Arthur-Coder-1001/poo-planta-controle`

---

## Revisão de 08/12 (branch `projeto/04-entrega`)

O código foi revisado em 8 partes. Em cada parte: testes da dupla, uma sonda
com casos fora dos testes (comparados com o PDF, o contrato e os módulos),
comentários explicativos e, quando a sonda achou defeito, correção + teste
novo + linha em `DECISOES.md` (seção 7) e em `AI_LOG.md`. Um commit por parte.

| Parte | Módulos | Defeitos corrigidos (`DECISOES.md`) |
|---|---|---|
| 1 | `Medicao`, `relogio` | 5 |
| 2 | `arquivo`, `Json` | 6 (incluía *segfault*) |
| 3 | `Aquisicao`, telemetria | 7 |
| 4 | políticas (Strategy) | 8 |
| 5 | comando (Command), alarmes | 9 |
| 6 | `Controlador`, `main` | 10, 11 |
| 7 | `registro`, `repositorio` (Repository) | 12, 13, 14 |
| 8 | `app.py` (Streamlit) | 15 |
| 9 | revisão final: demonstração real com a tela no navegador | 16, 17 |

Arquivos do professor continuam intactos. Depois da Parte 9, no WSL com o venv
(`requirements-dev.txt`), `make test ETAPA=03` passou inteiro (8 executáveis C++,
60 testes Python, incluindo os de Streamlit) e `make cobertura ETAPA=03` também
(números na tabela "Cobertura medida" abaixo). Os mesmos passos da CI passaram
numa cópia limpa compilada com o g++ 13 (o da CI). Não conferido: Python 3.12.

## Como retomar

Leia nesta ordem antes de mexer em qualquer código:

1. `README.md` — cenário, contrato, padrões e **as alternativas descartadas**
2. `docs/GUIA_DEFESA.md` — as perguntas de arguição e os 6 exercícios de "mudar e prever"
3. `docs/MATRIZ_TESTES.md` — o que cada teste verifica e as lacunas justificadas
4. `AI_LOG.md` — o que foi aceito, rejeitado e por quê
5. Este arquivo — onde o desenvolvimento parou

**Regra de ouro:** nenhum arquivo do professor é modificado. São dele e ficam
intactos: `planta/`, `tools/`, `tests/test_*.py`, `exemplos/`, `Makefile`,
`.github/`, `docs/CONTRATO.md`, `docs/TESTES.md`, `GUIA_DOCENTE.md`.
Verificação: `git status --porcelain | grep -E '^( M|M )'` deve sair vazio.

---

## Progresso

### Etapa 01 — aquisição e telemetria (`projeto/01-aquisicao`)

| Módulo | Arquivos | Teste autoral | Estado |
|---|---|---|---|
| `Medicao` | `controlador/medicao.{hpp,cpp}` | `tests/cpp/autorais_medicao.cpp` | pronto |
| `arquivo` | `controlador/arquivo.{hpp,cpp}` | `tests/cpp/autorais_arquivo.cpp` | pronto |
| `Relogio` | `controlador/relogio.{hpp,cpp}` | `tests/cpp/autorais_relogio.cpp` | pronto |
| `Json` | `controlador/json.{hpp,cpp}` | `tests/cpp/autorais_json.cpp` | pronto |
| `Alarme` (tipo) | `controlador/alarme.hpp` | — (ver justificativa abaixo) | pronto |
| `Aquisicao` | `controlador/aquisicao.{hpp,cpp}` | `tests/cpp/autorais_aquisicao.cpp` | pronto |
| `telemetria` | `controlador/telemetria.{hpp,cpp}` | — (coberta pelo portão) | pronto (versão 01) |
| CLI | `controlador/main.cpp` | — | pronto (versão 01) |

Apoio de teste: `tests/cpp/verificar.hpp` e `tests/cpp/fixtura_aquisicao.hpp` (prontos).

**Por que `alarme.hpp` não tem teste próprio** (omissão justificada, como o
enunciado exige): é um tipo de dado puro — três campos de texto, nenhum método,
nenhuma invariante, nenhuma ramificação. Um teste para ele verificaria o
compilador, não o nosso código. Os campos são verificados onde têm
comportamento: em `autorais_alarmes.cpp` (etapa 02), que confere `codigo`,
`mensagem` e `severidade` produzidos pelas regras, e no portão da etapa, que
confere a lista `alarmes` publicada na telemetria.

**Portão:** `make test ETAPA=01` → **15 testes, PASSOU** (verificado em 2026-11-29
na máquina do aluno, `ETAPA_ATUAL=01`). Inclui os três testes de contrato do
docente: `test_aquisicao_preserva_origem_e_grandezas`,
`test_arquivo_ausente_sinaliza_falha` e
`test_entrada_invalida_nao_vira_telemetria_nova`.

**O que esta etapa entrega:** o controlador lê `dados/planta.json`, valida contra
o contrato e publica `dados/telemetria.json` preservando a origem campo a campo.
Ele ainda **não** decide atuação nem emite comando — isso é a etapa 02.

**`telemetria` e `main` nascem menores aqui e crescem na etapa 02.** Nesta etapa
a telemetria publica a origem mais `alarmes: []`, `idade_segundos` e
`limite_obsolescencia_segundos`; na etapa 02 ela ganha `atuacao_solicitada`,
`confirmacao` e `politica`. O `main` desta etapa faz leitura e publicação
diretamente; na etapa 02 ele passa a usar a classe `Controlador`. O diff entre
as duas versões é material de explicação da PR.

**Verificações manuais feitas no fechamento da etapa:** origem preservada campo
a campo contra o `planta.json` real; `planta.json` corrompido → saída 1, com a
telemetria anterior intacta byte a byte; unidade incompatível → saída 1; ciclo
válido seguinte → saída 0, recuperado sem reiniciar o processo.

### Etapa 02 — políticas e atuação (`projeto/02-controle`)

| Módulo | Arquivos | Teste autoral | Estado |
|---|---|---|---|
| `Politica` (interface) | `controlador/politica.hpp` | — (interface sem implementação) | pronto |
| `PoliticaHisterese` e `PoliticaProporcional` | `controlador/politicas.{hpp,cpp}` | `tests/cpp/autorais_politicas.cpp` | pronto |
| `AvaliadorAlarmes` | `controlador/alarmes.{hpp,cpp}` | `tests/cpp/autorais_alarmes.cpp` | pronto |
| `ComandoAtuacao`, `Confirmacao`, `EstadoControlador`, `EmissorComando` | `controlador/comando.{hpp,cpp}` | `tests/cpp/autorais_comando.cpp` | pronto |
| `Controlador` (orquestrador) | `controlador/controlador.{hpp,cpp}` | — (coberto pelo portão e pela integração) | pronto |
| `telemetria` **cresce** | `controlador/telemetria.{hpp,cpp}` | — | pronto |
| `main.cpp` **reescrito** | `controlador/main.cpp` | — | pronto |

A telemetria ganha `atuacao_solicitada`, `confirmacao` e `politica`; o `main`
passa a usar a classe `Controlador` em vez de orquestrar direto.

**Fronteiras de alarme declaradas** (requisito 7 exige fronteira explícita):

| Alarme | Regra | Severidade |
|---|---|---|
| `NIVEL_ALTO` | nível **>=** 90 % | alta |
| `TEMPERATURA_ALTA` | temperatura **>=** 80 C | alta |
| `AQUISICAO_OBSOLETA` | idade **>** 10 s | media |

A assimetria é deliberada: 90 % **é** um nível alto, então o limite faz parte da
condição; 10 s é o **limite do aceitável**, então exatamente 10 s ainda está
dentro. Os dois lados de cada fronteira têm caso de teste.

**Escada de confirmação verificada com a planta real** (sessão de 3 ciclos,
releitura do mesmo ciclo, e reinício de sessão):

```
ciclo  1 | ultimo_comando=0 | sem confirmacao  | emitiu id=1
ciclo  2 | ultimo_comando=1 | CONFIRMADO id=1  | emitiu id=2
ciclo  3 | ultimo_comando=2 | CONFIRMADO id=2  | emitiu id=3
ciclo  3 | (mesmo arquivo relido)              | NAO emitiu (ciclo ja tratado)
ciclo  3 | (relido de novo)                    | NAO emitiu (ciclo ja tratado)
-- planta reinicia, sessao nova --
ciclo  1 | ultimo_comando=0 | sem confirmacao  | emitiu id=1
ciclo  2 | ultimo_comando=1 | CONFIRMADO id=1  | emitiu id=2
```

**Verificado até agora:** as duas políticas decidem diferente para a mesma
entrada (requisito 3), com 30 verificações em `autorais_politicas.cpp`. A banda
morta da histerese foi demonstrada numa sequência: liga em 45 %, permanece
ligada em 46, 50 e 54, e só desliga em 55 — um chaveamento em vez de um por
ciclo.

**Portão:** `make test ETAPA=02` → **17 testes, PASSOU** (verificado em
2026-11-30 na máquina do aluno). Inclui os cinco testes de contrato do docente
desta etapa, entre eles `test_comando_aplicado_no_proximo_ciclo` e
`test_mesmo_ciclo_nao_gera_novo_comando`.

**Malha fechada demonstrada** (16 ciclos, política de histerese): o nível cai de
48,93 % até 44,64 %, a bomba é pedida a 100 %, a planta a aplica no ciclo
seguinte, o nível sobe até 56,56 %, a bomba é desligada, e o nível volta a cair
— **duas trocas de estado em 16 ciclos**. O atraso de um ciclo entre o pedido e
a atuação observada é a escada de confirmação visível.

**Contraprova da memória da política:** removendo a chamada a
`restaurarMemoria` no `Controlador`, o mesmo cenário produz **8 trocas** em 16
ciclos, com o nível preso entre 44,3 % e 46,7 % — a banda morta deixa de
existir. É a evidência de que persistir o estado da política não é detalhe.

### Etapa 03 — supervisório (`projeto/03-supervisor`)

| Módulo | Arquivos | Teste autoral | Estado |
|---|---|---|---|
| `RegistroAquisicao` (entidade) | `supervisor/registro.py` | `tests/autorais_registro.py` | pronto |
| `RepositorioHistorico` + memória + SQLite | `supervisor/repositorio.py` | `tests/autorais_repositorio.py` | pronto |
| Tela Streamlit | `supervisor/app.py` | `tests/autorais_integracao.py` | pronto |

**Requisito 9 verificado:** gravar o mesmo ciclo 10 vezes deixa **1 registro**
no banco (`salvar` devolve `True` na primeira e `False` nas outras nove). A
mesma chave com conteúdo diferente levanta `RegistroConflitante` e **não grava
nada** — repetição idêntica é a tela atualizando, repetição divergente é
defeito. O mesmo ciclo em outra sessão são dois registros, porque a chave é o
par. O `CHECK` do esquema recusa nível 150 com `IntegrityError`, e o histórico
sobrevive à reabertura do banco.

**Teste de contrato:** `verificar_contrato` roda as mesmas checagens contra
`RepositorioMemoria` e `RepositorioSQLite`. Uma implementação nova que passe por
ele pode substituir as outras.

**Ambiente virtual:** `python3 -m venv` **não funciona dentro da pasta montada**
do Windows — o `ensurepip` falha lá. Cada um cria o seu: o aluno no WSL com
`python3 -m venv .venv && .venv/bin/python -m pip install -r requirements-dev.txt`
(o `.venv/` está no `.gitignore`). Um venv guarda caminhos absolutos, então não
é compartilhável entre ambientes com montagens diferentes.

**Portão:** `make test ETAPA=03` → **54 testes, PASSOU** (verificado em
2026-12-02 na máquina do aluno). Exige ambiente virtual com Streamlit:
`make test ETAPA=03 PYTHON=.venv/bin/python`.

**Limitação de ambiente descoberta ao executar de verdade:** o SQLite **não
grava numa pasta do Windows montada no Linux** — falha com `disk I/O error`,
porque precisa de travamento de arquivo que a montagem não oferece. Arquivos
comuns (os JSON do contrato) gravam normalmente. Por isso o caminho do banco é
configurável por `POO_BANCO`, separado de `POO_DADOS`: a pasta de dados é o
contrato de integração entre os processos, o banco é implantação. Se o SQLite
falhar, a tela mostra erro com a instrução do conserto em vez de quebrar, e o
estado atual continua visível.

**Sistema completo demonstrado** (10 ciclos com a tela renderizando a cada um):
o histórico acumulou 1 registro por ciclo; reexecutar a tela 5 vezes sem ciclo
novo manteve 10 registros. A bomba ligou no ciclo 6 após o nível cair a 44,64 %.

**Prova de que o timestamp não serve como chave:** no histórico gravado, os
ciclos 1 e 2 têm o mesmo timestamp (`17:51:13Z`) e os ciclos 3, 4 e 5 têm o
mesmo (`17:51:14Z`). Ciclos distintos, segundo idêntico.

### Etapa 04 — entrega (`projeto/04-entrega`)

| Documento | Estado |
|---|---|
| `DECISOES.md` — decisões no formato problema → escolha → alternativa → evidência | pronto |
| `README.md` — cenário, execução, parâmetros, contrato, padrões, limitações | pronto |
| `docs/UML.md` — diagrama de classes e sequência | pronto |
| `docs/MATRIZ_TESTES.md` — caso por objeto + lacunas justificadas | pronto |
| `AI_LOG.md` — aceito, rejeitado, validação | pronto |
| `docs/GUIA_DEFESA.md` — material de estudo do aluno (não é entrega) | pronto |
| Seção 9 do README (divisão de trabalho) | preenchida em 08/12: desenvolvimento por Arthur Goulart, revisão por Arthur |
| Commits e PRs | o projeto entrou na `main` num commit só (`a47401d`); as branches 00 a 03 não existem, e a seção 9 do README explica isso. A revisão entra pela PR de `projeto/04-entrega` |

**Cobertura medida** (`make cobertura ETAPA=03`, WSL, 08/12, depois das Partes 1–8):

| | Linhas | Ramificações | Funções |
|---|---|---|---|
| C++ (`controlador/`) | 91,0 % (854/938) | 53,3 % (1041/1954) | 96,8 % (122/126) |
| Python (`supervisor/`, só código autoral) | 94,5 % (345/365) | 89,5 % (77/86) | — |

Por arquivo Python: `repositorio.py` 98 %, `registro.py` 93 %, `app.py` 90 %.
O total de 94 % que o `coverage` imprime inclui a planta do professor
(`simulador.py`, 95 %), que o enunciado proíbe usar como evidência. Os relatórios ficam em
`build/relatorios/cpp/index.html` e `build/relatorios/python/index.html`. As
ramificações C++ ficam baixas porque o gcov conta os caminhos de exceção que o
compilador gera (ver `docs/TESTES.md`, seção 5). A demonstração exige mostrar
esses relatórios.

Para rodar no WSL sem `sudo`: `python3 -m venv --without-pip` cria o venv, o
wheel do pip que vem com o Python do Windows (`Lib/ensurepip/_bundled`) instala
o pip, e depois `pip install -r requirements-dev.txt`.

---

## Decisões de projeto já tomadas

Todas estão justificadas no `README.md`. Resumo para não reabrir discussão:

| Decisão | Razão curta |
|---|---|
| Módulo JSON próprio em vez de `nlohmann/json` | contrato usa subconjunto pequeno; zero dependência; e o módulo preserva o **texto** do número, que é o que faz a telemetria devolver `63.25` exato |
| `Alarme` (tipo) separado de `AvaliadorAlarmes` (regras) | senão publicar dependeria de decidir, e a etapa 01 não compilaria sozinha |
| Recusa devolve `bool`, falha de aquisição **lança** | na atualização existe estado válido a preservar; na aquisição não existe leitura nenhuma, e devolver zero seria ambíguo |
| Três tipos de erro distintos | `ErroArquivo` (não leu), `ErroJson` (não é JSON), `FalhaAquisicao` (é JSON, fora do contrato) |
| Memória da política persistida em `controlador_estado.json` | com `--uma-vez` o processo morre a cada ciclo e a banda morta deixaria de existir |
| Chave primária composta `(sessao, ciclo)` | `timestamp` não serve: ciclos rápidos compartilham o mesmo segundo |
| Observer **não** usado | destino único e estável, e Observer não atravessa fronteira de processo |

## Defeitos encontrados e corrigidos durante o desenvolvimento

Material de defesa. Os três apareceram ao **tentar quebrar** o próprio código:

1. **Limites de alarme padrão não eram testados.** Mudar o limite documentado
   no README de 90 % não quebrava nenhum teste. Hoje há caso que fixa os padrões.
2. **A histerese não funcionava entre processos.** Com `--uma-vez` a memória da
   política morria com o processo, e o atuador chaveava a cada ciclo — o oposto
   do que uma banda morta promete. O teste de unidade passava; só o de
   integração, com o executável real, revelou.
3. **`lerTexto` aceitava um diretório.** Devolvia conteúdo vazio, e o erro
   aparecia depois como "JSON inválido", apontando para o lugar errado.

## O que ainda depende do aluno

1. **PR de `projeto/04-entrega` para a `main` do próprio fork**, com o link da
   CI (o Actions foi ativado no fork em 08/12) e a revisão do colega na PR.
2. ~~Seção 9 do README~~ — preenchida em 08/12.
3. **Tabela final do `AI_LOG.md`** — sessões de IA seguintes.
4. **Estudar pelo `docs/GUIA_DEFESA.md`** e fazer os 6 exercícios.
