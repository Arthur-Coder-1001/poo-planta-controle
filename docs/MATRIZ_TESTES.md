# Matriz de casos de teste

Uma linha por comportamento verificado. Tipos de caso: **C** comum,
**F** fronteira, **X** falha, **E** preservação de estado.

Legenda dos arquivos de teste:
`aM` = `tests/cpp/autorais_medicao.cpp` ·
`aJ` = `tests/cpp/autorais_json.cpp` ·
`aP` = `tests/cpp/autorais_politicas.cpp` ·
`aA` = `tests/cpp/autorais_aquisicao.cpp` ·
`aC` = `tests/cpp/autorais_comando.cpp` ·
`aL` = `tests/cpp/autorais_alarmes.cpp` ·
`pR` = `tests/autorais_registro.py` ·
`pP` = `tests/autorais_repositorio.py` ·
`pI` = `tests/autorais_integracao.py` ·
`aF` = `tests/cpp/autorais_arquivo.cpp` ·
`aR` = `tests/cpp/autorais_relogio.cpp`

---

## Medicao — invariante de faixa

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `Medicao(...)` | 6 | C | valor 50 na faixa 0..100 | objeto criado, `valor()==50` | aM |
| `Medicao::atualizar` | 6 | F | valor 0 | aceita, guarda 0 | aM |
| `Medicao::atualizar` | 6 | F | valor 100 | aceita, guarda 100 | aM |
| `Medicao::atualizar` | 6 | X | valor −1 | devolve `false` | aM |
| `Medicao::atualizar` | 6 | E | após recusar −1 | valor continua 100 | aM |
| `Medicao::atualizar` | 6 | X/E | valor 100,5 e NaN | recusa, valor continua 100 | aM |
| `Medicao(...)` | 6 | X | construir com 120 | lança `invalid_argument` | aM |
| `Medicao(...)` | 6 | X | tag vazia, faixa invertida | lança `invalid_argument` | aM |

## arquivo — leitura e publicação atômica

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `gravarAtomico` | 5 | C | gravar e ler de volta | conteúdo igual, com fim de linha | aF |
| `gravarAtomico` | 5 | **E** | **depois de publicar** | **nenhum `.tmp` sobra** | aF |
| `gravarAtomico` | 5 | C | publicar de novo, conteúdo menor | substitui o documento inteiro | aF |
| `gravarAtomico` | 5 | F | documento vazio e documento de 200 mil bytes | ambos gravados | aF |
| `lerTexto` | 6 | X | arquivo ausente | `ErroArquivo` | aF |
| `lerTexto` | 6 | X | **caminho é um diretório** | `ErroArquivo` (defeito corrigido) | aF |
| `gravarAtomico` | 6 | X | diretório inexistente | `ErroArquivo` | aF |

## relogio — tempo do contrato e tempo de teste

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `interpretarInstanteUtc` | 7 | C | `2026-01-01T00:00:00Z` | 1767225600 (valor conhecido) | aR |
| `formatarInstanteUtc` | 7 | C | 0 | `1970-01-01T00:00:00Z` | aR |
| ida e volta | 7 | C | 5 instantes, incluindo 2000-02-29 e 2038 | texto idêntico ao original | aR |
| calendário | 7 | F | fevereiro de 2024 contra 2023 | 29 dias contra 28 | aR |
| `interpretarInstanteUtc` | 6 | X | 10 formatos fora do contrato | `invalid_argument` | aR |
| `interpretarInstanteUtc` | 6 | X | data inexistente (31/02, 29/02/2023), campos sem zero, espaço antes e lixo depois do `Z`, segundo 60 | `invalid_argument` (verificação de ida e volta) | aR |
| `RelogioFixo` | 7 | C | `definir()` e leitura pela interface | devolve o instante configurado | aR |

## Json — subconjunto do contrato

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `Json::analisar` | 5 | C | objeto com número, vetor e null | campos legíveis | aJ |
| `Json::lexema` | 5 | C | `63.25` | lexema preservado como `"63.25"` | aJ |
| `Json::serializar` | 5 | C | `{"a": 0.0}` | devolve o mesmo texto | aJ |
| `Json::eInteiro` | 5 | F | `1` / `1.0` / `1e2` / `true` | `true` só para `1` | aJ |
| `Json::comoInteiro` | 5 | X | `1.5` | lança `ErroJson` | aJ |
| `Json::analisar` | 6 | X | 10 formas inválidas (`{`, vazio, vírgula sobrando, `1 2`, aspas simples, texto sem fim) | lança `ErroJson` | aJ |
| `Json::em` | 6 | X | campo ausente, tipo errado | lança `ErroJson` | aJ |
| `Json::analisar` | 5 | C | escape `\n`, UTF-8 cru e escape `\u` | texto decodificado | aJ |
| `Json::analisar` | 6 | X | zero à esquerda (`01`, `-01`), quebra de linha crua em texto, chave repetida | `ErroJson` | aJ |
| `Json::analisar` | 6 | X | 200 mil `[` (aninhamento) | `ErroJson` sem derrubar o processo (limite 64) | aJ |
| `Json::comoInteiro` | 6 | X | `99999999999999999999` | `ErroJson` (fora de 64 bits) | aJ |

