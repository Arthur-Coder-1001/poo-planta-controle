# Projeto final POO — planta, controlador e supervisório

Sistema de controle em três processos independentes que se comunicam por
arquivos JSON locais. A planta Python é fornecida pelo docente; o controlador
em C++ e o supervisório em Streamlit são o trabalho da equipe.

O README original da base está em [`docs/README_DA_BASE.md`](docs/README_DA_BASE.md).

---

## 1. Cenário

Tanque didático com duas grandezas e dois atuadores.

| Item | Valor |
|---|---|
| Problema | manter nível e temperatura de um tanque dentro de faixas de operação |
| Grandeza 1 | nível, tag `LT-01`, unidade `%`, faixa 0 a 100 |
| Grandeza 2 | temperatura, tag `TT-01`, unidade `C`, faixa 0 a 100 |
| Atuador 1 | bomba de enchimento, 0 a 100 % |
| Atuador 2 | aquecedor, 0 a 100 % |
| Objetivo de controle | nível em torno de 50 %, temperatura em torno de 26 C |
| Estados do comando | emitido, confirmado, expirado, recusado |
| Alarme `NIVEL_ALTO` | dispara quando nível **≥ 90 %** |
| Alarme `TEMPERATURA_ALTA` | dispara quando temperatura **≥ 80 C** |
| Diagnóstico `AQUISICAO_OBSOLETA` | dispara quando idade da aquisição **> 10 s** |

### Limites do modelo

A dinâmica é didática, sem calibração física. Por ciclo, a planta aplica
`nível += 3·bomba/100 − 1 + ruído(±0,2)` e
`temperatura += 1,5·aquecedor/100 − 0,04·(T−20) + ruído(±0,1)`,
saturando em 0 e 100. Não há unidade de tempo real: um ciclo é um passo da
simulação, e o intervalo de execução só regula a exibição. Os ganhos das
políticas foram escolhidos para essa dinâmica e não representam sintonia de
equipamento real.

---

## 2. Dependências e instalação

Requisitos: Python 3.12+, compilador C++17, GNU Make (Linux ou WSL).

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
```

### Dependências de C++

**Nenhuma biblioteca externa.** Apenas a biblioteca padrão C++17
(`<filesystem>`, `<chrono>`, `<optional>`, `<memory>`). O JSON é lido e escrito
por um módulo próprio, `controlador/json.{hpp,cpp}` — a justificativa está na
seção 6.

---

## 3. Como executar os três processos

Abra três terminais, na raiz do repositório.

```bash
# 1. a planta (publica dados/planta.json a cada ciclo)
make planta

# 2. o controlador (lê a planta, decide, publica comando e telemetria)
./build/controlador --dados dados --intervalo 1

