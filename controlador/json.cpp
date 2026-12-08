#include "json.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

namespace controlador {
namespace {

// Leitor de uma passada sobre o texto. Mantem a posicao atual e oferece as
// operacoes minimas de um analisador descendente recursivo.
class Analisador {
public:
    explicit Analisador(const std::string& documento)
        : texto_(documento), posicao_(0) {}

    Json analisarDocumento() {
        pularEspacos();
        Json valor = analisarValor();
        pularEspacos();
        if (posicao_ != texto_.size()) {
            falhar("texto sobrando depois do valor JSON");
        }
        return valor;
    }

private:
    const std::string& texto_;
    std::size_t posicao_;

    [[noreturn]] void falhar(const std::string& motivo) const {
        throw ErroJson("JSON invalido na posicao " + std::to_string(posicao_) +
                       ": " + motivo);
    }

    bool fim() const { return posicao_ >= texto_.size(); }

    char atual() const {
        if (fim()) {
            falhar("documento terminou antes do esperado");
        }
        return texto_[posicao_];
    }

    void consumir(char esperado) {
        if (atual() != esperado) {
            falhar(std::string("esperava '") + esperado + "'");
        }
        ++posicao_;
    }

    void pularEspacos() {
        while (!fim()) {
            const char caractere = texto_[posicao_];
            if (caractere == ' ' || caractere == '\t' || caractere == '\n' ||
                caractere == '\r') {
                ++posicao_;
            } else {
                break;
            }
        }
    }

    void consumirPalavra(const char* palavra) {
        for (const char* letra = palavra; *letra != '\0'; ++letra) {
            consumir(*letra);
        }
    }

    Json analisarValor() {
        switch (atual()) {
            case '{': return analisarObjeto();
            case '[': return analisarVetor();
            case '"': return Json::texto(analisarTexto());
            case 't': consumirPalavra("true"); return Json::booleano(true);
            case 'f': consumirPalavra("false"); return Json::booleano(false);
            case 'n': consumirPalavra("null"); return Json::nulo();
            default: return analisarNumero();
        }
    }

    Json analisarObjeto() {
        consumir('{');
        std::vector<Json::Campo> campos;
        pularEspacos();
        if (atual() == '}') {
            ++posicao_;
            return Json::objeto(std::move(campos));
        }
        while (true) {
            pularEspacos();
            std::string chave = analisarTexto();
            pularEspacos();
            consumir(':');
            pularEspacos();
            campos.emplace_back(std::move(chave), analisarValor());
            pularEspacos();
            if (atual() == ',') {
                ++posicao_;
                continue;
            }
            consumir('}');
            return Json::objeto(std::move(campos));
        }
    }

    Json analisarVetor() {
        consumir('[');
        std::vector<Json> itens;
        pularEspacos();
        if (atual() == ']') {
            ++posicao_;
            return Json::vetor(std::move(itens));
        }
        while (true) {
            pularEspacos();
            itens.push_back(analisarValor());
            pularEspacos();
            if (atual() == ',') {
                ++posicao_;
                continue;
            }
            consumir(']');
            return Json::vetor(std::move(itens));
        }
    }

    // Converte um ponto de codigo do plano basico para UTF-8. Pares surrogate
    // nao sao tratados: e uma limitacao conhecida, registrada no README.
    static void anexarUtf8(std::string& destino, unsigned long ponto) {
        if (ponto < 0x80) {
            destino.push_back(static_cast<char>(ponto));
        } else if (ponto < 0x800) {
            destino.push_back(static_cast<char>(0xC0 | (ponto >> 6)));
            destino.push_back(static_cast<char>(0x80 | (ponto & 0x3F)));
        } else {
            destino.push_back(static_cast<char>(0xE0 | (ponto >> 12)));
            destino.push_back(static_cast<char>(0x80 | ((ponto >> 6) & 0x3F)));
            destino.push_back(static_cast<char>(0x80 | (ponto & 0x3F)));
        }
    }