## Politica (Strategy)

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| as duas políticas | **3** | C | **mesma entrada `{48; 25}`** | **decisões diferentes** (0 % contra 10 %) | aP, pI |
| `PoliticaHisterese` | 3 | C | dentro da banda, partindo de desligado | 0 % nos dois atuadores | aP |
| `PoliticaHisterese` | 3 | F | nível exatamente 45 (limite de ligar) | liga, 100 % | aP |
| `PoliticaHisterese` | 3 | F | nível exatamente 55 (limite de desligar) | desliga, 0 % | aP |
| `PoliticaHisterese` | 3 | E | volta para dentro da banda depois de ligar | mantém 100 % (memória) | aP |
| `PoliticaHisterese` | 3 | E | volta para dentro da banda depois de desligar | mantém 0 % | aP |
| `PoliticaProporcional` | 3 | C | erro 0 / erro 10 com ganho 5 | 0 % / 50 % | aP |
| `PoliticaProporcional` | 3 | F | erro muito grande | satura em 100 % | aP |
| `PoliticaProporcional` | 3 | F | erro negativo | satura em 0 %, nunca negativo | aP |
| `PoliticaProporcional` | 3 | C | mesma entrada repetida | mesma saída (sem memória) | aP |
| construtores | 3 | X | banda invertida ou nula, ganho 0 ou negativo | lança `invalid_argument` | aP |
| construtores | 3 | X | limite infinito, alvo NaN ou infinito | lança `invalid_argument` | aP |
| `criarPolitica` | 4 | C | `"histerese"`, `"proporcional"` | objeto com o nome certo | aP |
| `criarPolitica` | 4 | X | `"pid"` | lança `invalid_argument` | aP |
| `Politica` (interface) | 3 | C | chamada pela interface | mesma decisão (polimorfismo) | aP |

## Aquisicao — validação do contrato

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `Aquisicao::validar` | 5 | C | documento completo e válido | campos lidos, `porTipo` funciona | aA |
| `Aquisicao::validar` | 6 | C | `erro_comando` preenchido | aquisição **continua válida** (fala do comando, não da leitura) | aA |
| `Aquisicao::porTipo` | 2 | C | grandeza ausente | devolve `nullptr` | aA |
| `idadeEmSegundos` | 7 | C/F | relógio fixo no instante, +42 s, −5 s | 0, 42, −5 | aA |
| `Aquisicao::validar` | 6 | X | `null`, `[]`, `123`, `{}` | lança `FalhaAquisicao` | aA, pR |
| `Aquisicao::validar` | 6 | F | `versao` 1.0 / `true` / 2 | recusa (contrato exige inteiro 1) | aA |
| `Aquisicao::validar` | 6 | X | sessão vazia, ciclo 0, ciclo negativo | recusa | aA |
| `Aquisicao::validar` | 6 | X | timestamp fora do formato, mês 13 | recusa | aA |
| `Aquisicao::validar` | 6 | X | unidade `C` para nível (**unidade incompatível**) | recusa | aA, pR |
| `Aquisicao::validar` | 6 | X | tipo `vazao` (**tipo incompatível**) | recusa | aA, pR |
| `Aquisicao::validar` | 6 | X | valor 150, valor `"50"` | recusa | aA, pR |
| `Aquisicao::validar` | 6 | X | atuadores incompletos, extra, acima de 100 | recusa | aA, pR |
| `Aquisicao::validar` | 2 | X | só uma grandeza | recusa (requisito de duas grandezas) | aA, pR |
| `Aquisicao::validar` | 6 | X | `status` `falha` ou desconhecido | recusa (só `operando` é medição atual) | aA |
| `Aquisicao::validar` | 6 | X | duas leituras de `nivel`, tag repetida | recusa (ambiguidade) | aA |
| `Aquisicao::validar` | 6 | X/C | `motivo_seguro` fora da lista / `comando_expirado` | recusa / aceita | aA |
| `lerAquisicao` | 6 | X | arquivo ausente | lança `ErroArquivo` | aA |
| `lerAquisicao` | 6 | X | JSON truncado | lança `ErroJson` | aA |
| `lerAquisicao` | 6 | C | arquivo válido depois da falha | volta a funcionar (recuperação) | aA |

