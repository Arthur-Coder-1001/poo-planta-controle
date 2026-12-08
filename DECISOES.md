# Decisões de projeto

Documento de leitura para correção. Cada decisão aparece no mesmo formato:

> **O problema** · **o que escolhemos** · **a alternativa mais simples que
> descartamos, e por quê** · **a evidência no código ou nos testes**

O cenário, os parâmetros e as instruções de execução estão no
[`README.md`](README.md). O diagrama de classes está em
[`docs/UML.md`](docs/UML.md). A matriz de casos de teste está em
[`docs/MATRIZ_TESTES.md`](docs/MATRIZ_TESTES.md). O uso de IA está em
[`AI_LOG.md`](AI_LOG.md).

**Resumo em uma frase:** três processos independentes se comunicam por arquivos
JSON locais; o controlador em C++ valida a aquisição contra o contrato, aplica
uma política de controle substituível e solicita atuação com identidade; o
supervisório em Streamlit revalida a telemetria, apresenta o estado e persiste o
histórico deduplicado em SQLite.

---

## 1. Arquitetura

### 1.1 Cada arquivo tem um único escritor

**Problema:** três processos precisam trocar dados sem corromper nada.

**Escolhemos:** um escritor por arquivo, como o contrato define. `planta.json` é
da planta, `comando_planta.json` e `telemetria.json` são do controlador,
`controlador_estado.json` é do controlador para si mesmo. A tela **nunca**
escreve.

**Descartamos:** deixar a tela enviar comandos direto para a planta. Isso criaria
dois escritores no mesmo arquivo e passaria por cima da validação e dos limites,
que moram no controlador.

**Evidência:** `supervisor/app.py` não tem nenhuma escrita em `dados/`, e o teste
`test_entrada_invalida_nao_vira_telemetria_nova` do docente verifica que a
telemetria anterior não é sobrescrita quando a entrada é inválida.

### 1.2 Publicação atômica: arquivo temporário e renomeação

**Problema:** abrir o arquivo final para escrita **esvazia** ele antes do texto
novo entrar. Um leitor que abra nesse instante vê o arquivo pela metade.

**Escolhemos:** gravar em `<destino>.tmp` no mesmo diretório, fechar, e renomear
sobre o destino. A renomeação é atômica no sistema de arquivos.

**Descartamos:** escrever direto no destino. O material da disciplina mediu o
custo disso: 12.435 leituras válidas contra 4.348 recusadas.

**Evidência:** `controlador/arquivo.cpp`, função `gravarAtomico`. O caso de teste
que importa verifica que **nenhum `.tmp` sobra** depois de publicar — se
sobrasse, um leitor poderia abrir o arquivo errado.

### 1.3 A identidade de uma aquisição é o par `(sessão, ciclo)`

**Problema:** precisamos reconhecer "é a mesma aquisição" para não reprocessar
nem duplicar.

**Escolhemos:** o par sessão + ciclo, como o contrato manda.

**Descartamos:** o `timestamp`. Ciclos rápidos compartilham o mesmo segundo.

**Evidência:** no histórico gravado durante a demonstração, os ciclos 1 e 2 têm
timestamp `17:51:13Z` e os ciclos 3, 4 e 5 têm `17:51:14Z` — cinco ciclos
distintos em dois segundos. Com o timestamp como chave, três registros seriam
perdidos. O caso `test_identidade_e_o_par_sessao_ciclo` fixa a regra.

---

## 2. Modelagem

### 2.1 Recusa de valor devolve booleano; falha de aquisição lança exceção

**Problema:** dois erros diferentes que pareceriam o mesmo.

**Escolhemos:** `Medicao::atualizar` devolve `false` e **preserva o valor
anterior**; `Aquisicao::validar` **lança** `FalhaAquisicao`.

**Por quê:** numa atualização existe um valor válido anterior a manter — é a
regra "leituras inválidas não viram medições novas". Numa falha de aquisição não
existe leitura nenhuma, e devolver zero seria ambíguo, porque zero é um nível
válido.

**Descartadas:** usar exceção nos dois casos (perderia o estado anterior) ou
booleano nos dois (obrigaria o chamador a inventar um valor).

