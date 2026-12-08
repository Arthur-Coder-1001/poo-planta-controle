#pragma once
#include <optional>
#include <string>

#include "aquisicao.hpp"
#include "json.hpp"
#include "politica.hpp"

namespace controlador {

// A solicitacao de atuacao representada como objeto: e o Command do padrao.
// O que o padrao ganha aqui: a solicitacao passa a ter identidade (o id), e
// identidade e o que permite reconhecer a confirmacao depois.
//
// O que o padrao NAO resolve, e precisa ser dito: emitir nao prova aplicacao.
// A confirmacao so aparece no proximo planta.json.
class ComandoAtuacao {
    long long id_;
    std::string sessao_;
    double bomba_;
    double aquecedor_;

public:
    // Lanca std::invalid_argument para id nao positivo, sessao vazia ou
    // atuacao fora de 0..100.
    ComandoAtuacao(long long id, std::string sessao, double bomba,
                   double aquecedor);

    long long id() const { return id_; }
    const std::string& sessao() const { return sessao_; }
    double bomba() const { return bomba_; }
    double aquecedor() const { return aquecedor_; }

    // Documento no formato de dados/comando_planta.json.
    Json paraJson() const;
};

// Confirmacao vista numa aquisicao: a planta aceitou o id que emitimos antes?
//
// Mora aqui, e nao na telemetria, porque confirmacao e um conceito da camada de
// comando -- a telemetria apenas PUBLICA o que esta camada apurou. A direcao da
// dependencia e publicacao -> dominio, nunca o contrario.
struct Confirmacao {
    bool confirmado = false;
    long long id = 0;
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
    std::string sessao;
    long long cicloProcessado = 0;
    long long idEmitido = 0;
    // Nome da politica a que a memoria pertence. Guardado junto para nao
    // restaurar estado de uma politica dentro de outra quando --politica muda.
    std::string nomePolitica;
    MemoriaPolitica memoriaPolitica;

    static EstadoControlador carregar(const std::string& caminho);
    void salvar(const std::string& caminho) const;
};

// Decide se ha comando novo a emitir e publica o arquivo.
class EmissorComando {
    std::string caminhoComando_;
    std::string caminhoEstado_;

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
