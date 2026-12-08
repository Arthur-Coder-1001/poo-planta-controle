# Guia de defesa

A arguição individual vale **65 %**. Este documento é o roteiro de estudo.
Leia na ordem; cada parte tem a pergunta provável e a resposta curta.

---

## Parte 0 — Leia o código nesta ordem (≈ 90 minutos)

Não comece pelo `main`. Comece pelas peças pequenas e suba.

| # | Arquivo | Linhas | Pergunte a si mesmo |
|---|---|---|---|
| 1 | `controlador/medicao.hpp` + `.cpp` | 87 | o que é a invariante desta classe? |
| 2 | `controlador/politica.hpp` | 40 | por que a política recebe dois números e não a aquisição? |
| 3 | `controlador/politicas.hpp` + `.cpp` | 135 | qual das duas tem memória, e onde ela está guardada? |
| 4 | `controlador/alarme.hpp` (o tipo) e `alarmes.hpp` + `.cpp` (as regras) | 112 | a regra é `>=` ou `>`? em cada alarme — e por que o tipo mora separado |
| 5 | `controlador/aquisicao.hpp` + `.cpp` | 281 | quais as 3 causas de falha, e por que são tipos diferentes? |
| 6 | `controlador/comando.hpp` + `.cpp` | 204 | por que existe `controlador_estado.json`? |
| 7 | `controlador/controlador.cpp` | 72 | em que ordem os 5 passos acontecem, e por quê? |
| 8 | `controlador/telemetria.cpp` | 89 | como a origem é preservada? |
| 9 | `supervisor/registro.py` | 146 | o que é a chave, e por que não é o timestamp? |
| 10 | `supervisor/repositorio.py` | 295 | o que acontece ao gravar o mesmo ciclo duas vezes? |
| 11 | `supervisor/app.py` | 236 | onde está o SQL desta tela? (resposta: em nenhum lugar) |
| 12 | `controlador/json.cpp` | 418 | **leia por último.** É mecânica de parsing; entenda o `lexema` e os 5 `analisar*` |

> `json.cpp` é o maior arquivo e o menos interessante conceitualmente. Se o
> tempo apertar, garanta que você sabe explicar **o lexema preservado** e a
> separação sintaxe × semântica; o resto é descida recursiva padrão.

---

## Parte 1 — As cinco perguntas por padrão

O material do professor tem, em toda aula de padrão, uma seção "quando o padrão
não compensa" e uma ficha de "o que não resolve sozinho". Ele pensa em
*trade-off*. Prepare estas cinco respostas:

### Strategy

1. **Que problema resolveu?** Precisamos de duas políticas de controle com
   comportamentos distintos e testáveis, e o controlador não pode conhecer as
   duas.
2. **Alternativa mais simples que rejeitamos?** Um `if` sobre um enum dentro do
   `Controlador`. Rejeitada porque cada política nova obrigaria a abrir e
   recompilar a classe que orquestra o ciclo, e porque a histerese precisa de
   estado próprio, que não cabe num `if`.
3. **Quem participa e quem é dono de quem?** `Politica` é a interface;
   `PoliticaHisterese` e `PoliticaProporcional` são as concretas; `Controlador`
   é o contexto e é **dono** da política (`std::unique_ptr`, injetada no
   construtor); `criarPolitica` é a montagem.
4. **Qual teste prova?** `autorais_politicas.cpp`: mesma entrada `{48; 25}` dá
   0 % pela histerese e 10 % pela proporcional. E `autorais_integracao.py`
   prova no sistema inteiro, com comandos diferentes no arquivo.
5. **O que não resolve?** Se só um número mudasse entre as duas políticas, isto
   seria exagero — bastaria uma classe configurável. A variação só se justifica
   porque os cálculos são estruturalmente diferentes.

### Command

1. **Que problema resolveu?** A atuação é pedida por um processo e aplicada por
   outro. Sem identidade, não há como saber se o pedido foi atendido.