**Evidência:** `tests/cpp/autorais_medicao.cpp` verifica, após cada recusa, que o
valor anterior sobreviveu.

### 2.2 Três tipos de erro distintos, não um só

**Problema:** "deu erro na entrada" não diz o que fazer.

**Escolhemos:** `ErroArquivo` (não foi possível ler), `ErroJson` (não é JSON
válido), `FalhaAquisicao` (é JSON válido, mas não cumpre o contrato). Dentro de
`Aquisicao::validar`, um campo ausente é **traduzido** de `ErroJson` para
`FalhaAquisicao`, porque nessa camada campo ausente é violação de contrato.

**Descartamos:** um tipo único de exceção. Obrigaria a ler a mensagem para saber
qual das três ações tomar: conferir o caminho, conferir quem escreveu, ou
renegociar o contrato.

**Evidência:** demonstração com arquivos reais — ausente, truncado, unidade
trocada, versão `1.0`, uma grandeza só, `null`, `[]`, `{}` — cada um com seu tipo
e sua mensagem.

### 2.3 A política recebe dois números, não a aquisição

**Problema:** a política de controle não pode depender do formato do arquivo.

**Escolhemos:** `EstadoProcesso { double nivel; double temperatura; }`.

**Descartamos:** passar a `Aquisicao` inteira. A política passaria a conhecer
JSON, sessão e ciclo, e o teste dela exigiria montar um documento.

**Evidência:** `tests/cpp/autorais_politicas.cpp` testa as duas políticas sem
tocar em arquivo nenhum.

### 2.4 Módulo JSON próprio em vez de biblioteca externa

**Problema:** o controlador precisa ler e escrever JSON, e a telemetria precisa
**preservar a origem** — o teste do docente compara os campos com igualdade
exata.

**Escolhemos:** um módulo próprio que guarda o **texto original** de cada número
(o lexema) e o reescreve na saída.

**Descartamos:** `nlohmann/json`, usada no material da disciplina. Três razões: o
contrato usa um subconjunto pequeno de JSON; zero dependência externa a instalar
ou versionar; e todo o código precisa ser explicável na defesa.

**Evidência:** reformatando o número a partir do `double`, `63.25` sai como
`63.250000` — e o teste reprova com `serializar deveria devolver o mesmo texto de
numero`. Como efeito colateral útil, `eInteiro()` consegue distinguir `1` de
`1.0`, que é o que a planta exige em `versao` e `id`.

**Limitação conhecida** do módulo: não trata pares *surrogate* em `\u`, o que o
contrato não alcança. Zero à esquerda e profundidade excessiva passaram a ser
recusados na revisão de 08/12 (seção 7, defeito 6).

### 2.5 O tipo `Alarme` mora separado das regras de alarme

**Problema:** `telemetria.hpp` incluía `alarmes.hpp` apenas para usar o tipo
`Alarme`. A camada que **publica** passava a depender da camada que **decide**.

**Escolhemos:** `controlador/alarme.hpp` com apenas o tipo;
`controlador/alarmes.hpp` com `AvaliadorAlarmes` e `LimitesAlarme`. Os dois
dependem do tipo, e nenhum depende do outro.

**Evidência concreta do problema:** antes da correção, **a etapa 01 não compilava
sozinha**, porque a telemetria arrastava um módulo da etapa 02.

### 2.6 O emissor devolve o comando, não uma struct de saída

**Problema:** o mesmo defeito de 2.5 outra vez — `comando.hpp` incluía
`telemetria.hpp` só para usar `AtuacaoSolicitada`.

**Escolhemos:** `EmissorComando::emitir` devolve o próprio `ComandoAtuacao`, que
ele já havia construído, e `Confirmacao` passou para `comando.hpp`. A struct
intermediária deixou de existir.

**Regra que extraímos disso:** a publicação pode depender do domínio; o domínio
nunca depende da publicação.

**Evidência:** `comando` compila sem a telemetria — foi possível integrá-lo numa
etapa separada.

---

## 3. Padrões de projeto

### 3.1 Strategy — variação da política de controle

**Problema:** duas políticas de controle com comportamentos distintos, e o
controlador não pode conhecer nenhuma delas.