# 3. o supervisório (lê dados/telemetria.json)
make supervisor PYTHON=.venv/bin/python
```

Para compilar sem executar: `make build`.

A tela relê `telemetria.json` sozinha a cada 1 segundo
(`@st.fragment(run_every=1.0)`, como no módulo 02 do curso): a idade, o aviso de
obsolescência, os alarmes e o histórico acompanham a planta sem ninguém
recarregar a página.

### Variáveis de ambiente do supervisório

| Variável | Padrão | Para quê |
|---|---|---|
| `POO_DADOS` | `dados` | diretório dos arquivos JSON do contrato |
| `POO_BANCO` | `<POO_DADOS>/historico.sqlite3` | caminho do banco de histórico |

`POO_BANCO` existe separado porque a pasta de dados é o **contrato de
integração** entre os três processos, enquanto o banco é **implantação**. E não
é teoria: o SQLite precisa de travamento de arquivo, e uma pasta do Windows
montada no Linux (`/mnt/c` no WSL) não oferece isso — ele falha com
`disk I/O error` enquanto os JSON gravam normalmente. Nesse caso basta apontar
`POO_BANCO` para um caminho nativo do Linux. Se o banco não abrir, a tela mostra
o erro com essa instrução e mantém o estado atual visível, em vez de quebrar.

### Parâmetros do controlador

| Opção | Padrão | O que faz |
|---|---|---|
| `--dados DIR` | `dados` | diretório dos arquivos do contrato |
| `--uma-vez` | desligado | executa um ciclo e encerra (modo usado pelos testes) |
| `--politica NOME` | `histerese` | `histerese` ou `proporcional` |
| `--intervalo SEG` | `1` | espera entre ciclos no modo contínuo |
| `--limite-obsolescencia SEG` | `10` | idade máxima antes do alarme de obsolescência |

Parâmetros das políticas (em `criarPolitica`, `controlador/politicas.cpp`):

- histerese: liga a bomba em nível ≤ 45 %, desliga em ≥ 55 %; liga o aquecedor
  em temperatura ≤ 24 C, desliga em ≥ 28 C;
- proporcional: alvos 50 % e 26 C, ganho 5 (% de atuação por unidade de erro).

### Prazos de dados antigos e recuperação

São **dois prazos distintos**, e eles não se confundem:

| Prazo | Conta | Quem reage | Onde se configura |
|---|---|---|---|
| Timeout de atuação | **5 ciclos** sem id novo aceito | a planta zera os atuadores | `--timeout-comando` da planta |
| Obsolescência | **10 segundos** de idade do timestamp | o controlador emite `AQUISICAO_OBSOLETA`; a tela recalcula a idade pelo próprio relógio (agora − `timestamp`) e marca o dado como antigo, mesmo com o controlador parado | `--limite-obsolescencia` |

Recuperação da comunicação, sem reiniciar nada: o controlador em modo contínuo
diagnostica a falha no `stderr` e tenta novamente no ciclo seguinte; se
`dados/controlador_estado.json` for perdido ou corrompido, ele reconstrói a
contagem de ids a partir do `ultimo_comando` publicado pela própria planta; se
a planta reiniciar, a sessão muda e os ids antigos são descartados; se a
telemetria ficar ilegível, a tela mostra erro e o último snapshot válido
permanece no disco.

Como os snapshots podem perder ciclos quando o consumidor é mais lento que o
produtor, **o histórico não é garantidamente sem perdas** — ele registra os
ciclos que a tela observou, não todos os que a planta produziu.

---

## 4. Contrato dos arquivos

| Arquivo | Único escritor | Leitor |
|---|---|---|
| `dados/planta.json` | planta | controlador |
| `dados/comando_planta.json` | controlador | planta |
| `dados/telemetria.json` | controlador | supervisório |
| `dados/controlador_estado.json` | controlador | controlador |

O documento completo é [`docs/CONTRATO.md`](docs/CONTRATO.md). A tela nunca
escreve na entrada da planta.

### Extensões que acrescentamos à telemetria

O envelope de origem é copiado campo por campo, preservando até o texto dos
números. Acrescentamos:

| Campo | Conteúdo |
|---|---|
| `alarmes` | lista exigida pelo contrato (`codigo`, `mensagem`, `severidade`) |
| `atuacao_solicitada` | o que o controlador **pediu** neste ciclo, ou `null` |
| `confirmacao` | `{confirmado, id_confirmado}` — se a planta aceitou o id anterior |
| `idade_segundos` | idade da aquisição no instante da publicação (a tela usa o maior entre este valor e a idade que ela mesma calcula) |
| `limite_obsolescencia_segundos` | limite usado no alarme de obsolescência |
| `politica` | nome da política ativa |

`atuadores` continua sendo a atuação **observada**. O contrato exige que
observada e solicitada fiquem em campos distintos, e elas ficam.

### O arquivo `controlador_estado.json`

Escrito e lido **só** pelo controlador. É a memória que precisa sobreviver ao
fim do processo, porque com `--uma-vez` o controlador morre a cada ciclo.

| Campo | Para quê |
|---|---|
| `sessao` | detectar reinício da planta |
| `ciclo_processado` | não emitir comando novo ao reler o mesmo ciclo |
| `id_emitido` | não repetir id, mesmo com comando pendente de confirmação |
| `id_aguardado` | id que o ciclo processado podia confirmar; a releitura do mesmo ciclo publica a mesma confirmação |
| `politica` | saber a que política a memória abaixo pertence |
| `memoria_politica` | estado interno da política, como pares nome → número |

É um **cache, não a verdade**: se o arquivo faltar ou estiver corrompido, o
controlador recomeça do `ultimo_comando` publicado pela própria planta.

**Por que a política precisa persistir estado.** A `PoliticaHisterese` guarda
se cada atuador está ligado — é isso que cria a banda morta. Com `--uma-vez`,
um objeto novo nasce a cada ciclo sem essa informação, e a histerese
degeneraria num comparador simples: ligaria em 44,6 %, desligaria em 46,5 %,
ligaria de novo em 44,9 % — chaveando a cada ciclo, exatamente o que ela existe
para evitar. Com a memória persistida o comportamento é o correto: liga uma vez
perto de 45 % e só desliga perto de 55 %.

A memória é exposta pela interface como `MemoriaPolitica`, um
`map<string, double>`, para a política **não** conhecer JSON nem arquivo —
quem traduz para o disco é o `EstadoControlador`. Política sem estado não paga
por isso: as duas operações têm implementação padrão vazia, e a
`PoliticaProporcional` não as redefine.

Trocar `--politica` **não** restaura memória alheia: o `Controlador` só chama
`restaurarMemoria` quando `estado.politica` é igual ao nome da política ativa.
Um reinício da planta invalida ciclo e ids, mas preserva a memória da política,
porque quem reiniciou foi o simulador e o estado do atuador continua valendo.

---

## 5. Diagrama de classes

Em [`docs/UML.md`](docs/UML.md).

As **decisões de projeto** estão reunidas em [`DECISOES.md`](DECISOES.md), no
formato problema → escolha → alternativa descartada → evidência.

---

## 6. Modelagem, estratégias e padrões

### Strategy — variação da política de controle

`Politica` (`controlador/politica.hpp`) é a interface: destrutor virtual e
`decidir(EstadoProcesso) -> Atuacao`. Duas implementações:

| Política | Como calcula | Tem memória? | Por que existe |
|---|---|---|---|
| `PoliticaHisterese` | liga em 100 % no limite inferior, desliga em 0 % no superior, mantém a decisão dentro da banda | **sim** | sem banda morta, um valor oscilando em torno do alvo chavearia o atuador a cada ciclo |
| `PoliticaProporcional` | `atuação = ganho · (alvo − medido)`, saturada em 0..100 | não | aproximação suave, sem o degrau do liga/desliga; em troca admite erro em regime |

São algoritmos estruturalmente diferentes — uma é descontínua e com estado, a
outra é contínua e sem estado — e produzem decisões diferentes para a mesma
entrada (verificado em `tests/cpp/autorais_politicas.cpp`).

A política recebe `EstadoProcesso`, um par de números, e **não** a aquisição
inteira: ela não conhece JSON, arquivo nem sessão. A montagem é
`criarPolitica(nome)`, que associa nome de configuração a objeto concreto e
lança para nome desconhecido.

**Alternativa mais simples que rejeitamos:** um `if` sobre um enum dentro do
`Controlador`. Rejeitada porque cada política nova obrigaria a abrir e
recompilar a classe que orquestra o ciclo, e porque a política com memória
precisa de estado próprio, que não cabe num `if`.

### Command — solicitação de atuação com identidade

`ComandoAtuacao` (`controlador/comando.hpp`) representa a solicitação como
objeto: `versao`, `sessao`, `id`, `atuadores`. O `EmissorComando` é o invocador;
a planta, em outro processo, é o receptor.

O ganho é a **identidade**: o `id` é o que permite reconhecer a confirmação
depois. A escada é:

```
decidir → gravar o arquivo → ultimo_comando == id e atuadores aplicados → (ou) expirar
decisão    solicitação        confirmação                                   motivo_seguro
```

**O que o padrão não resolve sozinho:** emitir não prova aplicação; o receptor
pode recusar; a expiração conta ciclos, não segundos. Por isso a confirmação é
lida do `planta.json` seguinte, nunca presumida da escrita.

**Alternativa mais simples que rejeitamos:** escrever os dois percentuais sem
id. Rejeitada porque sem identidade seria impossível distinguir "a planta
aplicou meu comando" de "a planta ainda está com o comando anterior", e reler o
mesmo ciclo renovaria a atuação indefinidamente.

### Repository — isolamento do histórico

`RepositorioHistorico` (`supervisor/repositorio.py`) é um contrato em linguagem
de domínio: `salvar`, `listar`, `contar`, `sessoes`. Não existe
`executar_sql(texto)`. Duas implementações: `RepositorioMemoria` (testes de
regra, sem arquivo) e `RepositorioSQLite` (todo o SQL do projeto está nela).
`verificar_contrato` roda as mesmas checagens contra qualquer implementação.

A tela chama apenas `listar` e `salvar`, e não contém SQL.

**Alternativa mais simples que rejeitamos:** `sqlite3.connect` direto na tela.
Rejeitada porque a tela passaria a conhecer nomes de tabela e coluna, e nenhum
teste de histórico rodaria sem abrir o Streamlit.

### Observer — considerado e não usado

Avaliamos Observer para os alarmes e decidimos não usar, por três razões
concretas: há um único destino estável para os alarmes (o `telemetria.json`),
e nesse caso uma chamada direta é mais clara; a notificação do Observer é
síncrona e dentro de um processo, e **não atravessa fronteira de processo**, que
é exatamente onde nossos alarmes precisam chegar; e o requisito de dois padrões
já está atendido por Strategy, Command e Repository, com necessidade
demonstrada. Usar Observer aqui seria estrutura sem problema a resolver.

### Por que `Alarme` mora num módulo separado das regras

`controlador/alarme.hpp` contém apenas o tipo de dado `Alarme` (código,
mensagem, severidade), que faz parte do contrato da telemetria.
`controlador/alarmes.hpp` contém as **regras** — `AvaliadorAlarmes` e
`LimitesAlarme`.

A separação não é estética: enquanto o tipo morava junto das regras, a
telemetria dependia do avaliador, e **publicar** dependia de **decidir** — duas
responsabilidades que a tabela de limites do enunciado separa. Na prática isso
impedia a etapa 01 de compilar sozinha, porque a telemetria arrastava consigo
um módulo da etapa 02. Hoje os dois dependem do tipo, e nenhum depende do
outro.

### Encapsulamento, composição, herança e polimorfismo

- **Encapsulamento:** `Medicao` mantém a invariante de faixa; estado privado,
  consulta `const`, e a validação mora nas operações que mudam o estado.
  `RegistroAquisicao` valida em `__post_init__` e é `frozen`.
- **Composição:** `Controlador` *tem uma* `Politica`, *tem um* `AvaliadorAlarmes`,
  *tem um* `EmissorComando` e *usa um* `Relogio`.
- **Herança e polimorfismo:** aparecem exatamente onde há substituição real —
  `Politica` → duas políticas, e `RepositorioHistorico` → duas implementações.
  Não criamos hierarquia de sensores artificial.

### Tratamento de erro: recusa contra falha

Distinção usada em todo o projeto:

| Situação | Mecanismo | Por quê |
|---|---|---|
| valor fora da faixa numa atualização | `Medicao::atualizar` devolve `false`, estado anterior preservado | existe estado válido anterior a manter |
| aquisição que não pode ser aceita | lança `FalhaAquisicao` | não existe leitura nenhuma; devolver zero seria ambíguo, porque zero é um nível válido |

As três causas de falha são tipos distintos, para o diagnóstico dizer o que de
fato houve: `ErroArquivo` (não deu para ler), `ErroJson` (não é JSON) e
`FalhaAquisicao` (é JSON, mas não cumpre o contrato).

### Por que um módulo JSON próprio

A aula 04 do curso usa `nlohmann/json`. Optamos por um módulo próprio de
~500 linhas por três motivos: o contrato usa um subconjunto pequeno de JSON;
zero dependência externa a instalar ou versionar; e todo o código precisa ser
explicável na defesa.

Há um ganho técnico concreto: nosso `Json` guarda o **texto original** de cada
número (o lexema). Como a telemetria precisa "preservar a origem da aquisição",
republicar o texto original garante que `63.25` volte exatamente como `63.25`,
sem depender de formatação de ponto flutuante.

**Limitação conhecida** do módulo: não trata pares *surrogate* em `\u`, o
que o contrato não alcança. Desde a revisão de 08/12 ele recusa zero à
esquerda, caractere de controle cru dentro de texto, chave repetida e inteiro
além de 64 bits, e limita o aninhamento a 64 níveis (antes, 200 mil `[`
derrubavam o controlador).

---

## 7. Testes

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
make cobertura ETAPA=03 PYTHON=.venv/bin/python
```

Resultado atual (08/12): **60 testes, 8 executáveis autorais C++ e 41 casos
autorais Python**, todos passando. As etapas anteriores continuam passando:
`ETAPA=00` (53 testes), `01` (56) e `02` (58).

A matriz de casos (objeto, requisito, caso, resultado esperado, teste, lacuna)
está em [`docs/MATRIZ_TESTES.md`](docs/MATRIZ_TESTES.md).

### Cobertura — leitura honesta

| | Linhas | Ramificações | Funções |
|---|---|---|---|
| C++ (`controlador/`) | **91,0 %** (854/938) | 53,3 % | 96,8 % |
| Python (`supervisor/`) | **94,5 %** (345/365) | 89,5 % (77/86) | — |

Os números de C++ são do g++ 15, o mesmo compilador da CI (`ubuntu-latest`,
hoje Ubuntu 26.04 com g++ 15.2), e a CI mediu exatamente esses valores.
Numa cópia limpa compilada com o g++ 13 a medição dá 91,2 % das linhas e
53,4 % das ramificações, porque cada compilador gera ramos e linhas um pouco
diferentes.

O total Python que o `coverage` imprime (94 %) inclui a planta do professor;
a linha acima conta só o código autoral, porque o enunciado proíbe usar a
planta como evidência.

Relatórios: `build/relatorios/cpp/index.html` e
`build/relatorios/python/index.html`.

Cobertura mede execução, não correção: uma linha executada por um teste que não
verifica o resultado conta igual. As lacunas e suas justificativas estão na
matriz; as principais são `main.cpp` (75,8 % — o laço contínuo não é
exercitado pelos testes, que usam `--uma-vez`; a leitura dos argumentos tem
teste de recusa desde 08/12), os ramos de erro de escrita em `arquivo.cpp`
(86,2 % — exigiriam simular disco cheio ou permissão negada) e
`supervisor/app.py` (90 % — mensagens de erro da tela e histórico vazio).

A baixa cobertura de ramificações em C++ (53,3 %) é esperada e não indica teste ausente:
o `gcov` conta como ramo cada caminho implícito de exceção gerado pelo
compilador, inclusive os que o código não pode tomar.

---

## 8. Persistência

Tabela única `aquisicoes`, com **chave primária composta `(sessao, ciclo)`**.
O `timestamp` não é chave, porque ciclos rápidos podem compartilhar o mesmo
segundo. `CHECK` em nível, temperatura e atuadores (0 a 100).

Deduplicação: `INSERT ... ON CONFLICT (sessao, ciclo) DO NOTHING` e
`cursor.rowcount`. Repetir a **mesma** aquisição devolve `False` (a tela só
atualizou). Repetir a chave com **conteúdo diferente** levanta
`RegistroConflitante`, porque isso indica defeito e não atualização de tela.

Por que isso é necessário: o Streamlit reexecuta o script inteiro a cada
interação. A proteção contra duplicata fica no banco — `session_state` e cache
ajudam a exibição, mas não substituem a chave primária.

Exportação CSV em `exportar_csv`, a partir dos registros **consultados**.

**O diagnóstico `AQUISICAO_OBSOLETA` não é gravado no histórico.** Ele depende
de *quando* o controlador publicou, não da aquisição: com a planta parada, o
controlador republica o mesmo `(sessao, ciclo)` acrescentando o diagnóstico.
Gravá-lo faria a mesma aquisição ter dois conteúdos, e o repositório acusaria
conflito. A tela continua mostrando o diagnóstico ao vivo; o histórico guarda os
alarmes do processo (`NIVEL_ALTO`, `TEMPERATURA_ALTA`).

**Limitação:** uma sessão é texto e não estabelece cronologia; comparar duas
sessões no tempo exigiria guardar também um instante UTC de abertura.

---

## 9. Divisão de trabalho

**Fork de entrega:** <https://github.com/Arthur-Coder-1001/poo-planta-controle>,
branch `main`.

| Integrante (GitHub) | Responsabilidade principal | Revisou | Evidência |
|---|---|---|---|
| Arthur Goulart (`Arthur-Coder-1001`) | desenvolvimento: controlador C++ (aquisição, políticas, comando, alarmes, telemetria), supervisório Streamlit com SQLite, testes autorais C++ e Python, UML e documentação inicial | a PR de `projeto/04-entrega`, antes do merge na `main` | commit `a47401d` |
| Arthur (`arthursgaviorno`) | revisão: leitura e comentário de todo o código, testes fora da suíte comparados com o enunciado, o contrato e os módulos, correção dos defeitos encontrados com teste novo para cada um, demonstração real e atualização da documentação | todo o código do colega, em 9 partes | os commits da branch `projeto/04-entrega` (de `b2636b7` em diante) |

### Como reunimos as contribuições

O código foi desenvolvido por Arthur Goulart, com uso de IA registrado no
[`AI_LOG.md`](AI_LOG.md), e integrado na `main` num único commit (`a47401d`,
08/12). Por isso as branches `projeto/00-ambiente` a `projeto/03-supervisor` e
as PRs de cada etapa não existem. As etapas continuam verificáveis pelos testes
cumulativos: `make test ETAPA=00`, `01`, `02` e `03` passam.

A revisão foi feita por Arthur na branch `projeto/04-entrega`, a partir dessa
`main`, com um commit por parte do código. Ela encontrou e corrigiu 13 defeitos
(seção 7 de [`DECISOES.md`](DECISOES.md), defeitos 5 a 17), acrescentou os
testes que os provam e chega à `main` pela PR de `projeto/04-entrega`.

### Revisão cruzada

- Arthur revisou todo o código escrito por Arthur Goulart, parte a parte. O
  resumo de cada parte está em [`docs/ESTADO_ATUAL.md`](docs/ESTADO_ATUAL.md).
- Arthur Goulart revisa as mudanças da revisão na PR de `projeto/04-entrega`
  antes de integrá-la na `main`.

### Uso de IA

Registrado em [`AI_LOG.md`](AI_LOG.md): o desenvolvimento (26/11) e a revisão
(08/12). Os dois integrantes respondem por todo o código entregue, inclusive o
gerado com IA.

---

## 10. Limitações do trabalho

1. O histórico registra os ciclos que a tela observou, não todos os que a
   planta produziu: snapshots perdem ciclos quando o consumidor é mais lento.
2. A escrita atômica garante documento inteiro num sistema de arquivos local;
   não há transação entre arquivos nem durabilidade garantida após queda.
3. A obsolescência compara relógios de parede; máquinas diferentes exigiriam
   relógios sincronizados.
4. As políticas não foram sintonizadas para equipamento real, e o estado seguro
   (zerar atuadores) é didático — num equipamento real o estado seguro depende
   do processo.
5. Não há TCP, autenticação, múltiplos usuários nem comando manual pela tela.
6. O módulo JSON cobre o subconjunto do contrato (ver seção 6).