    std::string analisarTexto() {
        consumir('"');
        std::string resultado;
        while (true) {
            const char caractere = atual();
            ++posicao_;
            if (caractere == '"') {
                return resultado;
            }
            if (caractere != '\\') {
                resultado.push_back(caractere);
                continue;
            }
            const char escape = atual();
            ++posicao_;
            switch (escape) {
                case '"': resultado.push_back('"'); break;
                case '\\': resultado.push_back('\\'); break;
                case '/': resultado.push_back('/'); break;
                case 'b': resultado.push_back('\b'); break;
                case 'f': resultado.push_back('\f'); break;
                case 'n': resultado.push_back('\n'); break;
                case 'r': resultado.push_back('\r'); break;
                case 't': resultado.push_back('\t'); break;
                case 'u': {
                    if (posicao_ + 4 > texto_.size()) {
                        falhar("escape \\u incompleto");
                    }
                    const std::string digitos = texto_.substr(posicao_, 4);
                    for (const char digito : digitos) {
                        if (std::isxdigit(static_cast<unsigned char>(digito)) == 0) {
                            falhar("escape \\u com digito nao hexadecimal");
                        }
                    }
                    posicao_ += 4;
                    anexarUtf8(resultado, std::strtoul(digitos.c_str(), nullptr, 16));
                    break;
                }
                default: falhar("escape desconhecido");
            }
        }
    }