**Escolhemos:** interface `Politica` com `decidir()`; `PoliticaHisterese`
(liga/desliga com banda morta, **com** estado) e `PoliticaProporcional`
(`ganho × erro` saturada, **sem** estado); montagem por `criarPolitica(nome)`;
`Controlador` como contexto.

**Descartamos:** um `if` sobre um enum dentro do `Controlador`. Cada política
nova obrigaria a abrir e recompilar a classe que orquestra o ciclo, e a política
com memória precisa de estado próprio, que não cabe num `if`.

**Por que a variação é real** (o enunciado avisa que trocar o nome de duas
classes não caracteriza variação):

| nível | histerese | proporcional |
|---|---|---|
| 48 | 0 % | 10 % |
| 45 | 100 % | 25 % |
| 40 | 100 % | 50 % |
| 50 (subindo, após ligar) | **100 %** | **0 %** |

A última linha é a mesma entrada da primeira coluna de 50 % e dá saída
diferente: a histerese tem memória. Os algoritmos são estruturalmente diferentes
— um descontínuo com estado, um contínuo sem estado.

**Quando não compensaria:** se as duas diferissem apenas num número, bastaria
uma classe configurável `PoliticaHisterese(liga, desliga)`.

### 3.2 Command — solicitação de atuação com identidade

**Problema:** a atuação é pedida por um processo e aplicada por outro. Sem
identidade não há como saber se o pedido foi atendido.

**Escolhemos:** `ComandoAtuacao` com `versao`, `sessao`, `id` e `atuadores`;
`EmissorComando` como invocador; a planta, em outro processo, como receptor;
`EstadoControlador` como memória entre execuções.

**Descartamos:** escrever os dois percentuais sem `id`. Reler o mesmo arquivo
renovaria a atuação indefinidamente, e não daria para distinguir "a planta
aplicou o meu" de "está com o anterior".

**A escada, demonstrada:**

```
ciclo 1 | ultimo_comando=0 | sem confirmacao | emitiu id=1
ciclo 2 | ultimo_comando=1 | CONFIRMADO id=1 | emitiu id=2
ciclo 3 | (mesmo arquivo relido)             | NAO emitiu
```

**O que o padrão não resolve:** emitir não prova aplicação. A fila é local, o
receptor pode recusar, e a expiração conta **ciclos, não segundos**. Por isso a
confirmação é lida do `planta.json` seguinte, nunca presumida da escrita.

### 3.3 Repository — isolamento do histórico

**Problema:** persistir e consultar o histórico sem que a tela conheça SQL, e
poder testar isso sem abrir o Streamlit.

**Escolhemos:** contrato em linguagem de domínio (`salvar`, `listar`, `contar`,
`sessoes`), com `RepositorioMemoria` e `RepositorioSQLite`. Todo o SQL do projeto
está na segunda. A função `verificar_contrato` roda as mesmas checagens contra
qualquer implementação.

**Descartamos:** `sqlite3.connect` direto na tela. A tela passaria a conhecer
nomes de tabela e coluna, e nenhum teste de histórico rodaria sem subir a
interface.

**Evidência:** o mesmo `verificar_contrato` passa nas duas implementações. Rodá-lo
contra o SQLite também é necessário, porque a versão em memória não tem chave
primária nem `CHECK`.

**O que não resolve:** identidade, transações e restrições continuam decisões de
esquema.

### 3.4 Observer — avaliado e **não** usado

Esta é uma decisão de não fazer, e ela é deliberada.

Os alarmes são o candidato natural a Observer. Não usamos por três razões:

1. **Há um único destino estável** para os alarmes, o `telemetria.json`. Com um
   destino só, chamada direta é mais clara.
2. **A notificação do Observer não atravessa fronteira de processo** — e é
   exatamente para outro processo que nossos alarmes precisam ir.
3. O requisito de dois padrões já está atendido por Strategy, Command e
   Repository, cada um com problema real demonstrado.

Se houvesse dois reagentes no mesmo processo — a telemetria e um log de eventos,
por exemplo — Observer passaria a fazer sentido. E aí a armadilha seria a
duplicação: um alarme ativo por dez ciclos deve gerar **um** evento "ativou", não
dez.

