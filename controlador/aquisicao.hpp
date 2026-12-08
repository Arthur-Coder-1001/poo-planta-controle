// aquisicao.hpp -- a PORTA DE ENTRADA do controlador.
//
// Onde entra no sistema: a cada ciclo a planta grava dados/planta.json. O
// controlador le esse arquivo e, antes de usar qualquer numero, passa o
// documento inteiro por Aquisicao::validar(). So sai daqui um objeto
// Aquisicao que cumpre docs/CONTRATO.md (secao 2); qualquer coisa fora do
// contrato vira excecao e o ciclo nao e processado.
//
// Por que validar tudo na borda: e o que o contrato manda ("os clientes devem
// validar forma, tipos, unidades e significado antes de usar os dados") e o
// que o capitulo 10 ensina: dado ruim e barrado na entrada, e la dentro a
// politica, os alarmes e a telemetria podem confiar no que recebem.

#pragma once
#include <cstdint>    // std::int64_t (segundos desde 1970)
#include <optional>   // std::optional: "texto ou nada" (null no JSON)
#include <string>
#include <vector>

#include "json.hpp"      // Json: o documento ja analisado
#include "medicao.hpp"   // Medicao: cada leitura vira uma
#include "relogio.hpp"   // Relogio: para calcular a idade da aquisicao

namespace controlador {

// A aquisicao nao pode ser aceita: arquivo ilegivel, JSON fora do contrato,
// tipo ou unidade incompativel. Diferente de uma simples recusa de valor,
// aqui nao existe leitura nenhuma, e devolver um numero seria ambiguo
// (capitulo 10: "retornar zero seria ambiguo").
//
// Herda de std::runtime_error: quem chama pode capturar pelo tipo especifico
// (FalhaAquisicao) ou pelo tipo geral, e what() traz a mensagem do problema.
class FalhaAquisicao : public std::runtime_error {
public:
    // "explicit" impede conversao automatica de string em excecao.
    explicit FalhaAquisicao(const std::string& mensagem)
        : std::runtime_error(mensagem) {}
};

// Envelope validado de dados/planta.json. Guarda tambem o documento de origem
// para a telemetria poder preservar os campos exatamente como vieram.
//
// Cada atributo corresponde a um campo do contrato. Todos sao privados e so
// tem getter (sem setter): depois de validada, a aquisicao nao muda mais.
// Ela e um retrato de um ciclo da planta, e retrato nao se edita.
class Aquisicao {
    long long versao_ = 1;                       // "versao": sempre 1
    std::string sessao_;                         // "sessao": muda a cada inicio da planta
    long long ciclo_ = 0;                        // "ciclo": identidade da aquisicao na sessao
    std::string timestamp_;                      // "timestamp": AAAA-MM-DDTHH:MM:SSZ (UTC)
    std::vector<Medicao> leituras_;              // "leituras": uma Medicao por instrumento
    double bomba_ = 0;                           // "atuadores.bomba": % aplicado de fato
    double aquecedor_ = 0;                       // "atuadores.aquecedor": % aplicado de fato
    long long ultimoComando_ = 0;                // "ultimo_comando": maior id que a planta aceitou
    std::optional<std::string> erroComando_;     // "erro_comando": texto ou null
    std::optional<std::string> motivoSeguro_;    // "motivo_seguro": texto ou null
    Json origem_;                                // o documento inteiro, como chegou

public:
    // Construtor padrao: so existe para montar() preencher campo a campo.
    // Ele e usado apenas dentro da propria classe, antes da validacao terminar.
    Aquisicao() = default;

    // Valida o documento e constroi a aquisicao.
    //
    // Lanca sempre FalhaAquisicao. Qualquer problema de forma do documento
    // (campo ausente, tipo errado) e traduzido para FalhaAquisicao aqui, para
    // que as tres causas fiquem separadas e cada uma diga o que de fato houve:
    //   ErroArquivo     -> o arquivo nao pode ser lido
    //   ErroJson        -> o texto nao e JSON valido
    //   FalhaAquisicao  -> e JSON valido, mas nao cumpre o contrato
    //
    // E "static" porque nao precisa de um objeto pronto para ser chamada: ela
    // e justamente a fabrica que cria o objeto valido.
    static Aquisicao validar(const Json& documento);

    // Getters: so leitura. Os "const" do fim prometem nao mudar o objeto.
    long long versao() const { return versao_; }
    const std::string& sessao() const { return sessao_; }
    long long ciclo() const { return ciclo_; }
    const std::string& timestamp() const { return timestamp_; }
    const std::vector<Medicao>& leituras() const { return leituras_; }
    double bomba() const { return bomba_; }
    double aquecedor() const { return aquecedor_; }
    long long ultimoComando() const { return ultimoComando_; }
    const std::optional<std::string>& erroComando() const { return erroComando_; }
    const std::optional<std::string>& motivoSeguro() const { return motivoSeguro_; }
    const Json& origem() const { return origem_; }

private:
    // Faz a validacao campo a campo. Pode lancar ErroJson ao acessar campos;
    // validar() traduz para FalhaAquisicao.
    static Aquisicao montar(const Json& documento);

public:

    // Procura a leitura de uma grandeza ("nivel" ou "temperatura").
    // Devolve nullptr quando o tipo pedido nao esta na aquisicao. Como a
    // validacao nao deixa passar duas leituras do mesmo tipo, a resposta e
    // sempre unica: nao existe "qual das duas vale?".
    const Medicao* porTipo(const std::string& tipo) const;

    // O timestamp convertido para segundos desde 1970 (UTC).
    std::int64_t instanteEmSegundos() const;
    // Idade em segundos. Negativa significa timestamp no futuro (relogios
    // dessincronizados); quem usa decide como tratar.
    //
    // Recebe o Relogio por referencia a abstracao (inversao de dependencia):
    // em producao e o relogio do sistema; nos testes e um RelogioFixo, e a
    // idade pode ser testada sem esperar o tempo passar de verdade.
    std::int64_t idadeEmSegundos(const Relogio& relogio) const;
};

// Le e valida dados/planta.json. Lanca ErroArquivo, ErroJson ou
// FalhaAquisicao: as tres sao std::runtime_error e carregam o diagnostico.
Aquisicao lerAquisicao(const std::string& caminho);

}  // namespace controlador
