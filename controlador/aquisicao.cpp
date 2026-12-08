#include "aquisicao.hpp"

#include <cmath>
#include <utility>

#include "arquivo.hpp"

namespace controlador {
namespace {

// Grandezas esperadas no cenario do tanque. Acrescentar uma grandeza e
// acrescentar uma linha aqui: a regra de validacao nao muda.
struct GrandezaEsperada {
    const char* tipo;
    const char* unidade;
    Faixa faixa;
};

const GrandezaEsperada kGrandezas[] = {
    {"nivel", "%", Faixa{0.0, 100.0}},
    {"temperatura", "C", Faixa{0.0, 100.0}},
};

const GrandezaEsperada* procurarGrandeza(const std::string& tipo) {
    for (const GrandezaEsperada& grandeza : kGrandezas) {
        if (tipo == grandeza.tipo) {
            return &grandeza;
        }
    }
    return nullptr;
}

// Encapsula "este campo tem que ser texto nao vazio" para o erro sair com o
// nome do campo, que e o que ajuda a depurar.
std::string textoObrigatorio(const Json& objeto, const std::string& chave) {
    const Json& campo = objeto.em(chave);
    if (!campo.eTexto() || campo.comoTexto().empty()) {
        throw FalhaAquisicao("campo '" + chave + "' deve ser texto nao vazio");
    }
    return campo.comoTexto();
}

long long inteiroObrigatorio(const Json& objeto, const std::string& chave) {
    const Json& campo = objeto.em(chave);
    // eInteiro() recusa 1.0 e true: o contrato pede inteiro, nao "parece um".
    if (!campo.eInteiro()) {
        throw FalhaAquisicao("campo '" + chave + "' deve ser inteiro JSON");
    }
    return campo.comoInteiro();
}

double atuacaoObrigatoria(const Json& atuadores, const std::string& chave) {
    const Json& campo = atuadores.em(chave);
    if (!campo.eNumero()) {
        throw FalhaAquisicao("atuador '" + chave + "' deve ser numero");
    }
    const double valor = campo.comoNumero();
    if (!std::isfinite(valor) || valor < 0.0 || valor > 100.0) {
        throw FalhaAquisicao("atuador '" + chave + "' fora de 0..100");
    }
    return valor;
}

std::optional<std::string> textoOuNulo(const Json& objeto, const std::string& chave) {
    const Json& campo = objeto.em(chave);
    if (campo.eNulo()) {
        return std::nullopt;
    }
    if (!campo.eTexto()) {
        throw FalhaAquisicao("campo '" + chave + "' deve ser texto ou null");
    }
    return campo.comoTexto();
}

Medicao validarLeitura(const Json& leitura) {
    if (!leitura.eObjeto()) {
        throw FalhaAquisicao("cada leitura deve ser objeto JSON");
    }
    const std::string tag = textoObrigatorio(leitura, "tag");
    const std::string tipo = textoObrigatorio(leitura, "tipo");
    const std::string unidade = textoObrigatorio(leitura, "unidade");
    const std::string status = textoObrigatorio(leitura, "status");
    const GrandezaEsperada* esperada = procurarGrandeza(tipo);
    if (esperada == nullptr) {
        throw FalhaAquisicao("tipo de grandeza desconhecido: " + tipo);
    }
    if (unidade != esperada->unidade) {
        throw FalhaAquisicao("unidade incompativel para " + tipo + ": esperava " +
                             esperada->unidade + " e recebeu " + unidade);
    }
    const Json& valor = leitura.em("valor");
    if (!valor.eNumero()) {
        throw FalhaAquisicao("valor da tag " + tag + " deve ser numero");
    }
    try {
        // O construtor da Medicao aplica a invariante de faixa.
        return Medicao(tag, tipo, unidade, status, esperada->faixa,
                       valor.comoNumero());
    } catch (const std::invalid_argument& erro) {
        throw FalhaAquisicao(std::string("leitura recusada: ") + erro.what());
    }
}

}  // namespace

Aquisicao Aquisicao::montar(const Json& documento) {
    if (!documento.eObjeto()) {
        throw FalhaAquisicao("aquisicao deve ser um objeto JSON");
    }
    Aquisicao aquisicao;
    aquisicao.versao_ = inteiroObrigatorio(documento, "versao");
    if (aquisicao.versao_ != 1) {
        throw FalhaAquisicao("versao do contrato nao suportada: " +
                             std::to_string(aquisicao.versao_));
    }
    aquisicao.sessao_ = textoObrigatorio(documento, "sessao");
    aquisicao.ciclo_ = inteiroObrigatorio(documento, "ciclo");
    if (aquisicao.ciclo_ <= 0) {
        throw FalhaAquisicao("ciclo deve ser inteiro positivo");
    }
    aquisicao.timestamp_ = textoObrigatorio(documento, "timestamp");
    // Valida o formato agora: se o timestamp estiver torto, a idade calculada
    // depois seria silenciosamente errada.
    try {
        (void)interpretarInstanteUtc(aquisicao.timestamp_);
    } catch (const std::invalid_argument& erro) {
        throw FalhaAquisicao(erro.what());
    }

    const Json& leituras = documento.em("leituras");
    if (!leituras.eVetor() || leituras.itens().empty()) {
        throw FalhaAquisicao("leituras deve ser vetor nao vazio");
    }
    for (const Json& leitura : leituras.itens()) {
        aquisicao.leituras_.push_back(validarLeitura(leitura));
    }

    const Json& atuadores = documento.em("atuadores");
    if (!atuadores.eObjeto() || atuadores.campos().size() != 2) {
        throw FalhaAquisicao("atuadores deve conter somente bomba e aquecedor");
    }
    aquisicao.bomba_ = atuacaoObrigatoria(atuadores, "bomba");
    aquisicao.aquecedor_ = atuacaoObrigatoria(atuadores, "aquecedor");

    aquisicao.ultimoComando_ = inteiroObrigatorio(documento, "ultimo_comando");
    if (aquisicao.ultimoComando_ < 0) {
        throw FalhaAquisicao("ultimo_comando nao pode ser negativo");
    }
    // erro_comando descreve um problema do COMANDO anterior, nao da aquisicao:
    // vir preenchido nao invalida a leitura.
    aquisicao.erroComando_ = textoOuNulo(documento, "erro_comando");
    aquisicao.motivoSeguro_ = textoOuNulo(documento, "motivo_seguro");
    aquisicao.origem_ = documento;

    // O requisito pede ao menos duas grandezas adquiridas. Exigir as duas aqui
    // faz o documento incompleto falhar na borda do sistema, e nao la dentro,
    // quando a politica tentasse usar um valor que nunca chegou.
    if (aquisicao.porTipo("nivel") == nullptr ||
        aquisicao.porTipo("temperatura") == nullptr) {
        throw FalhaAquisicao("aquisicao precisa conter nivel e temperatura");
    }
    return aquisicao;
}

Aquisicao Aquisicao::validar(const Json& documento) {
    try {
        return montar(documento);
    } catch (const ErroJson& erro) {
        // Campo ausente ou tipo errado: o texto e JSON, mas o envelope nao
        // cumpre o contrato. Quem chama precisa de um diagnostico so.
        throw FalhaAquisicao(std::string("aquisicao fora do contrato: ") +
                             erro.what());
    }
}

const Medicao* Aquisicao::porTipo(const std::string& tipo) const {
    for (const Medicao& medicao : leituras_) {
        if (medicao.tipo() == tipo) {
            return &medicao;
        }
    }
    return nullptr;
}

std::int64_t Aquisicao::instanteEmSegundos() const {
    return interpretarInstanteUtc(timestamp_);
}

std::int64_t Aquisicao::idadeEmSegundos(const Relogio& relogio) const {
    return relogio.agoraEmSegundos() - instanteEmSegundos();
}

Aquisicao lerAquisicao(const std::string& caminho) {
    const std::string texto = lerTexto(caminho);
    return Aquisicao::validar(Json::analisar(texto));
}

}  // namespace controlador