---

## 4. Alarmes

### 4.1 Fronteiras explícitas, e deliberadamente assimétricas

| Alarme | Regra | Severidade |
|---|---|---|
| `NIVEL_ALTO` | nível **>=** 90 % | alta |
| `TEMPERATURA_ALTA` | temperatura **>=** 80 C | alta |
| `AQUISICAO_OBSOLETA` | idade **>** 10 s | media |

Os dois primeiros usam `>=`, o terceiro usa `>`. Não é descuido: **90 % é um
nível alto** — o limite faz parte da condição. **10 segundos é o limite do
aceitável** — exatamente 10 s ainda está dentro.

**Evidência:** o teste verifica os dois lados de cada fronteira (89,99 e 90,00;
79,99 e 80,00; 10 s e 11 s).

### 4.2 Dois alarmes de processo mais um diagnóstico

`NIVEL_ALTO` e `TEMPERATURA_ALTA` falam do **tanque**. `AQUISICAO_OBSOLETA` fala
da **comunicação**. Daí a severidade diferente e a ordem estável, com o
diagnóstico sempre por último. Eles acumulam, não se substituem.

### 4.3 Os limites moram num objeto de configuração

Para o teste usar valores escolhidos em vez dos de produção, e para o limite
existir num lugar só. O material da disciplina tem o exemplo do custo de não
fazer isso: um limite duplicado em três sistemas, mudado em apenas um, e o
operador vendo estados diferentes para o mesmo tanque.

---

## 5. Persistência

### 5.1 Chave primária composta `(sessao, ciclo)` com `ON CONFLICT DO NOTHING`

**Problema:** o Streamlit reexecuta o script inteiro a cada interação. Cada
clique tenta gravar a mesma aquisição.

**Escolhemos:** chave primária composta e `INSERT ... ON CONFLICT DO NOTHING`,
com `cursor.rowcount` dizendo se inseriu.

**Descartamos:** controlar duplicação no `session_state` da tela. Ele ajuda a
exibição, mas a proteção tem de ficar no banco — é o banco que guarda o dado.

**Evidência:** gravar o mesmo ciclo 10 vezes deixa **1** registro; reexecutar a
tela 5 vezes sem ciclo novo mantém a contagem.

### 5.2 Repetição idêntica devolve `False`; repetição divergente **levanta**

**Problema:** as duas situações parecem a mesma e não são.

**Escolhemos:** mesma chave com o mesmo conteúdo devolve `False` (a tela só
atualizou). Mesma chave com conteúdo **diferente** levanta `RegistroConflitante`
e não grava nada.

**Por quê:** o segundo caso significa que alguém produziu dois valores para o
mesmo ciclo. Isso é defeito, e defeito deve aparecer em vez de ser engolido.

### 5.3 O `CHECK` do esquema, mesmo com a entidade validando

A entidade valida antes de qualquer coisa chegar ao banco. O `CHECK` existe
porque validação em camada única é validação que um dia alguém contorna. O teste
insere nível 150 por SQL direto e verifica que o banco recusa.

### 5.4 `POO_BANCO` separado de `POO_DADOS`

**Problema descoberto executando no ambiente real:** o SQLite **não grava numa
pasta do Windows montada no Linux** — falha com `disk I/O error`, porque precisa
de travamento de arquivo que a montagem não oferece. Os JSON do contrato gravam
normalmente.

**Escolhemos:** o caminho do banco é configurável e independente do diretório de
dados. A pasta de dados é o **contrato de integração** entre os três processos; o
banco é **implantação**.

**Mais:** se o banco não abrir, a tela mostra o erro com a instrução do conserto e
**mantém o estado atual visível**, em vez de quebrar com um rastro de pilha.

**Por que nenhum teste pegou isso antes:** os testes de SQLite usam diretório
temporário, que fica no sistema de arquivos nativo. A falha só aparece com o
caminho real.

---

## 6. Testes

### 6.1 Abstração de relógio em vez do relógio do sistema

Sem ela, verificar obsolescência exigiria **esperar o tempo passar**. Com
`RelogioFixo`, o teste diz "agora = timestamp + 42 s" e confere que a idade é 42,
instantaneamente. É injeção de dependência.