## ComandoAtuacao, EstadoControlador, EmissorComando (Command)

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `ComandoAtuacao::paraJson` | 5 | C | comando válido | `versao` e `id` como **inteiro** JSON | aC |
| `ComandoAtuacao::paraJson` | 5 | C | atuação 100 | sai como `100.0`, atuadores só bomba e aquecedor | aC |
| `ComandoAtuacao(...)` | 5 | F | atuação 0 e 100 | aceitas | aC |
| `ComandoAtuacao(...)` | 6 | X | id 0, id −1, sessão vazia, atuação 100,5 e −0,5 | lança `invalid_argument` | aC |
| `EstadoControlador::carregar` | 6 | X | arquivo ausente | estado zerado, sem lançar | aC |
| `EstadoControlador` | 6 | C | salvar e carregar | volta igual | aC |
| `EstadoControlador::carregar` | 6 | X | arquivo corrompido, id negativo | estado zerado (reconcilia pela planta) | aC |
| `EmissorComando::emitir` | 5 | C | primeiro ciclo | emite id 1 | aC |
| `EmissorComando::emitir` | **6** | **E** | **mesmo ciclo relido** | **não emite; arquivo não é reescrito** | aC, teste do docente |
| `EmissorComando::emitir` | 5 | C | ciclo novo, comando confirmado | id avança | aC |
| `EmissorComando::emitir` | 5 | F | ciclo novo com id pendente não confirmado | id maior que o pendente | aC |
| `EmissorComando::emitir` | 5 | F | planta confirmou id maior (comando manual) | parte do maior | aC |
| `EmissorComando::emitir` | 6 | C | **sessão nova** | zera contagem, emite id 1, atualiza memória | aC, pI |
| `EmissorComando::emitir` | 5 | E | ciclo 3 com id 2 pendente | grava `id_aguardado` = 2, que sobrevive ao fim do processo | aC |
| `EmissorComando::emitir` | 6 | F | `ultimo_comando` = maior `long long` | `runtime_error`, nenhum comando gravado | aC |

## AvaliadorAlarmes

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `avaliar` | 7 | C | processo em regime | nenhum alarme | aL |
| `avaliar` | 7 | F | nível exatamente 90 | dispara `NIVEL_ALTO` (regra `>=`) | aL |
| `avaliar` | 7 | F | nível 89,99 | não dispara | aL |
| `avaliar` | 7 | F | temperatura exatamente 80 / 79,99 | dispara / não dispara | aL |
| `avaliar` | 7 | F | idade igual ao limite (10 s) | **não** dispara (regra `>`) | aL |
| `avaliar` | 7 | F | idade 11 s | dispara `AQUISICAO_OBSOLETA` | aL |
| `avaliar` | 7 | C | três condições juntas | três alarmes, ordem estável, diagnóstico por último | aL |
| `avaliar` | 7 | C | severidade e mensagem | `alta` nos de processo, `media` no diagnóstico | aL |
| `avaliar` | 7 | C | limites diferentes | muda a decisão sem mudar a classe | aL |
| `LimitesAlarme` (padrão) | 7 | C | valores padrão de produção | 90 %, 80 C, 10 s — os mesmos que o README documenta | aL |
| `criarPolitica` (parâmetros) | 3 | C | banda e ganho configurados na fábrica | 45/55, 24/28, alvos 50/26 com ganho 5 | aP |
| `PoliticaHisterese::memoria` | 3 | C | depois de ligar | exporta `bomba_ligada=1`, `aquecedor_ligado=1` | aP |
| `restaurarMemoria` | 3 | E | objeto novo **sem** restaurar | perde a banda morta (0 % dentro da banda) | aP |
| `restaurarMemoria` | 3 | E | objeto novo **com** memória restaurada | mantém 100 % na banda e desliga no limite superior | aP |
| `restaurarMemoria` | 3 | X | memória parcial / chave desconhecida | restaura o que existe, não inventa estado | aP |
| `PoliticaProporcional::memoria` | 3 | C | política sem estado | memória vazia | aP |
| `EstadoControlador` | 3 | C | salvar/carregar com memória | nome e pares voltam iguais, inclusive valor zero | aC |
| `EmissorComando::emitir` | 6 | E | sessão nova com memória de política | zera ciclo e id, **preserva** a memória | aC |
| caminho completo (`--uma-vez`) | **3** | **E** | **14 ciclos seguidos** | **no máximo 2 trocas de estado do atuador** (a banda morta atravessa o fim do processo) | pI |
| troca de política | 3 | X | histerese e depois proporcional | estado passa a pertencer à nova, memória não é injetada | pI |

