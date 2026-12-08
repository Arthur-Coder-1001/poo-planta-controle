# Registro de uso de IA

Exigência do enunciado: data, ferramenta, pedido, o que foi aceito ou
rejeitado, justificativa técnica e como foi validado.

São duas sessões: o desenvolvimento (26/11), feito por Arthur Goulart, e a
revisão (08/12), feita por Arthur, registrada uma linha por parte na tabela do
fim. Os dois integrantes respondem por todo o código entregue, inclusive o
gerado por IA: delegar a geração não transfere a responsabilidade técnica.

---

## 2026-11-26 — Claude (Anthropic)

**Pedido:** implementar o controlador em C++ e o supervisório em Streamlit
sobre a base fornecida, cumprindo o contrato de `docs/CONTRATO.md` e os
requisitos do enunciado, com testes autorais em C++ e Python.

**Aceito:**

| Item | Justificativa técnica |
|---|---|
| Módulo JSON próprio (`controlador/json.{hpp,cpp}`) em vez de `nlohmann/json` | o contrato usa um subconjunto pequeno; zero dependência externa; e o módulo guarda o lexema original do número, o que garante que a telemetria preserve `63.25` exatamente |
| `Politica` como interface com duas implementações | é a variação de política exigida, e as duas têm estrutura de cálculo diferente (uma com estado, uma sem) |
| `ComandoAtuacao` + `EmissorComando` + `controlador_estado.json` | sem identidade de comando não há como reconhecer confirmação; sem estado persistido, rodar com `--uma-vez` emitiria um id novo a cada releitura do mesmo ciclo |
| `RepositorioHistorico` com duas implementações e `verificar_contrato` | permite testar a regra de histórico sem abrir o Streamlit, e o mesmo teste valida as duas implementações |
| Chave primária composta `(sessao, ciclo)` com `ON CONFLICT DO NOTHING` | o Streamlit reexecuta o script a cada interação; a proteção contra duplicata precisa ficar no banco |
| Distinção entre recusa (`bool`) e falha (exceção) | devolver zero numa falha de aquisição seria ambíguo, porque zero é um nível válido |
| Tradução de `ErroJson` para `FalhaAquisicao` dentro de `Aquisicao::validar` | campo ausente é violação de contrato, não erro de sintaxe; o diagnóstico precisa dizer qual das três causas ocorreu |
| `EmissorComando::emitir` devolve `ComandoAtuacao` em vez de uma struct moldada para a saída, e `Confirmacao` passou de `telemetria.hpp` para `comando.hpp` | segunda ocorrência do mesmo defeito de modularidade: `comando.hpp` incluía `telemetria.hpp` apenas para usar um struct, invertendo a direção da dependência — a camada de comando passava a depender da camada de publicação. Com a correção, `telemetria` depende de `comando`, e não o contrário; o emissor devolve o objeto de domínio que ele já tinha construído, e um struct intermediário deixou de existir |
| Separar `alarme.hpp` (o tipo) de `alarmes.hpp` (as regras) | defeito de modularidade encontrado ao tentar compilar a etapa 01 isolada: a telemetria incluía o módulo de regras só para ter o tipo `Alarme`, então publicar dependia de decidir e a etapa 01 não compilava sem um módulo da etapa 02 |
| `POO_BANCO` separado de `POO_DADOS`, e tratamento do erro de abertura na tela | a pasta de dados é o contrato de integração entre os três processos; o banco é implantação. Separá-los virou necessidade quando descobrimos que o SQLite não grava em pasta montada do Windows |
| Testes autorais próprios para `arquivo` e `relogio` | eram as duas maiores lacunas de cobertura, e o teste do `arquivo` encontrou o defeito do diretório aceito como arquivo |
| Persistir a memória da política em `controlador_estado.json` | defeito encontrado rodando o sistema: com `--uma-vez` o processo morre a cada ciclo e a histerese perdia a banda morta, chaveando o atuador todo ciclo. A memória é exposta como `map<string,double>` para a política não conhecer JSON |

**Rejeitado:**

| Item | Por que foi rejeitado |
|---|---|
| Padrão Observer para os alarmes | há um único destino estável (a telemetria) e a notificação do Observer não atravessa fronteira de processo; seria estrutura sem problema a resolver |
| Vendorizar `nlohmann/json` em `controlador/vendor/` | acrescentaria ~25 mil linhas de terceiros ao repositório e risco de incompatibilidade com `-Werror -pedantic` em outra versão de compilador |
| Hierarquia de classes de sensores | o enunciado diz explicitamente que não são exigidas hierarquias artificiais; `Medicao` com faixa configurável resolve |
| ORM para a persistência | uma tabela só; o próprio material do curso diz que o projeto não precisa de ORM |
| Chave estrangeira na tabela de histórico | não existe segunda entidade persistente; seria desenho sem uso |
| `timestamp` como chave de deduplicação | ciclos rápidos compartilham o mesmo segundo |

