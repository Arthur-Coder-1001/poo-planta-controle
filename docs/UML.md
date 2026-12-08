# Diagrama de classes

Somente as classes escritas pela equipe. A planta fornecida aparece como ator
externo, não como classe nossa.

## Controlador (C++)

```mermaid
classDiagram
    class Politica {
        <<interface>>
        +~Politica()
        +nome() string
        +decidir(EstadoProcesso) Atuacao
    }
    class PoliticaHisterese {
        -nivelLiga_ double
        -nivelDesliga_ double
        -temperaturaLiga_ double
        -temperaturaDesliga_ double
        -bombaLigada_ bool
        -aquecedorLigado_ bool
        +decidir(EstadoProcesso) Atuacao
    }
    class PoliticaProporcional {
        -alvoNivel_ double
        -alvoTemperatura_ double
        -ganho_ double
        +decidir(EstadoProcesso) Atuacao
    }
    class EstadoProcesso {
        +nivel double
        +temperatura double
    }
    class Atuacao {
        +bomba double
        +aquecedor double
    }

    class Controlador {
        -politica_ unique_ptr~Politica~
        -avaliador_ AvaliadorAlarmes
        -relogio_ Relogio&
        -caminhos_ Caminhos
        -emissor_ EmissorComando
        +executarCiclo() ResultadoCiclo
    }

    class Aquisicao {
        -sessao_ string
        -ciclo_ long long
        -timestamp_ string
        -leituras_ vector~Medicao~
        -ultimoComando_ long long
        -origem_ Json
        +validar(Json) Aquisicao$
        +porTipo(string) Medicao*
        +idadeEmSegundos(Relogio) int64
    }
    class Medicao {
        -tag_ string
        -tipo_ string
        -unidade_ string
        -faixa_ Faixa
        -valor_ double
        +atualizar(double) bool
        +valor() double
    }
    class Faixa {
        +minimo double
        +maximo double
        +contem(double) bool
    }

    class ComandoAtuacao {
        -id_ long long
        -sessao_ string
        -bomba_ double
        -aquecedor_ double
        +paraJson() Json
    }
    class EmissorComando {
        -caminhoComando_ string
        -caminhoEstado_ string
        +emitir(Aquisicao, Atuacao, EstadoControlador) optional~AtuacaoSolicitada~
    }
    class EstadoControlador {
        +sessao string
        +cicloProcessado long long
        +idEmitido long long
        +idAguardado long long
        +carregar(string) EstadoControlador$
        +salvar(string)
    }

    class AvaliadorAlarmes {
        -limites_ LimitesAlarme
        +avaliar(Aquisicao, int64) vector~Alarme~
    }
    class Alarme {
        <<alarme.hpp>>
        +codigo string
        +mensagem string
        +severidade string
    }
    class LimitesAlarme {
        +nivelAlto double
        +temperaturaAlta double
        +idadeMaximaSegundos int64
    }

    class Relogio {
        <<interface>>
        +agoraEmSegundos() int64
    }
    class RelogioSistema
    class RelogioFixo {
        -instante_ int64
    }

    class Json {
        -tipo_ Tipo
        -texto_ string
        -itens_ vector~Json~
        -campos_ vector~Campo~
        +analisar(string) Json$
        +serializar() string
        +eInteiro() bool
        +lexema() string
    }

    Politica <|.. PoliticaHisterese
    Politica <|.. PoliticaProporcional
    Relogio <|.. RelogioSistema
    Relogio <|.. RelogioFixo

    Controlador *-- Politica : tem uma
    Controlador *-- AvaliadorAlarmes : tem um
    Controlador *-- EmissorComando : tem um
    Controlador ..> Relogio : usa
    Controlador ..> Aquisicao : lê
    Politica ..> EstadoProcesso : recebe
    Politica ..> Atuacao : devolve

    Aquisicao *-- Medicao : tem muitas
    Aquisicao *-- Json : guarda a origem
    Medicao *-- Faixa

    EmissorComando ..> ComandoAtuacao : cria
    EmissorComando ..> EstadoControlador : atualiza
    ComandoAtuacao ..> Json : serializa

    AvaliadorAlarmes *-- LimitesAlarme
    AvaliadorAlarmes ..> Alarme : produz
    Controlador ..> Alarme : publica
```

## Supervisório (Python)

```mermaid
classDiagram
    class RepositorioHistorico {
        <<interface>>
        +salvar(RegistroAquisicao) bool
        +listar(sessao, limite) list
        +contar() int
        +sessoes() list
    }
    class RepositorioMemoria {
        -_registros dict
    }
    class RepositorioSQLite {
        -_caminho str
        -_conectar() Connection
    }
    class RegistroAquisicao {
        +sessao str
        +ciclo int
        +timestamp str
        +nivel float
        +temperatura float
        +bomba float
        +aquecedor float
        +ultimo_comando int
        +alarmes tuple
        +chave tuple
        +da_telemetria(dict) RegistroAquisicao$
        +__post_init__()
    }
    class app {
        <<módulo Streamlit>>
        +main()
    }

    RepositorioHistorico <|.. RepositorioMemoria
    RepositorioHistorico <|.. RepositorioSQLite
    RepositorioHistorico ..> RegistroAquisicao : guarda e devolve
    app ..> RepositorioHistorico : usa pelo contrato
    app ..> RegistroAquisicao : constrói da telemetria
```

## Fluxo entre os três processos

```mermaid
sequenceDiagram
    participant P as Planta (Python, fornecida)
    participant C as Controlador (C++)
    participant S as Supervisório (Streamlit)

    P->>P: calcula estado do ciclo N
    P->>C: dados/planta.json
    C->>C: Aquisicao::validar
    C->>C: Politica::decidir
    C->>P: dados/comando_planta.json (id = K)
    C->>S: dados/telemetria.json (+ alarmes)
    S->>S: RegistroAquisicao.da_telemetria
    S->>S: Repositorio.salvar (chave sessao+ciclo)
    P->>P: recebe id K, aplica e calcula ciclo N+1
    P->>C: planta.json com ultimo_comando = K
    C->>C: reconhece a CONFIRMAÇÃO
```

## Onde cada padrão aparece

| Padrão | Papel | Classe |
|---|---|---|
| Strategy | estratégia (interface) | `Politica` |
| Strategy | estratégias concretas | `PoliticaHisterese`, `PoliticaProporcional` |
| Strategy | contexto | `Controlador` |
| Strategy | montagem | `criarPolitica` |
| Command | comando | `ComandoAtuacao` |
| Command | invocador | `EmissorComando` |
| Command | receptor | a planta, em outro processo |
| Repository | contrato | `RepositorioHistorico` |
| Repository | implementações | `RepositorioMemoria`, `RepositorioSQLite` |
| Repository | entidade | `RegistroAquisicao` |
| Repository | cliente | `supervisor/app.py` |