2. **Alternativa mais simples?** Escrever só os dois percentuais, sem `id`.
   Rejeitada porque reler o mesmo arquivo renovaria a atuação para sempre, e
   não daria para distinguir "aplicou o meu" de "está com o anterior".
3. **Quem participa?** `ComandoAtuacao` é o comando; `EmissorComando` é o
   invocador; a **planta, em outro processo**, é o receptor;
   `EstadoControlador` é a memória que sobrevive ao fim do processo.
4. **Qual teste prova?** `autorais_comando.cpp` (não renova no mesmo ciclo,
   id maior que o pendente, reinício de sessão) e `autorais_integracao.py`
   (`test_comando_e_confirmado_no_ciclo_seguinte`).
5. **O que não resolve?** **Emitir não prova aplicação.** A fila é local, o
   receptor pode recusar, e a expiração conta ciclos, não segundos.

### Repository

1. **Que problema resolveu?** O histórico precisa ser persistido e consultado
   sem que a tela conheça SQL, e precisa ser testável sem abrir o Streamlit.
2. **Alternativa mais simples?** `sqlite3.connect` direto no `app.py`.
   Rejeitada porque a tela passaria a conhecer nomes de tabela e coluna, e
   nenhum teste de histórico rodaria sem subir a interface.
3. **Quem participa?** `RepositorioHistorico` é o contrato;
   `RepositorioMemoria` e `RepositorioSQLite` as implementações;
   `RegistroAquisicao` é a entidade; `app.py` é o cliente.
4. **Qual teste prova?** `verificar_contrato` roda **os mesmos** casos contra as
   duas implementações (`autorais_repositorio.py`). Se uma implementação nova
   passar por lá, pode substituir as outras.
5. **O que não resolve?** Identidade, transações e restrições continuam
   decisões de esquema — o padrão não as resolve. Um repositório genérico
   (`salvar(qualquer_coisa)`) perderia o sentido de domínio.

### Observer — e por que NÃO usamos

> Esta resposta vale ponto, porque mostra critério em vez de acúmulo de padrões.

"Avaliamos Observer para os alarmes e decidimos não usar. Três razões: há um
único destino estável para os alarmes, que é o `telemetria.json`, e nesse caso
uma chamada direta é mais clara; a notificação do Observer é síncrona e dentro
de um processo, e **não atravessa fronteira de processo**, que é exatamente onde
nossos alarmes precisam chegar; e o requisito de dois padrões já está atendido
por Strategy, Command e Repository, cada um com problema real. Se tivéssemos
dois reagentes no mesmo processo — digamos a telemetria e um log de eventos —
Observer passaria a fazer sentido, e aí a armadilha seria duplicar: um alarme
ativo por dez ciclos deve gerar **um** evento 'ativou', não dez."

---

## Parte 2 — Perguntas de contrato

**"Por que o timestamp não serve como chave de deduplicação?"**
Porque ciclos rápidos compartilham o mesmo segundo. A identidade é o par
`(sessao, ciclo)`, e é essa a chave primária composta da tabela.

**"Que evidência prova que a planta aplicou o comando id 7?"**
Duas coisas no `planta.json` **seguinte**: `ultimo_comando == 7` e os
`atuadores` com os valores que pedimos. Escrever o arquivo não prova nada:
prova que escrevemos, não que ela leu.

**"Por que a tela não escreve direto na planta?"**
Quebraria o escritor único — dois processos escrevendo no mesmo arquivo — e
passaria por cima da validação e dos limites que moram no controlador.

**"O que acontece se a planta reiniciar no meio da operação?"**
A sessão muda. O contrato diz que isso invalida ciclo e ids anteriores. Nosso
`EmissorComando` detecta `estado.sessao != aquisicao.sessao()`, zera a memória e
recomeça do id 1 (testado em `autorais_comando.cpp` e `autorais_integracao.py`).