    // Reconhece a forma -?inteiro(.fracao)?([eE][+-]?expoente)? e guarda o
    // texto exatamente como estava no arquivo.
    Json analisarNumero() {
        const std::size_t inicio = posicao_;
        if (!fim() && texto_[posicao_] == '-') {
            ++posicao_;
        }
        const std::size_t inicioInteiro = posicao_;
        while (!fim() && std::isdigit(static_cast<unsigned char>(texto_[posicao_])) != 0) {
            ++posicao_;
        }
        if (posicao_ == inicioInteiro) {
            falhar("numero sem digitos");
        }
        if (!fim() && texto_[posicao_] == '.') {
            ++posicao_;
            const std::size_t inicioFracao = posicao_;
            while (!fim() && std::isdigit(static_cast<unsigned char>(texto_[posicao_])) != 0) {
                ++posicao_;
            }
            if (posicao_ == inicioFracao) {
                falhar("fracao sem digitos");
            }
        }
        if (!fim() && (texto_[posicao_] == 'e' || texto_[posicao_] == 'E')) {
            ++posicao_;
            if (!fim() && (texto_[posicao_] == '+' || texto_[posicao_] == '-')) {
                ++posicao_;
            }
            const std::size_t inicioExpoente = posicao_;
            while (!fim() && std::isdigit(static_cast<unsigned char>(texto_[posicao_])) != 0) {
                ++posicao_;
            }
            if (posicao_ == inicioExpoente) {
                falhar("expoente sem digitos");
            }
        }
        return Json::numeroBruto(texto_.substr(inicio, posicao_ - inicio));
    }
};

// Escapa apenas o necessario e deixa UTF-8 passar direto, como faz a planta
// (json.dump com ensure_ascii=False).
std::string escaparTexto(const std::string& valor) {
    std::string resultado;
    resultado.push_back('"');
    for (const char caractere : valor) {
        switch (caractere) {
            case '"': resultado += "\\\""; break;
            case '\\': resultado += "\\\\"; break;
            case '\n': resultado += "\\n"; break;
            case '\r': resultado += "\\r"; break;
            case '\t': resultado += "\\t"; break;
            case '\b': resultado += "\\b"; break;
            case '\f': resultado += "\\f"; break;
            default:
                if (static_cast<unsigned char>(caractere) < 0x20) {
                    static const char* const digitos = "0123456789abcdef";
                    const unsigned char bruto = static_cast<unsigned char>(caractere);
                    resultado += "\\u00";
                    resultado.push_back(digitos[(bruto >> 4) & 0x0F]);
                    resultado.push_back(digitos[bruto & 0x0F]);
                } else {
                    resultado.push_back(caractere);
                }
        }
    }
    resultado.push_back('"');
    return resultado;
}

}  // namespace

Json Json::nulo() {
    Json valor;
    valor.tipo_ = Tipo::Nulo;
    return valor;
}

Json Json::booleano(bool conteudo) {
    Json valor;
    valor.tipo_ = Tipo::Booleano;
    valor.booleano_ = conteudo;
    return valor;
}

Json Json::inteiro(long long conteudo) {
    return numeroBruto(std::to_string(conteudo));
}

Json Json::numeroBruto(std::string lexemaOriginal) {
    Json valor;
    valor.tipo_ = Tipo::Numero;
    valor.texto_ = std::move(lexemaOriginal);
    return valor;
}

Json Json::texto(std::string conteudo) {
    Json valor;
    valor.tipo_ = Tipo::Texto;
    valor.texto_ = std::move(conteudo);
    return valor;
}

Json Json::vetor(std::vector<Json> conteudo) {
    Json valor;
    valor.tipo_ = Tipo::Vetor;
    valor.itens_ = std::move(conteudo);
    return valor;
}

Json Json::objeto(std::vector<Campo> conteudo) {
    Json valor;
    valor.tipo_ = Tipo::Objeto;
    valor.campos_ = std::move(conteudo);
    return valor;
}

Json Json::analisar(const std::string& documento) {
    Analisador analisador(documento);
    return analisador.analisarDocumento();
}

bool Json::eInteiro() const {
    if (tipo_ != Tipo::Numero) {
        return false;
    }
    return texto_.find('.') == std::string::npos &&
           texto_.find('e') == std::string::npos &&
           texto_.find('E') == std::string::npos;
}

bool Json::tem(const std::string& chave) const {
    for (const Campo& campo : campos_) {
        if (campo.first == chave) {
            return true;
        }
    }
    return false;
}

const Json& Json::em(const std::string& chave) const {
    if (tipo_ != Tipo::Objeto) {
        throw ErroJson("esperava objeto para buscar a chave '" + chave + "'");
    }
    for (const Campo& campo : campos_) {
        if (campo.first == chave) {
            return campo.second;
        }
    }
    throw ErroJson("campo obrigatorio ausente: '" + chave + "'");
}

const std::vector<Json>& Json::itens() const {
    if (tipo_ != Tipo::Vetor) {
        throw ErroJson("esperava vetor JSON");
    }
    return itens_;
}

bool Json::comoBooleano() const {
    if (tipo_ != Tipo::Booleano) {
        throw ErroJson("esperava booleano JSON");
    }
    return booleano_;
}

double Json::comoNumero() const {
    if (tipo_ != Tipo::Numero) {
        throw ErroJson("esperava numero JSON");
    }
    const double convertido = std::strtod(texto_.c_str(), nullptr);
    if (!std::isfinite(convertido)) {
        throw ErroJson("numero fora da faixa representavel: " + texto_);
    }
    return convertido;
}

long long Json::comoInteiro() const {
    if (!eInteiro()) {
        throw ErroJson("esperava inteiro JSON, sem ponto nem expoente");
    }
    return std::strtoll(texto_.c_str(), nullptr, 10);
}

const std::string& Json::comoTexto() const {
    if (tipo_ != Tipo::Texto) {
        throw ErroJson("esperava texto JSON");
    }
    return texto_;
}

const std::string& Json::lexema() const {
    if (tipo_ != Tipo::Numero) {
        throw ErroJson("esperava numero JSON");
    }
    return texto_;
}

std::string Json::serializar() const {
    switch (tipo_) {
        case Tipo::Nulo: return "null";
        case Tipo::Booleano: return booleano_ ? "true" : "false";
        case Tipo::Numero: return texto_;
        case Tipo::Texto: return escaparTexto(texto_);
        case Tipo::Vetor: {
            std::string saida = "[";
            for (std::size_t indice = 0; indice < itens_.size(); ++indice) {
                if (indice > 0) {
                    saida += ", ";
                }
                saida += itens_[indice].serializar();
            }
            return saida + "]";
        }
        case Tipo::Objeto: {
            std::string saida = "{";
            for (std::size_t indice = 0; indice < campos_.size(); ++indice) {
                if (indice > 0) {
                    saida += ", ";
                }
                saida += escaparTexto(campos_[indice].first);
                saida += ": ";
                saida += campos_[indice].second.serializar();
            }
            return saida + "}";
        }
    }
    throw ErroJson("tipo JSON desconhecido");
}

}  // namespace controlador