### 6.2 Valores escolhidos, não sorteados

O enunciado pede isso, e as regras de alarme e de política são testadas com
números fixos. A semente da planta é fixada quando a simulação é necessária.

### 6.3 Teste de contrato rodado contra duas implementações

`verificar_contrato` é a mesma função nos dois repositórios. É o que torna a
substituição verificável, e não apenas afirmada.

### 6.4 Cobertura: o que ela mede e o que não mede

| | Linhas | Ramificações |
|---|---|---|
| C++ (`controlador/`) | **91,0 %** | 53,3 % |
| Python (`supervisor/`) | **94,2 %** | 88,4 % |

Funções em C++: 96,8 %. (Medido em 08/12, depois da revisão das Partes 1–8.)

As lacunas maiores, com justificativa: `main.cpp` (75,8 %) porque os testes usam
`--uma-vez` e o laço contínuo exigiria matar o processo no meio; `json.cpp`
(86,4 %) nos caminhos de erro de escapes raros; `arquivo.cpp` (86,2 %) nos ramos
de disco cheio e permissão negada.

A cobertura de **ramificações** em C++ é baixa por um motivo que não é teste
ausente: o `gcov` conta como ramo cada caminho implícito de exceção que o
compilador gera, inclusive os inalcançáveis.

**Cobertura mede execução, não correção.** Uma linha executada por um teste que
não verifica resultado conta igual a uma linha bem testada. Por isso a matriz
declara o **resultado esperado** de cada caso, e não apenas o caminho percorrido.

---

## 7. Defeitos encontrados durante o desenvolvimento

Os quatro apareceram ao **executar e tentar quebrar** o próprio código. Estão
aqui porque o processo importa tanto quanto o resultado.