**"E se o `controlador_estado.json` for apagado?"**
Nada trava. `carregar` nunca lança: devolve estado zerado, e o próximo id sai
de `max(ultimo_comando_da_planta, id_emitido) + 1`. A verdade sobre o último
comando aceito está na planta, não na nossa memória — ela é só um cache.

**"Por que escrita atômica, e como ela funciona?"**
Abrir o arquivo final para escrita apaga o conteúdo antigo antes de o novo
entrar, então um leitor pode pegar metade do documento. Gravamos em `.tmp` no
**mesmo diretório**, fechamos o arquivo, e só então `rename` sobre o destino.
O rename é atômico no sistema de arquivos: o leitor vê o antigo inteiro ou o
novo inteiro.

**"Qual a diferença entre o timeout de atuação e a obsolescência?"**
São dois prazos. O timeout é da **planta**: 5 **ciclos** sem id novo aceito e
ela zera os atuadores. A obsolescência é nossa: mais de 10 **segundos** de
idade do timestamp e emitimos `AQUISICAO_OBSOLETA`, e a tela marca o dado como
antigo. Um conta ciclos, o outro conta segundos.

**"Por que `erro_comando` preenchido não invalida a aquisição?"**
Porque ele fala do **comando anterior**, não da leitura. No primeiro ciclo a
planta sempre publica "arquivo de comando ausente", e aquela leitura é
perfeitamente válida. Tem um caso de teste só para isso em
`autorais_aquisicao.cpp`.

**"Por que `versao: 1.0` é recusado se 1.0 == 1?"**
Porque o contrato pede inteiro, e a própria planta recusa — ela usa
`type(valor) is not int`. Nosso `Json::eInteiro()` olha o **lexema**: se tem
ponto ou expoente, não é inteiro JSON. Mesmo motivo para recusar `true`, que em
Python valeria 1.

---

## Parte 3 — Perguntas de POO

**"Por que `Alarme` está num arquivo e `AvaliadorAlarmes` em outro?"**
Porque o tipo é dado do contrato da telemetria e o avaliador é regra. Enquanto
estavam juntos, `telemetria.hpp` incluía `alarmes.hpp` só para ter o tipo, e
publicar passava a depender de decidir. Descobrimos isso tentando compilar a
etapa 01 isolada: ela não compilava, porque a telemetria arrastava um módulo da
etapa 02. Hoje os dois dependem do tipo e nenhum depende do outro — é a direção
de dependência da aula de modularidade.

**"Onde está o encapsulamento?"**
`Medicao`: estado privado, consulta `const`, e a validação mora nas operações
que mudam o estado — tornar o membro privado só restringe acesso, não valida.
A invariante é "o valor está sempre dentro da faixa e é finito".

**"Por que `atualizar` devolve `bool` e o construtor lança?"**
No construtor não existe estado anterior para preservar, então falhar
interrompe. Numa atualização existe um valor válido anterior, e a recusa deve
mantê-lo — é a regra "leituras inválidas não viram medições novas". E numa
**falha de aquisição** lançamos, porque devolver zero seria ambíguo: zero é um
nível válido.

**"Onde está a composição?"**
`Controlador` *tem uma* `Politica`, *tem um* `AvaliadorAlarmes`, *tem um*
`EmissorComando` e *usa um* `Relogio`. Nada disso é herança.

**"Onde está o polimorfismo?"**
Em dois lugares, e só onde há substituição real: `Politica` → duas políticas, e
`RepositorioHistorico` → duas implementações. Não criamos hierarquia de
sensores, porque o enunciado diz que não é exigida e não haveria substituição.

**"Por que o contexto guarda `unique_ptr` e não uma referência?"**
Porque o `Controlador` é **dono** da política: ela é criada pela fábrica e vive
exatamente o tempo do controlador. Referência serviria se o dono fosse outro —
é o caso do `Relogio`, que é `const Relogio&` justamente porque vive fora.

