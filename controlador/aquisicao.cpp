// aquisicao.cpp -- regras de validacao de dados/planta.json.
//
// Leitura recomendada de baixo para cima: lerAquisicao() le o arquivo,
// validar() traduz os erros, montar() confere o documento campo a campo e as
// funcoes auxiliares do namespace anonimo cuidam de um campo cada.

#include "aquisicao.hpp"

#include <cmath>     // std::isfinite: recusa NaN e infinito
#include <utility>

#include "arquivo.hpp"   // lerTexto

namespace controlador {
// Namespace anonimo: tudo aqui dentro so e visivel neste .cpp. Sao detalhes
// de implementacao, nao fazem parte da interface publica da Aquisicao.
namespace {

// Grandezas esperadas no cenario do tanque. Acrescentar uma grandeza e
// acrescentar uma linha aqui: a regra de validacao nao muda.
struct GrandezaEsperada {
    const char* tipo;      // valor do campo "tipo" na leitura
    const char* unidade;   // unica unidade aceita para esse tipo
    Faixa faixa;           // faixa valida (contrato: 0 a 100 nos dois casos)
};

// A tabela das grandezas que o controlador conhece (contrato, secao 2:
// "Nivel usa % e temperatura usa C; na planta inicial, ambos estao em [0,100]").
const GrandezaEsperada kGrandezas[] = {
    {"nivel", "%", Faixa{0.0, 100.0}},
    {"temperatura", "C", Faixa{0.0, 100.0}},
};

// Procura o tipo na tabela. nullptr = grandeza desconhecida.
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
// objeto.em(chave) lanca ErroJson se o campo nao existir; validar() converte.
std::string textoObrigatorio(const Json& objeto, const std::string& chave) {
    const Json& campo = objeto.em(chave);
    if (!campo.eTexto() || campo.comoTexto().empty()) {
        throw FalhaAquisicao("campo '" + chave + "' deve ser texto nao vazio");
    }
    return campo.comoTexto();
}

// "Este campo tem que ser inteiro JSON" (versao, ciclo, ultimo_comando).
long long inteiroObrigatorio(const Json& objeto, const std::string& chave) {
    const Json& campo = objeto.em(chave);
    // eInteiro() recusa 1.0 e true: o contrato pede inteiro, nao "parece um".
    if (!campo.eInteiro()) {
        throw FalhaAquisicao("campo '" + chave + "' deve ser inteiro JSON");
    }
    return campo.comoInteiro();
}

// Um atuador (bomba ou aquecedor): numero finito entre 0 e 100 (%).
// Booleano e texto ("50") sao recusados por eNumero().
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

// Campo que pode ser texto ou null (erro_comando, motivo_seguro).
// O campo precisa EXISTIR; o que pode faltar e o conteudo (null).
// null vira std::nullopt, que e o "nada" do C++.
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

// Valida UM item da lista "leituras" e devolve a Medicao correspondente.
// A ordem das verificacoes e pensada para a mensagem de erro dizer a causa
// real: primeiro a forma (objeto, campos de texto), depois o significado
// (status, tipo conhecido, unidade certa) e por ultimo o valor numerico.
Medicao validarLeitura(const Json& leitura) {
    if (!leitura.eObjeto()) {
        throw FalhaAquisicao("cada leitura deve ser objeto JSON");
    }
    const std::string tag = textoObrigatorio(leitura, "tag");
    const std::string tipo = textoObrigatorio(leitura, "tipo");
    const std::string unidade = textoObrigatorio(leitura, "unidade");
    const std::string status = textoObrigatorio(leitura, "status");
    // Status do instrumento: so "operando" e medicao atual. O contrato preve
    // uma extensao com "falha" e valor null, e proibe reaproveitar leitura
    // antiga como atual; por isso qualquer outro status recusa a aquisicao
    // inteira, com o motivo certo na mensagem, antes de olhar o valor.
    if (status != "operando") {
        throw FalhaAquisicao("leitura " + tag + " com status '" + status +
                             "': so 'operando' e medicao atual");
    }
    const GrandezaEsperada* esperada = procurarGrandeza(tipo);
    if (esperada == nullptr) {
        throw FalhaAquisicao("tipo de grandeza desconhecido: " + tipo);
    }
    // Unidade errada e erro de significado: 48 "C" no lugar de 48 "%" seria
    // um numero valido com sentido completamente diferente.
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
        // Traduz o erro do dominio (Medicao) para o erro da borda (aquisicao).
        throw FalhaAquisicao(std::string("leitura recusada: ") + erro.what());
    }
}

}  // namespace