## RegistroAquisicao (entidade do histórico)

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `da_telemetria` | 8 | C | telemetria válida | duas grandezas, atuadores, alarmes | pR |
| `da_telemetria` | 8 | F | valores 0 e 100 | aceitos | pR |
| `chave` | 9 | C | timestamp diferente, mesma sessão e ciclo | **mesma chave** | pR |
| `da_telemetria` | 6 | X | `None`, `[]`, texto, número, `{}` | `TelemetriaInvalida` | pR |
| `da_telemetria` | 6 | X | ciclo 0, negativo, 1.5, `True` | recusa | pR |
| `da_telemetria` | 6 | X | valor `True` (vale 1 em Python) | recusa | pR |
| `__post_init__` | 6 | X | construção direta inválida | recusa mesmo sem `da_telemetria` | pR |
| `carregar_telemetria` | 6 | X | arquivo ausente contra JSON inválido | `FileNotFoundError` contra `TelemetriaInvalida` (causas distintas) | pR |
| `carregar_telemetria` | 6 | X | bytes não UTF-8, 200 mil `[` | `TelemetriaInvalida` (a tela mostra mensagem) | pR |
| `da_telemetria` | 6 | X | `status` `falha`, nível repetido, tag repetida | recusa | pR |
| `da_telemetria` | 8 | X | sem `alarmes`, alarme que não é objeto, alarme sem código | recusa | pR |
| `da_telemetria` | 9 | E | mesmo ciclo republicado com `AQUISICAO_OBSOLETA` | o diagnóstico fica fora; `NIVEL_ALTO` fica; **registro igual ao da publicação recente** | pR |

## Repositório (Repository) e persistência

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| `verificar_contrato` | 4 | C | contra `RepositorioMemoria` | passa | pP |
| `verificar_contrato` | 4 | C | contra `RepositorioSQLite` | passa (mesmo teste, outra implementação) | pP |
| `salvar` | **9** | **C** | **mesmo ciclo gravado 10 vezes** | **1 registro; devolve `False` a partir da 2ª** | pP |
| `salvar` | 9 | X | mesma chave com outro valor | `RegistroConflitante`, nada gravado | pP |
| `salvar` | 9 | F | mesmo ciclo em outra sessão | 2 registros (a chave é o par) | pP |
| `listar` | 9 | C | filtro por sessão, ordenação, limite | ordem por ciclo, limite pega os recentes | pP |
| `verificar_contrato` | 9 | C | sessão antiga com 500 ciclos e sessão nova; `limite=0` | `sessoes()` começa pela mais recente; lista vazia | pP |
| `RepositorioSQLite` | 9 | **E** | reabrir o banco | histórico sobrevive (5 registros) | pP |
| `RepositorioSQLite` | 9 | E | construir duas vezes | `IF NOT EXISTS` não apaga nada | pP |
| esquema | 9 | X | `INSERT` com nível 150 | `IntegrityError` do `CHECK` | pP |
| `salvar` / `listar` | 9 | C | alarmes | voltam iguais do banco | pP |
| `exportar_csv` | 9 | C | dois registros | cabeçalho + 2 linhas com os valores consultados | pP |
| `exportar_csv` | 9 | F | lista vazia | só o cabeçalho | pP |

## Integração e tela