**"Por que o `Relogio` existe?"**
Para o teste decidir que horas são. Sem isso, verificar obsolescência exigiria
esperar o tempo passar de verdade. `RelogioFixo(instante + 42)` testa idade de
42 segundos em microssegundos. É injeção de dependência.

**"A histerese guarda estado. Como isso funciona se o processo morre a cada ciclo?"**
Essa é a melhor pergunta do projeto, e a resposta é uma correção que fizemos.
Com `--uma-vez` o controlador morre a cada ciclo, então um objeto novo nascia
sem saber que a bomba estava ligada. A histerese degenerava num comparador:
ligava em 44,6 %, desligava em 46,5 %, ligava de novo — chaveando todo ciclo,
exatamente o que ela existe para evitar. Corrigimos persistindo a memória da
política em `controlador_estado.json`. A interface expõe
`memoria()`/`restaurarMemoria()` com uma `MemoriaPolitica`
(`map<string,double>`), para a política continuar sem conhecer JSON nem
arquivo. E o `Controlador` só restaura se o nome da política no estado for o da
política ativa, para trocar `--politica` não injetar memória alheia.

**"Por que a política recebe `EstadoProcesso` e não `Aquisicao`?"**
Para a política não conhecer JSON, arquivo nem sessão. A entrada dela é "duas
leituras já validadas", e a saída é "uma decisão". É o que torna o teste dela
dois números e uma comparação.

**"Onde o SOLID aparece?"**
Responsabilidade única: a regra de alarme mora só no `AvaliadorAlarmes` — o
exemplo da aula era o limite de 80 % duplicado em três sistemas, e mudar para
85 % atualizar só um. Aberto/fechado: política nova não muda o `Controlador`.
Inversão de dependência: o `Controlador` depende de `Politica` e `Relogio`,
abstrações, não de implementações.

---

## Parte 4 — Perguntas de persistência e tela

**"Por que o banco tem uma variável de ambiente própria?"**
Porque descobrimos, executando no ambiente real, que o SQLite falha com
`disk I/O error` numa pasta do Windows montada no Linux — ele precisa de
travamento de arquivo que a montagem não oferece, enquanto os JSON do contrato
gravam normalmente. A pasta de dados é o contrato de integração entre os três
processos; o banco é implantação. Separá-los não foi estética, foi necessidade.
E a tela passou a mostrar o erro com a instrução do conserto em vez de quebrar.

**"Nenhum teste pegou isso?"**
Não, e o motivo é instrutivo: os testes de SQLite usam diretório temporário, que
fica no sistema de arquivos nativo. A falha só aparece com o caminho real. O
**tratamento** do erro tem teste; o gatilho específico da montagem é verificado à
mão e está declarado como lacuna na matriz.

**"Por que o Streamlit duplicaria registro, e onde está a proteção?"**
Porque ele reexecuta o script inteiro a cada interação — cada clique roda o
`main()` outra vez. A proteção está **no banco**: chave primária
`(sessao, ciclo)` com `ON CONFLICT DO NOTHING`. `session_state` e cache ajudam
a exibição, mas não substituem a chave.

**"Por que repetição idêntica devolve `False` e repetição com outro valor
levanta erro?"**
Repetir a mesma aquisição é inofensivo: a tela só atualizou. Repetir a chave
com conteúdo diferente significa que alguém está produzindo dois valores para o
mesmo ciclo — isso é defeito, e defeito deve aparecer em vez de ser engolido.

**"Por que valores por `?` e não f-string no SQL?"**
Porque f-string quebra com apóstrofo no dado e abre injeção de SQL.

**"Por que a tela revalida a telemetria se vocês mesmos a escreveram?"**
Porque quem consome um arquivo não sabe quem o escreveu nem quando. Pode ser um
snapshot velho, de outra versão, ou editado à mão. Validar na borda é o que
impede o erro de entrar no banco.

