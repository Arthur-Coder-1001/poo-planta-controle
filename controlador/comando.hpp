// comando.hpp -- o PEDIDO de atuacao que o controlador envia a planta
// (padrao Command) e a memoria que impede pedidos repetidos.
//
// Onde entra no sistema: depois que a politica decide (ex.: bomba 100%,
// aquecedor 0%), o EmissorComando transforma a decisao num ComandoAtuacao com
// id e grava dados/comando_planta.json. A planta le esse arquivo no proximo
// ciclo e, se aceitar, devolve o id em "ultimo_comando" do planta.json.
//
// Regras do contrato (secao 3) que este modulo garante:
//   - no maximo UM comando novo por aquisicao (mesmo ciclo relido nao emite);
//   - id sempre maior que o ultimo_comando que a planta informou;
//   - sessao nova (planta reiniciada) descarta ciclo e ids antigos;
//   - "enviar nao e confirmar": a confirmacao so vem no proximo planta.json.

#pragma once
#include <optional>   // std::optional: "comando ou nada"
#include <string>

#include "aquisicao.hpp"
#include "json.hpp"
#include "politica.hpp"   // Atuacao e MemoriaPolitica

namespace controlador {

// A solicitacao de atuacao representada como objeto: e o Command do padrao.
// O que o padrao ganha aqui: a solicitacao passa a ter identidade (o id), e
// identidade e o que permite reconhecer a confirmacao depois.
//
// O que o padrao NAO resolve, e precisa ser dito: emitir nao prova aplicacao.
// A confirmacao so aparece no proximo planta.json.
class ComandoAtuacao {
    long long id_;          // identidade do pedido (1, 2, 3... dentro da sessao)
    std::string sessao_;    // sessao da planta a que o pedido se destina
    double bomba_;          // % pedido para a bomba
    double aquecedor_;      // % pedido para o aquecedor

public:
    // Lanca std::invalid_argument para id nao positivo, sessao vazia ou
    // atuacao fora de 0..100. Comando invalido nem chega a existir.
    ComandoAtuacao(long long id, std::string sessao, double bomba,
                   double aquecedor);

    long long id() const { return id_; }
    const std::string& sessao() const { return sessao_; }
    double bomba() const { return bomba_; }
    double aquecedor() const { return aquecedor_; }

    // Documento no formato de dados/comando_planta.json.
    // Ex.: {"versao": 1, "sessao": "...", "id": 3,
    //       "atuadores": {"bomba": 100.0, "aquecedor": 0.0}}
    Json paraJson() const;
};

// Confirmacao vista numa aquisicao: a planta aceitou o id que emitimos antes?
//
// Mora aqui, e nao na telemetria, porque confirmacao e um conceito da camada de
// comando -- a telemetria apenas PUBLICA o que esta camada apurou. A direcao da
// dependencia e publicacao -> dominio, nunca o contrario.
struct Confirmacao {
    bool confirmado = false;   // true quando ultimo_comando == id que emitimos
    long long id = 0;          // id confirmado (0 = nenhum)
};

// Memoria do controlador entre execucoes, em dados/controlador_estado.json.
//
// Necessaria porque o controlador roda com --uma-vez: o processo morre a cada
// ciclo. Sem esta memoria ele nao saberia que ja tratou o ciclo atual e
// emitiria um comando novo a cada releitura do mesmo arquivo.
//
// E um cache, nao a verdade: se o arquivo faltar ou estiver corrompido, o
// controlador recomeca a partir do ultimo_comando que a propria planta
// informa. Por isso carregar() nunca lanca.
struct EstadoControlador {
    std::string sessao;              // sessao da planta da ultima aquisicao tratada
    long long cicloProcessado = 0;   // ultimo ciclo tratado (evita comando repetido)
    long long idEmitido = 0;         // ultimo id gravado em comando_planta.json
    // id que estava pendente quando cicloProcessado foi tratado (o que aquela
    // aquisicao podia confirmar). Numa releitura do mesmo ciclo a confirmacao
    // e conferida contra ele, e nao contra o id que acabou de ser emitido.
    long long idAguardado = 0;
    // Nome da politica a que a memoria pertence. Guardado junto para nao
    // restaurar estado de uma politica dentro de outra quando --politica muda.
    std::string nomePolitica;
    MemoriaPolitica memoriaPolitica;   // ex.: {"bomba_ligada": 1}

    static EstadoControlador carregar(const std::string& caminho);
    void salvar(const std::string& caminho) const;
};

// Decide se ha comando novo a emitir e publica o arquivo.
// E o unico escritor de comando_planta.json e de controlador_estado.json.
class EmissorComando {
    std::string caminhoComando_;   // dados/comando_planta.json
    std::string caminhoEstado_;    // dados/controlador_estado.json

public:
    EmissorComando(std::string caminhoComando, std::string caminhoEstado);

    // Regras aplicadas, em ordem:
    //  1. sessao diferente da memoria  -> descarta ciclo e ids antigos;
    //  2. ciclo ja processado          -> nao emite nada (nullopt);
    //  3. id novo = maior entre o que a planta confirmou e o que emitimos, +1;
    //  4. grava o comando e so depois atualiza a memoria.
    //
    // Devolve o comando emitido, ou nullopt quando nada foi emitido. Devolver
    // o proprio ComandoAtuacao -- e nao uma struct moldada para a saida --
    // mantem o emissor independente de como a telemetria publica o dado.
    std::optional<ComandoAtuacao> emitir(const Aquisicao& aquisicao,
                                         const Atuacao& atuacao,
                                         EstadoControlador& estado);
};

}  // namespace controlador