| Objeto / método | Requisito | Tipo | Caso | Resultado esperado | Teste |
|---|---|---|---|---|---|
| caminho completo | **10** | C | planta → controlador C++ → telemetria → entidade → SQLite | origem preservada campo a campo; 1 registro | pI |
| confirmação | 5 | C | planta aplica o id e o controlador relê | `confirmacao.confirmado == true` | pI |
| confirmação | 5 | E | controlador relê o mesmo ciclo | confirmação mantida, sem comando novo | pI |
| linha de comando | 6 | X | `--intervalo abc/nan/1e300/1.5x`, `--limite-obsolescencia 10abc/abc` | código 2 com diagnóstico | pI |
| tela | 8 | E | snapshot de 1 hora com `idade_segundos` 0 (controlador parado) | idade ≥ 3600 s, aviso de obsolescência, origem visível | pI |
| malha fechada | 1 | C | nível cai abaixo de 45 % | bomba liga e o nível **sobe** nas leituras seguintes | pI |
| troca de política | 3 | C | mesma aquisição, duas políticas | comandos diferentes; telemetria registra a política | pI |
| falha e recuperação | 6 | X/E | `planta.json` corrompido | saída ≠ 0, diagnóstico no `stderr`, **telemetria anterior intacta**; recupera no ciclo seguinte | pI |
| reinício da planta | 6 | C | sessão nova | comando com a sessão nova e id 1 | pI |
| tela | 8 | C | telemetria com 63,25 | tabela mostra `63.25` e `LT-01` | pI, teste do docente |
| tela | **9** | **E** | **reexecutar a tela 3 vezes** | **histórico continua com 1 registro** | pI |
| tela | 8 | C | ciclo novo | entra o 2º registro | pI |
| tela | 6 | X | telemetria ausente / JSON inválido | aviso / erro visível, sem exceção | pI, teste do docente |
| tela | 7 | C | alarme de severidade alta | aparece como erro na tela | pI |
| tela | 8 | C | painel pede releitura automática | `st.fragment` com `run_every` ≤ 1 s; leituras continuam na tela | pI |
| tela | **9** | **X/E** | **planta parada: mesmo ciclo republicado com `AQUISICAO_OBSOLETA`** | **sem “Conflito de historico”; diagnóstico visível; 1 registro, sem o diagnóstico** | pI |
| `_caminho_banco` | 9 | C | sem `POO_BANCO` | o padrão fica dentro de `POO_DADOS` | pI |
| `_caminho_banco` | 9 | C | com `POO_BANCO` | o banco sai da pasta de dados | pI |
| tela | 9 | **X** | **banco inacessível** | **erro visível com a instrução, sem exceção; as métricas do estado atual continuam** | pI |

---

## Lacunas conhecidas e por que existem

| Lacuna | Cobertura | Justificativa |
|---|---|---|
| SQLite em pasta montada do Windows | não coberta por teste | o `disk I/O error` depende do sistema de arquivos, e os testes usam diretório temporário nativo. O tratamento do erro **tem** teste (`POO_BANCO` inacessível); o gatilho específico da montagem é verificado à mão |
| `main.cpp` — laço contínuo e `--ajuda` | 75,8 % linhas | a recusa de argumento inválido tem teste desde 08/12; o resto não. Os testes usam `--uma-vez`, que é o modo determinístico. Exercitar o laço exigiria matar o processo no meio e tornaria o teste dependente de tempo. Verificado à mão na demonstração |
| `arquivo.cpp` — ramos de erro de escrita | 86,2 % linhas | exigiriam simular disco cheio ou permissão negada. O caminho de sucesso e o de arquivo ausente estão cobertos |
| `relogio.cpp` | 100 % linhas | coberto pelo teste autoral acrescentado; o relógio do sistema é usado só no modo contínuo, e `interpretarInstanteUtc` (a que valida entrada) está coberta nos dois sentidos |
| `telemetria.cpp` — colisão de nome de campo | 82,6 % linhas | o código evita duplicar chave se a planta algum dia publicar um campo com nome nosso; hoje ela não publica, então o ramo não é alcançado |
| Ramificações em C++ | 53,3 % | o `gcov` conta como ramo cada caminho implícito de exceção que o compilador gera, inclusive os inalcançáveis. Não indica caso de teste ausente |
| `alarme.hpp` — sem teste próprio | n/a | é um tipo de dado puro: três campos de texto, nenhum método, nenhuma invariante, nenhuma ramificação. Um teste para ele verificaria o compilador, não o nosso código. Os três campos são verificados onde têm comportamento: `autorais_alarmes.cpp` confere `codigo`, `mensagem` e `severidade` produzidos pelas regras, e o portão da etapa confere a lista `alarmes` publicada na telemetria |
| Concorrência real entre os três processos | não medida | a escrita atômica é verificada pelo teste da base (`test_publicacao_substitui_snapshot_sem_lixo`); uma corrida de verdade exigiria rodar os três processos sob carga |
| Perda de ciclos quando o consumidor é mais lento | não testada | é uma característica declarada do contrato, não um defeito; por isso o README não promete histórico sem perdas |

**Cobertura não é correção.** Uma linha executada por um teste que não verifica
o resultado conta igual a uma linha bem testada. Por isso cada linha desta
matriz declara o **resultado esperado**, e não apenas o caminho percorrido.