// Confere o documento na ordem do contrato (secao 2). O primeiro problema
// encontrado interrompe tudo: nao existe aquisicao "meio valida".
Aquisicao Aquisicao::montar(const Json& documento) {
    if (!documento.eObjeto()) {
        throw FalhaAquisicao("aquisicao deve ser um objeto JSON");
    }
    Aquisicao aquisicao;
    // versao: inteiro 1 (nem 1.0, nem true, nem 2).
    aquisicao.versao_ = inteiroObrigatorio(documento, "versao");
    if (aquisicao.versao_ != 1) {
        throw FalhaAquisicao("versao do contrato nao suportada: " +
                             std::to_string(aquisicao.versao_));
    }
    // sessao: texto nao vazio. Junto com o ciclo forma a identidade.
    aquisicao.sessao_ = textoObrigatorio(documento, "sessao");
    // ciclo: inteiro positivo (1, 2, 3...).
    aquisicao.ciclo_ = inteiroObrigatorio(documento, "ciclo");
    if (aquisicao.ciclo_ <= 0) {
        throw FalhaAquisicao("ciclo deve ser inteiro positivo");
    }
    aquisicao.timestamp_ = textoObrigatorio(documento, "timestamp");
    // Valida o formato agora: se o timestamp estiver torto, a idade calculada
    // depois seria silenciosamente errada.
    try {
        (void)interpretarInstanteUtc(aquisicao.timestamp_);   // (void): so queremos a validacao
    } catch (const std::invalid_argument& erro) {
        throw FalhaAquisicao(erro.what());
    }

    // leituras: vetor com pelo menos um item; cada item vira uma Medicao.
    const Json& leituras = documento.em("leituras");
    if (!leituras.eVetor() || leituras.itens().empty()) {
        throw FalhaAquisicao("leituras deve ser vetor nao vazio");
    }
    // Cada grandeza (tipo) e cada instrumento (tag) aparecem uma vez so:
    // duas leituras de "nivel" no mesmo ciclo deixariam a politica sem saber
    // qual das duas e a verdadeira, entao repeticao recusa a aquisicao.
    for (const Json& leitura : leituras.itens()) {
        Medicao medicao = validarLeitura(leitura);
        for (const Medicao& anterior : aquisicao.leituras_) {
            if (anterior.tipo() == medicao.tipo()) {
                throw FalhaAquisicao("grandeza repetida nas leituras: " + medicao.tipo());
            }
            if (anterior.tag() == medicao.tag()) {
                throw FalhaAquisicao("tag repetida nas leituras: " + medicao.tag());
            }
        }
        aquisicao.leituras_.push_back(std::move(medicao));
    }

    // atuadores: exatamente dois campos, bomba e aquecedor. Contar os campos
    // pega a chave a mais ("valvula"); pedir os dois pelo nome pega a chave
    // trocada ou ausente.
    const Json& atuadores = documento.em("atuadores");
    if (!atuadores.eObjeto() || atuadores.campos().size() != 2) {
        throw FalhaAquisicao("atuadores deve conter somente bomba e aquecedor");
    }
    aquisicao.bomba_ = atuacaoObrigatoria(atuadores, "bomba");
    aquisicao.aquecedor_ = atuacaoObrigatoria(atuadores, "aquecedor");

    // ultimo_comando: comeca em 0 e so cresce. E por ele que o controlador
    // descobre se a planta confirmou o comando enviado ("enviar nao e confirmar").
    aquisicao.ultimoComando_ = inteiroObrigatorio(documento, "ultimo_comando");
    if (aquisicao.ultimoComando_ < 0) {
        throw FalhaAquisicao("ultimo_comando nao pode ser negativo");
    }
    // erro_comando descreve um problema do COMANDO anterior, nao da aquisicao:
    // vir preenchido nao invalida a leitura.
    aquisicao.erroComando_ = textoOuNulo(documento, "erro_comando");
    // motivo_seguro: so os valores do contrato (sem_arquivo, comando_invalido,
    // comando_expirado) ou null. Outro texto e documento fora do contrato.
    aquisicao.motivoSeguro_ = textoOuNulo(documento, "motivo_seguro");
    if (aquisicao.motivoSeguro_.has_value()) {
        const std::string& motivo = *aquisicao.motivoSeguro_;
        if (motivo != "sem_arquivo" && motivo != "comando_invalido" &&
            motivo != "comando_expirado") {
            throw FalhaAquisicao("motivo_seguro fora do contrato: " + motivo);
        }
    }
    // Guarda o documento original para a telemetria copiar sem reescrever.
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

// Porta publica: chama montar() e garante que TODO erro de contrato saia
// como FalhaAquisicao (inclusive os ErroJson de campo ausente/tipo errado).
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

// Busca linear: sao duas leituras, nao vale a pena um mapa.
const Medicao* Aquisicao::porTipo(const std::string& tipo) const {
    for (const Medicao& medicao : leituras_) {
        if (medicao.tipo() == tipo) {
            return &medicao;   // endereco do item dentro do vetor da aquisicao
        }
    }
    return nullptr;
}

// O timestamp ja foi validado em montar(), entao aqui a conversao nao falha.
std::int64_t Aquisicao::instanteEmSegundos() const {
    return interpretarInstanteUtc(timestamp_);
}

// idade = agora - instante da aquisicao. Ex.: agora 10:00:05, aquisicao
// 10:00:00 -> 5 segundos. E o que alimenta o alarme de dado obsoleto.
std::int64_t Aquisicao::idadeEmSegundos(const Relogio& relogio) const {
    return relogio.agoraEmSegundos() - instanteEmSegundos();
}

// Os tres passos da entrada, cada um com seu tipo de erro:
// lerTexto (ErroArquivo) -> Json::analisar (ErroJson) -> validar (FalhaAquisicao).
Aquisicao lerAquisicao(const std::string& caminho) {
    const std::string texto = lerTexto(caminho);
    return Aquisicao::validar(Json::analisar(texto));
}

}  // namespace controlador