**Como foi validado:**

1. `make test ETAPA=00`, `01`, `02` e `03` — 49 testes passando, incluindo os
   testes de contrato fornecidos pelo docente, que não foram alterados.
2. `make cobertura ETAPA=03` — relatórios gerados e lidos arquivo por arquivo;
   as lacunas estão justificadas em `docs/MATRIZ_TESTES.md`.
3. Teste de ponta a ponta com o executável real (`tests/autorais_integracao.py`):
   planta → controlador → telemetria → entidade → SQLite → tela.
4. Verificação manual do round-trip numérico: `dados/telemetria.json` comparado
   campo a campo com `dados/planta.json`.
5. Falha provocada de propósito: `planta.json` corrompido deve dar código de
   saída diferente de zero e **não** sobrescrever a telemetria anterior.
6. Um teste foi quebrado de propósito e restaurado, para confirmar que a suíte
   realmente falha quando o resultado muda.
7. Dois defeitos foram encontrados **durante** essa validação e corrigidos:
   (a) os limites padrão de alarme documentados no README não eram verificados
   por teste nenhum — mudá-los não quebrava nada; (b) a memória da
   `PoliticaHisterese` não sobrevivia ao fim do processo em modo `--uma-vez`,
   e a banda morta deixava de existir na prática. Os dois agora têm caso de
   teste que falha se o comportamento regredir.
8. Um terceiro defeito foi encontrado ao verificar que **cada etapa compila e
   passa sozinha**: `telemetria.hpp` incluía `alarmes.hpp` apenas para usar o
   tipo `Alarme`, o que fazia a camada de publicação depender da camada de
   regras e impedia a etapa 01 de compilar sem um módulo da etapa 02. O tipo
   foi movido para `controlador/alarme.hpp`. Os três portões
   (`ETAPA=01`, `02`, `03`) foram verificados em clones limpos, em sequência:
   15, 17 e 51 testes.

9. Um quarto defeito apareceu ao executar a tela no caminho real, e nenhum teste
   o pegaria: o **SQLite falha em pasta do Windows montada no Linux**
   (`disk I/O error`, por falta de travamento de arquivo), enquanto os JSON do
   contrato gravam normalmente. Os testes de SQLite usam diretório temporário,
   que fica no sistema de arquivos nativo. Correções: `POO_BANCO` separado de
   `POO_DADOS`, e a tela passou a mostrar o erro com a instrução do conserto em
   vez de quebrar — com três testes autorais novos para isso.

**Arquivos de terceiros não modificados:** `planta/`, `tools/`, `tests/test_*.py`,
`exemplos/`, `Makefile`, `.github/`, `docs/CONTRATO.md`, `docs/TESTES.md`.
O `README.md` original foi movido para `docs/README_DA_BASE.md`.

---

## 2026-12-08 — Claude Code (revisão, uma linha por parte)