**"Trocar SQLite por outro armazenamento exigiria mudar a tela?"**
Não. A tela só conhece `salvar` e `listar`. Trocaríamos a implementação do
contrato e passaríamos a outra para o cliente — é o que o `verificar_contrato`
garante que é possível.

---

## Parte 5 — Exercício obrigatório: mudar e prever

> O enunciado diz: *"cada integrante deve conseguir alterar um pequeno
> comportamento e prever seu efeito em teste durante a defesa"*. **Treine
> estes cinco antes.** Faça a mudança, diga qual teste quebra e com que
> mensagem, rode, e desfaça.

| # | Mudança | Arquivo | Teste que quebra | Mensagem exata |
|---|---|---|---|---|
| 1 | `nivelAlto = 90.0` → `85.0` | `controlador/alarmes.hpp` | `autorais_alarmes` | `limite padrao de nivel deveria ser 90, como o README diz` |
| 2 | `nivel->valor() >= limites_.nivelAlto` → `>` | `controlador/alarmes.cpp` | `autorais_alarmes` | `nivel exatamente no limite deveria disparar` |
| 3 | ganho da fábrica `5.0` → `10.0` | `controlador/politicas.cpp` | `autorais_politicas` | `fabrica: proporcional com alvo 50 e ganho 5 deveria dar 50% em nivel 40` |
| 4 | apagar a guarda `if (estado.cicloProcessado == aquisicao.ciclo())` | `controlador/comando.cpp` | `autorais_comando` **e o teste do docente** `test_mesmo_ciclo_nao_gera_novo_comando` | `mesmo ciclo nao deveria gerar comando novo`, e o do docente mostra `'id': 2 != 'id': 1` |
| 5 | apagar `ON CONFLICT (sessao, ciclo) DO NOTHING` | `supervisor/repositorio.py` | `autorais_repositorio` e `autorais_integracao` | `sqlite3.IntegrityError: UNIQUE constraint failed: aquisicoes.sessao, aquisicoes.ciclo` |

| 6 | em `controlador.cpp`, apagar o `politica_->restaurarMemoria(...)` | `controlador/controlador.cpp` | `autorais_integracao` | `a banda morta deveria limitar o chaveamento, houve N trocas em 14 ciclos` |

> As seis mensagens acima foram conferidas rodando a suíte com cada mudança
> aplicada e depois desfeita. Se a sua saída for diferente, você mudou outra
> coisa.

**O exercício 1 vale uma história.** Quando escrevemos o guia, essa mudança
**não quebrava nada**: o teste de alarme configurava os limites explicitamente,
então o valor padrão de produção — o que o README documenta — não era verificado
por teste nenhum. Era uma lacuna real: alguém poderia mudar o limite de 90 % e a
documentação passaria a mentir em silêncio. Acrescentamos o caso que fixa os
padrões, e o mesmo foi feito para os parâmetros que a fábrica de políticas
configura. Se o professor perguntar como vocês encontraram uma lacuna de teste,
esta é a resposta: tentando quebrar o próprio código e vendo que nada reclamou.

**O exercício 6 vale outra.** Ao rodar o sistema de verdade por 12 ciclos,
vimos no log a bomba ligar, desligar e ligar de novo em ciclos consecutivos —
o oposto do que a histerese promete. A causa era o processo morrer a cada
ciclo e levar a memória da política com ele. Hoje existe um teste que roda 14
ciclos e exige no máximo duas trocas de estado. Se o professor perguntar o que
vocês aprenderam no trabalho, esta é uma boa resposta: **o teste de unidade da
política passava, porque dentro de um processo a memória funcionava; só o teste
de integração, com o executável real, mostrou o problema.**

Comando para rodar depois de cada mudança:

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
```

**Treine também o inverso:** o professor pode pedir "faça o alarme de nível
disparar em 85 %". Você deve saber que a mudança é **uma linha** em
`LimitesAlarme` (ou o parâmetro `--limite-obsolescencia`, no caso da idade), e
que o teste de fronteira precisa ser atualizado junto — porque o teste
documenta a regra escolhida.

---

## Parte 6 — Roteiro da demonstração (10 a 12 minutos)

Prepare três terminais abertos **antes** de entrar. Ensaie com cronômetro.

```bash
# Terminal 1
make planta

