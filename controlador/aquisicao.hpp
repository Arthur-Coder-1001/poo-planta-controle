#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"
#include "medicao.hpp"
#include "relogio.hpp"

namespace controlador {

// A aquisicao nao pode ser aceita: arquivo ilegivel, JSON fora do contrato,
// tipo ou unidade incompativel. Diferente de uma simples recusa de valor,
// aqui nao existe leitura nenhuma, e devolver um numero seria ambiguo
// (capitulo 10: "retornar zero seria ambiguo").
class FalhaAquisicao : public std::runtime_error {
public:
    explicit FalhaAquisicao(const std::string& mensagem)
        : std::runtime_error(mensagem) {}
};

// Envelope validado de dados/planta.json. Guarda tambem o documento de origem
// para a telemetria poder preservar os campos exatamente como vieram.
class Aquisicao {
    long long versao_ = 1;
    std::string sessao_;
    long long ciclo_ = 0;
    std::string timestamp_;
    std::vector<Medicao> leituras_;
    double bomba_ = 0;
    double aquecedor_ = 0;
    long long ultimoComando_ = 0;
    std::optional<std::string> erroComando_;
    std::optional<std::string> motivoSeguro_;
    Json origem_;

public:
    Aquisicao() = default;

    // Valida o documento e constroi a aquisicao.
    //
    // Lanca sempre FalhaAquisicao. Qualquer problema de forma do documento
    // (campo ausente, tipo errado) e traduzido para FalhaAquisicao aqui, para
    // que as tres causas fiquem separadas e cada uma diga o que de fato houve:
    //   ErroArquivo     -> o arquivo nao pode ser lido
    //   ErroJson        -> o texto nao e JSON valido
    //   FalhaAquisicao  -> e JSON valido, mas nao cumpre o contrato
    static Aquisicao validar(const Json& documento);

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

    // Devolve nullptr quando o tipo pedido nao esta na aquisicao.
    const Medicao* porTipo(const std::string& tipo) const;

    std::int64_t instanteEmSegundos() const;
    // Idade em segundos. Negativa significa timestamp no futuro (relogios
    // dessincronizados); quem usa decide como tratar.
    std::int64_t idadeEmSegundos(const Relogio& relogio) const;
};

// Le e valida dados/planta.json. Lanca ErroArquivo, ErroJson ou
// FalhaAquisicao: as tres sao std::runtime_error e carregam o diagnostico.
Aquisicao lerAquisicao(const std::string& caminho);

}  // namespace controlador