| # | Defeito | Como apareceu | Correção |
|---|---|---|---|
| 1 | Os limites padrão de alarme documentados no README não eram verificados por nenhum teste — mudar 90 % para 85 % não quebrava nada | tentando quebrar o código de propósito e vendo que nada reclamou | caso de teste que fixa os padrões; agora reprova com `limite padrao de nivel deveria ser 90, como o README diz` |
| 2 | A histerese **não funcionava entre processos**: com `--uma-vez` o processo morre a cada ciclo e levava a memória da política com ele, então o atuador chaveava a cada dois ciclos — o oposto do que uma banda morta promete | o teste de unidade **passava**; só rodar o sistema real por 16 ciclos revelou | memória da política persistida em `controlador_estado.json`, exposta pela interface como `map<string,double>` para a política não conhecer JSON |
| 3 | `lerTexto` aceitava um diretório e devolvia conteúdo vazio; o erro aparecia depois como "JSON inválido", apontando para o lugar errado | o teste novo do módulo `arquivo` reprovou | recusa explícita com `ErroArquivo` |
| 4 | O SQLite falha em pasta do Windows montada no Linux, e a tela quebrava com rastro de pilha | executando a tela no caminho real, não em diretório temporário | `POO_BANCO` configurável e tratamento do erro na tela |
| 5 | `interpretarInstanteUtc` aceitava timestamps fora do formato do contrato: `2026-02-31` (virava 3 de março), `2026-1-1T0:0:0Z`, espaço antes e lixo depois do `Z` | revisão de 08/12: sonda com entradas "quase válidas" que o teste não cobria | verificação de ida e volta (o texto formatado de volta precisa ser idêntico ao recebido) e seis casos novos em `autorais_relogio.cpp` |
| 6 | O analisador JSON aceitava entradas proibidas pela especificação (zero à esquerda `01`, quebra de linha crua dentro de texto, chave repetida, inteiro além de 64 bits virando outro número) e um `planta.json` com 200 mil `[` **derrubava o controlador** com *segmentation fault* | revisão de 08/12: sonda com entradas inválidas fora dos testes existentes | limite de profundidade (64, com contador RAII), recusa explícita de cada caso e casos novos em `autorais_json.cpp`; o controlador passa a sair com diagnóstico e código diferente de zero |
| 7 | A validação de `planta.json` conferia a forma, mas não todo o significado: leitura com `status` `falha` (ou qualquer texto) era usada como medição atual; duas leituras de `nivel` eram aceitas e o controlador usava a primeira em silêncio; `motivo_seguro` aceitava qualquer texto | revisão de 08/12: sonda com documentos válidos na forma, mas ambíguos ou fora da lista do contrato | só `operando` vira medição (o contrato proíbe usar leitura de sensor em falha como atual); tipo e tag repetidos recusam a aquisição; `motivo_seguro` restrito a `sem_arquivo`, `comando_invalido`, `comando_expirado` ou `null`; cinco recusas novas em `autorais_aquisicao.cpp` |
| 8 | Os construtores das políticas aceitavam configuração sem sentido: limite infinito na histerese e alvo NaN ou infinito na proporcional (com alvo NaN, `decidir()` devolvia NaN em vez de um percentual) | revisão de 08/12: sonda com NaN e infinito nos parâmetros; a fábrica usa constantes, então não acontecia em produção | os construtores exigem números finitos e lançam `std::invalid_argument`; três casos novos em `autorais_politicas.cpp` |
| 9 | Com `ultimo_comando` igual ao maior inteiro de 64 bits (valor que passa na validação), o emissor somava 1 e estourava o `long long`: **comportamento indefinido** em C++, que só por acaso virava id negativo recusado | revisão de 08/12: sonda compilada com `-fsanitize=undefined` (*signed integer overflow* em `comando.cpp`) | o emissor confere o limite antes de somar e lança `std::runtime_error` (ids esgotados), sem gravar comando; o controlador sai com diagnóstico e código 1; caso novo em `autorais_comando.cpp` |
| 10 | Ao reler o mesmo ciclo (comum no modo contínuo), o controlador comparava `ultimo_comando` com o id que **acabara de emitir** e republicava a telemetria como “sem confirmação, id 0”, desdizendo o “confirmado id 1” publicado para a mesma aquisição; a tela piscava entre os dois estados | revisão de 08/12: planta real + controlador rodado duas vezes sobre o mesmo ciclo | `controlador_estado.json` guarda `id_aguardado` (o id pendente quando o ciclo foi tratado) e a releitura confere a confirmação contra ele; casos novos em `autorais_comando.cpp` e `autorais_integracao.py` |
| 11 | A linha de comando aceitava número inválido em silêncio: `--intervalo abc` virava 0 (laço sem pausa), `nan` e `1e300` geravam comportamento indefinido na conversão para milissegundos, `--limite-obsolescencia 10abc` virava 10 | revisão de 08/12: sonda com argumentos inválidos | leitura estrita (texto inteiro, finito, sem estouro), intervalo limitado a 3600 s e código de saída 2 com diagnóstico; teste novo em `autorais_integracao.py` |
| 12 | Um `telemetria.json` com bytes que não são UTF-8 ou com aninhamento muito fundo **derrubava a tela** do Streamlit com a exceção crua do Python (`UnicodeDecodeError`, `RecursionError`) | revisão de 08/12: sonda Python e `AppTest` com o arquivo estranho | `carregar_telemetria` converte os dois casos em `TelemetriaInvalida`, que a tela já mostra como mensagem; casos novos em `autorais_registro.py` |
| 13 | O supervisório validava menos que o controlador: aceitava leitura com `status` `falha`, duas leituras de `nivel` (usava a última), telemetria sem o campo obrigatório `alarmes` e descartava em silêncio alarme que não fosse objeto | revisão de 08/12: sonda com telemetrias válidas na forma, mas fora do significado | mesmas regras do defeito 7 em `RegistroAquisicao.da_telemetria`, `alarmes` obrigatório e alarme malformado recusa a telemetria; casos novos em `autorais_registro.py` |
| 14 | `RepositorioSQLite.sessoes()` ordenava pelo maior ciclo, não pela gravação mais recente (após reinício da planta a sessão antiga e longa vinha antes da nova), discordando da versão em memória; `listar(limite=0)` devolvia tudo nas duas | revisão de 08/12: sonda com 500 ciclos de uma sessão e 3 da seguinte | SQLite ordena por `MAX(rowid)` e a memória pela última gravação; `limite=0` devolve lista vazia; as duas regras entraram em `verificar_contrato`, que roda contra as duas implementações |
| 15 | A tela mostrava como idade o `idade_segundos` calculado pelo controlador no instante da publicação: com o **controlador parado**, o snapshot ficava congelado e a tela exibia “0s” sem aviso de obsolescência, contra o enunciado (“o supervisor deve sinalizar obsolescência”); a origem (sessão e timestamp) também não aparecia | revisão de 08/12: `AppTest` com snapshot de 1 hora atrás e `idade_segundos` 0 | a tela calcula a idade pelo próprio relógio (agora − `timestamp`, vale o maior entre as duas) e mostra a origem (sessão, ciclo, timestamp); teste novo em `autorais_integracao.py` |
| 16 | A tela **não se atualizava sozinha**: ficava no ciclo em que foi aberta (ciclo 12 na tela com a planta no 57). A idade e o aviso de obsolescência ficavam congelados, um alarme de um ciclo passava despercebido e o histórico só gravava os ciclos em que alguém recarregou (7 de 147). O módulo 02 do curso usa `@st.fragment(run_every=1.0)` | revisão final de 08/12: demonstração real com os três processos e a tela no navegador | o painel virou um fragmento que relê a telemetria a cada 1 s (`INTERVALO_ATUALIZACAO_S`); teste novo em `autorais_integracao.py` confere o pedido de releitura; no navegador, ciclo 13 → 19 em 6 s e histórico com todos os ciclos |
| 17 | Com a **planta parada**, a tela mostrava “Conflito de historico”: ela gravava o ciclo enquanto ele era recente, e o controlador republicava o mesmo `(sessao, ciclo)` com `AQUISICAO_OBSOLETA`; o repositório compara os alarmes e via dois conteúdos. Aparecia justamente na “falha com recuperação” da demonstração | revisão final de 08/12: demonstração real, reproduzido no navegador | o diagnóstico de comunicação não entra no registro (`DIAGNOSTICOS_DE_COMUNICACAO` em `registro.py`); a tela continua mostrando-o ao vivo; testes novos em `autorais_registro.py` e `autorais_integracao.py` |