# Terminal 2
./build/controlador --dados dados --intervalo 1

# Terminal 3
make supervisor PYTHON=.venv/bin/python
```

| # | Mostrar | Como | Fala |
|---|---|---|---|
| 1 | Estado inicial | tela aberta, nível perto de 50 % | "três processos, comunicação por arquivo" |
| 2 | Uma ação e sua confirmação | terminal 2: `pedido id=N`, depois `confirmado id=N` | "emitir não prova aplicação; a confirmação vem do próximo planta.json" |
| 3 | Mudança das leituras | deixe o nível cair até 45 % e a bomba ligar | "a histerese ligou no limite inferior; o nível sobe a seguir" |
| 3b | **A banda morta** | deixe rodar até o nível passar de 55 % e a bomba desligar | "ela ficou ligada o tempo todo entre 45 e 55: um chaveamento, não um por ciclo. A memória está em `controlador_estado.json`" |
| 4 | As duas políticas | Ctrl+C no terminal 2 e `--politica proporcional` | "mesma aquisição, decisão diferente; a telemetria registra qual política" |
| 5 | Um alarme | `--limite-obsolescencia 2` e pare a planta | "`AQUISICAO_OBSOLETA`; a tela marca o dado como antigo" |
| 6 | **Falha com recuperação** | `echo "{" > dados/planta.json` | "saída diferente de zero, diagnóstico no stderr, e o snapshot anterior intacto" — e reinicie a planta para mostrar a recuperação |
| 7 | Histórico após reiniciar a tela | Ctrl+C no terminal 3 e `make supervisor` de novo | "o histórico está no SQLite, não na memória do processo" |
| 8 | Não duplicação | clique várias vezes na tela e mostre a contagem | "a chave primária é o par sessão+ciclo" |
| 9 | CSV | botão de download | "exporta os dados consultados" |
| 10 | **Testes rodando** | `make test ETAPA=03 PYTHON=.venv/bin/python` | **nomeie seus testes na saída e diga o que cada um verifica** |
| 11 | Cobertura | abra `build/relatorios/cpp/index.html` | "90,4 % de linhas; `main.cpp` em 63 % porque os testes usam `--uma-vez`" — e aponte **uma lacuna da matriz** |

Comandos úteis durante a demo:

```bash
python3 tools/inspecionar.py --dados dados        # ver os arquivos
python3 -m json.tool dados/telemetria.json        # telemetria legível
sqlite3 dados/historico.sqlite3 "SELECT COUNT(*) FROM aquisicoes;"
```

---

## Parte 7 — O que você NÃO deve dizer

| Não diga | Diga |
|---|---|
| "usei Strategy para desacoplar" | "precisava de duas políticas com cálculo diferente, e o controlador não podia conhecer as duas" |
| "a cobertura está em 88 %, está bom" | "88 % de linhas; a lacuna maior é o `main.cpp`, porque os testes usam `--uma-vez`; está justificada na matriz" |
| "o comando foi enviado, então foi aplicado" | "o comando foi emitido; a confirmação aparece no próximo `planta.json`" |
| "usei os padrões que o trabalho pedia" | "usei três, e descartei o Observer por estas três razões" |
| "o Streamlit guarda o estado" | "o estado está no SQLite; o Streamlit reexecuta o script a cada interação" |
| (silêncio sobre limitações) | "o histórico não é sem perdas, porque snapshots perdem ciclos quando o consumidor é mais lento" |

Se você não souber uma resposta, diga que não sabe e mostre onde no código iria
procurar. Isso vale mais que um chute, porque o que está sendo avaliado é
domínio, e domínio inclui saber onde olhar.