| Data | Ferramenta | Pedido | Aceito / rejeitado | Validação | Commit |
|---|---|---|---|---|---|
| 2026-12-08 | Claude Code (Opus 5.5) | revisar parte por parte, comentar o código para a defesa e testar casos fora dos testes existentes — Parte 1 (`Medicao`, `relogio`) | aceito: comentários explicativos (sem mudar o código) e a correção de `interpretarInstanteUtc` com verificação de ida e volta | `make test` no WSL; sonda com `2026-02-31`, `2026-1-1T0:0:0Z`, espaço e lixo após `Z` antes (aceitos) e depois (recusados); código sem comentários conferido idêntico ao anterior | Parte 1 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 2 (`arquivo`, `Json`): comentar e testar entradas inválidas | aceito: comentários; correção do analisador (profundidade máxima, zero à esquerda, controle cru, chave repetida, estouro de inteiro) | sonda antes (5 entradas inválidas aceitas, controlador com *segfault*) e depois (todas recusadas, controlador sai com código 1); `make test` no WSL | Parte 2 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 3 (`Aquisicao`, telemetria): comentar e testar documentos válidos na forma, mas fora do significado do contrato | aceito: comentários; recusa de `status` diferente de `operando`, de tipo/tag repetidos e de `motivo_seguro` fora da lista | sonda antes (5 documentos aceitos indevidamente) e depois (todos recusados, 0 problemas); planta real + controlador por 5 ciclos sem erro; `make test` no WSL | Parte 3 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 4 (políticas, Strategy): comentar e testar em malha fechada com a dinâmica da planta | aceito: comentários (com o comportamento medido: histerese 45–55 %, proporcional estabiliza em 43,3 % e 23,9 °C) e a validação de parâmetros finitos nos construtores | simulação de 200 ciclos com processo contínuo e com processo novo por ciclo (resultados idênticos); sonda com NaN/infinito antes (aceitos) e depois (recusados); `make test` no WSL | Parte 4 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 5 (comando e alarmes): comentar e testar ids, idempotência, reinício, memória perdida e fronteiras de alarme | aceito: comentários; verificação de limite antes de calcular o próximo id | sonda com `-fsanitize=undefined` antes (estouro acusado) e depois (sem aviso); controlador real com `ultimo_comando` máximo sai com código 1 sem publicar; `make test` no WSL | Parte 5 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 6 (`Controlador`, `main`): comentar e testar o ciclo completo com a planta real e a linha de comando | aceito: comentários; confirmação estável na releitura (`id_aguardado`) e leitura estrita dos números da CLI | planta real + controlador relendo o mesmo ciclo antes (confirmação sumia) e depois (mantida); 8 argumentos inválidos antes (aceitos) e depois (código 2); `make test` no WSL | Parte 6 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 7 (`registro`, `repositorio`): comentar e testar a revalidação da telemetria e o Repository | aceito: comentários; leitura robusta de `telemetria.json`, validação de significado igual à do controlador, ordem de `sessoes()` e `limite=0` | sonda Python antes (9 problemas) e depois (0); `AppTest` com arquivo não UTF-8 antes (exceção na tela) e depois (mensagem); `make test` no WSL e testes Streamlit no Windows | Parte 7 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 8 (`app.py`): comentar e conferir a tela contra o requisito 8 e o contrato (idade e origem) | aceito: comentários; idade calculada pelo relógio da tela e origem da aquisição visível | `AppTest` com snapshot de 1 hora antes (“0s”, sem aviso) e depois (“3601s”, aviso de obsolescência, origem visível); 9 testes de tela no Windows; `make test` no WSL | Parte 8 |
| 2026-12-08 | Claude Code (Opus 5.5) | Parte 9 (documentação e revisão final): instalar as ferramentas de teste, rodar a suíte inteira e conferir o trabalho contra o enunciado e os módulos | aceito: matriz, UML e estado atualizados; números de cobertura e limitações do JSON que estavam desatualizados no README, DECISOES e guia | `make test` nas etapas 00, 01, 02 e 03 (50, 53, 55 e 57 testes) e `make cobertura ETAPA=03` no WSL com venv; planta e controlador reais com as duas políticas, falha com JSON quebrado (saída 1, telemetria preservada) e reinício da planta | Parte 9 |
| 2026-12-08 | Claude Code (Opus 5.5) | revisão final: imitar a CI (g++ 13, cópia limpa) e demonstrar os três processos com a tela no navegador | aceito: a tela relê a telemetria a cada 1 s (`@st.fragment(run_every=1.0)`, módulo 02) e o diagnóstico `AQUISICAO_OBSOLETA` deixa de ser gravado no histórico (DECISOES, defeitos 16 e 17); rejeitado: mexer no controlador por confirmações intermitentes vistas uma vez após religar a planta, porque não foi possível reproduzir | 3 testes novos falhando antes e passando depois; `make test` nas etapas 00 a 03 (53, 56, 58, 60) e `make cobertura`; cópia limpa com g++ 13; no navegador, ciclo 13 → 19 sem recarregar e planta parada sem conflito. Python 3.12 não conferido | revisão final |
| 2026-12-08 | Claude Code (Opus 5.5) | preparar o repositório para a entrega | aceito: seção 9 do README (divisão de trabalho, ditada pelo aluno), remoção do aviso de modelo deste arquivo e retirada do repositório de dois materiais de estudo (`PASSO_A_PASSO.md` e `docs/GUIA_DEFESA.md`), que não são entregáveis | `make test ETAPA=03` depois das mudanças; busca por referências aos arquivos retirados | entrega |
| 2026-12-08 | Claude Code (Opus 5.5) | conferir a CI da PR e corrigir o que os documentos diziam sobre ela | aceito: README e `docs/ESTADO_ATUAL.md` diziam que a CI usava o g++ 13 (Ubuntu 24.04); ela usa `ubuntu-latest`, hoje Ubuntu 26.04 com g++ 15.2, e o Python 3.12 ficou conferido lá | log das duas execuções do Actions (60 testes, cobertura C++ 91,0 %) e a lista de programas da imagem `20261129.15.1` usada nelas | entrega |