**O defeito 2 é o mais instrutivo**, e vale a comparação:

| | Trocas de estado em 16 ciclos | Faixa que o nível varreu |
|---|---|---|
| Com a memória persistida | **2** | 44,6 % → 56,6 % |
| Sem a memória | **8** | preso entre 44,3 % e 46,7 % |

A lição: **um teste de unidade verde não garante que o sistema funciona.** Dentro
de um processo a memória funcionava perfeitamente; a fronteira entre processos é
que estava quebrada.

---

## 8. Limitações do trabalho

Declaradas porque esconder limitação é pior que tê-la.

1. **O histórico não é sem perdas.** Snapshots perdem ciclos quando o consumidor
   é mais lento que o produtor. O histórico registra os ciclos que a tela
   observou, não todos os que a planta produziu — e isso apareceu na própria
   demonstração.
2. **A escrita atômica garante documento inteiro num sistema de arquivos local**,
   mas não há transação entre arquivos nem durabilidade garantida após queda.
3. **Uma sessão é texto e não estabelece cronologia.** Comparar duas sessões no
   tempo exigiria guardar também um instante UTC de abertura.
4. **A obsolescência compara relógios de parede.** Máquinas diferentes exigiriam
   relógios sincronizados.
5. **As políticas não foram sintonizadas para equipamento real**, e o estado
   seguro (zerar atuadores) é didático.
6. **Não há TCP**, autenticação, múltiplos usuários nem comando manual pela tela.
7. **O módulo JSON cobre o subconjunto do contrato** (ver 2.4).

---

## 9. Uso de IA

Registrado em [`AI_LOG.md`](AI_LOG.md), com o que foi aceito, o que foi rejeitado
e por quê, e como cada coisa foi validada. O código foi gerado com assistência de
IA e depois reconstruído módulo a módulo, com compilação em `-Werror`, execução
dos testes autorais a cada módulo e verificação dos portões de cada etapa. Os
quatro defeitos da seção 7 foram encontrados nesse processo de reconstrução.
