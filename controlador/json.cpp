// json.cpp -- analisador (texto -> Json) e serializador (Json -> texto).
// Ver json.hpp para o papel do modulo no sistema.

#include "json.hpp"

#include <cctype>    // std::isdigit / std::isxdigit: classificar caracteres
#include <cerrno>    // errno / ERANGE: estouro na conversao de inteiro
#include <cmath>     // std::isfinite
#include <cstdlib>   // std::strtod / std::strtoll / std::strtoul: texto -> numero
#include <string>

namespace controlador {
namespace {   // detalhes internos: invisiveis fora deste arquivo

// Leitor de uma passada sobre o texto. Mantem a posicao atual e oferece as
// operacoes minimas de um analisador descendente recursivo.
//
// "Descendente recursivo": existe uma funcao para cada tipo de valor JSON
// (objeto, vetor, texto, numero...). Quando um objeto contem outro valor, a
// funcao do objeto chama a funcao daquele valor -- a recursao acompanha o
// aninhamento do documento. Para que um documento absurdamente aninhado
// ("[[[[[[...") nao esgote a pilha e derrube o programa, a profundidade e
// limitada: passou do limite, o documento e recusado com ErroJson.
class Analisador {
public:
    explicit Analisador(const std::string& documento)
        : texto_(documento), posicao_(0) {}

    // Ponto de entrada: um documento JSON e exatamente UM valor, com espacos
    // opcionais antes e depois. Qualquer coisa a mais e erro.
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
    // Os documentos do contrato tem no maximo 3 niveis (objeto -> lista de
    // leituras -> leitura). 64 deixa folga enorme e ainda protege a pilha.
    static constexpr std::size_t kProfundidadeMaxima = 64;

    const std::string& texto_;      // o documento inteiro (referencia: sem copia)
    std::size_t posicao_;           // indice do proximo caractere a ler
    std::size_t profundidade_ = 0;  // quantos objetos/vetores estao abertos agora

    // Conta um nivel de aninhamento enquanto um objeto ou vetor e lido.
    // Tecnica RAII: o construtor soma 1 (e recusa se passar do limite) e o
    // destrutor subtrai 1 automaticamente quando a funcao termina.
    class Nivel {
    public:
        explicit Nivel(Analisador& analisador) : analisador_(analisador) {
            if (++analisador_.profundidade_ > kProfundidadeMaxima) {
                analisador_.falhar("aninhamento mais fundo que o limite");
            }
        }
        ~Nivel() { --analisador_.profundidade_; }
        Nivel(const Nivel&) = delete;
        Nivel& operator=(const Nivel&) = delete;

    private:
        Analisador& analisador_;
    };

    // Lanca ErroJson informando a posicao do problema no texto.
    // [[noreturn]] avisa o compilador que esta funcao nunca retorna.
    [[noreturn]] void falhar(const std::string& motivo) const {
        throw ErroJson("JSON invalido na posicao " + std::to_string(posicao_) +
                       ": " + motivo);
    }

    bool fim() const { return posicao_ >= texto_.size(); }

    // Caractere atual; se o texto acabou antes da hora, e erro (ex.: "{").
    char atual() const {
        if (fim()) {
            falhar("documento terminou antes do esperado");
        }
        return texto_[posicao_];
    }

    // Exige um caractere especifico (ex.: ':' entre chave e valor) e avanca.
    void consumir(char esperado) {
        if (atual() != esperado) {
            falhar(std::string("esperava '") + esperado + "'");
        }
        ++posicao_;
    }

    // Pula os quatro tipos de espaco que o JSON permite entre os elementos.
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

    // Exige uma palavra inteira, letra por letra (true, false, null).
    void consumirPalavra(const char* palavra) {
        for (const char* letra = palavra; *letra != '\0'; ++letra) {
            consumir(*letra);
        }
    }

    // Decide qual tipo de valor vem a seguir olhando so o primeiro caractere.
    Json analisarValor() {
        switch (atual()) {
            case '{': return analisarObjeto();
            case '[': return analisarVetor();
            case '"': return Json::texto(analisarTexto());
            case 't': consumirPalavra("true"); return Json::booleano(true);
            case 'f': consumirPalavra("false"); return Json::booleano(false);
            case 'n': consumirPalavra("null"); return Json::nulo();
            default: return analisarNumero();   // se nao for numero, ele recusa
        }
    }

    // { "chave": valor, "chave": valor }
    // O objeto vazio "{}" e tratado a parte. Virgula sobrando antes do "}"
    // ({"a":1,}) e recusada porque, depois da virgula, analisarTexto exige
    // uma nova chave entre aspas. Chave repetida no mesmo objeto tambem e
    // recusada: com duas, nao ha como saber qual valor a planta quis dizer.
    Json analisarObjeto() {
        const Nivel nivel(*this);   // conta este objeto na profundidade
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
            for (const Json::Campo& existente : campos) {   // chave repetida?
                if (existente.first == chave) {
                    falhar("chave repetida no objeto: '" + chave + "'");
                }
            }
            pularEspacos();
            consumir(':');
            pularEspacos();
            campos.emplace_back(std::move(chave), analisarValor());
            pularEspacos();
            if (atual() == ',') {   // tem mais campo
                ++posicao_;
                continue;
            }
            consumir('}');          // senao, o objeto precisa terminar aqui
            return Json::objeto(std::move(campos));
        }
    }

    // [ valor, valor ] -- mesma estrutura do objeto, sem chaves.
    Json analisarVetor() {
        const Nivel nivel(*this);   // conta este vetor na profundidade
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
    // UTF-8 usa 1, 2 ou 3 bytes conforme o tamanho do codigo; os bits do
    // codigo sao distribuidos nesses bytes com os prefixos 0xC0/0xE0/0x80.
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

    // "texto entre aspas", com as sequencias de escape do JSON (\n, \", é...).
    // Caractere de controle cru (codigo menor que 0x20, como uma quebra de
    // linha de verdade) dentro das aspas e proibido pelo JSON e e recusado:
    // ele precisa vir escapado, como \n.
    std::string analisarTexto() {
        consumir('"');
        std::string resultado;
        while (true) {
            const char caractere = atual();
            ++posicao_;
            if (caractere == '"') {    // aspas de fechamento: fim do texto
                return resultado;
            }
            if (static_cast<unsigned char>(caractere) < 0x20) {   // controle cru
                falhar("caractere de controle sem escape dentro de texto");
            }
            if (caractere != '\\') {   // caractere comum: copia
                resultado.push_back(caractere);
                continue;
            }
            // Chegou uma barra invertida: o proximo caractere diz qual escape.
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
                case 'u': {   // \uXXXX: quatro digitos hexadecimais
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
    // A parte inteira segue a regra do JSON: "0" sozinho ou um digito de 1 a
    // 9 seguido de outros digitos. Zero a esquerda ("01", "-01") e recusado.
    // Cada parte opcional, se comecar, precisa ter ao menos um digito:
    // "1." e "1e" sao recusados.
    Json analisarNumero() {
        const std::size_t inicio = posicao_;
        if (!fim() && texto_[posicao_] == '-') {   // sinal opcional
            ++posicao_;
        }
        const std::size_t inicioInteiro = posicao_;
        while (!fim() && std::isdigit(static_cast<unsigned char>(texto_[posicao_])) != 0) {
            ++posicao_;
        }
        if (posicao_ == inicioInteiro) {
            falhar("numero sem digitos");   // tambem pega palavras como "nulo"
        }
        if (posicao_ - inicioInteiro > 1 && texto_[inicioInteiro] == '0') {
            falhar("zero a esquerda nao e permitido em JSON");
        }
        if (!fim() && texto_[posicao_] == '.') {   // fracao opcional
            ++posicao_;
            const std::size_t inicioFracao = posicao_;
            while (!fim() && std::isdigit(static_cast<unsigned char>(texto_[posicao_])) != 0) {
                ++posicao_;
            }
            if (posicao_ == inicioFracao) {
                falhar("fracao sem digitos");
            }
        }
        if (!fim() && (texto_[posicao_] == 'e' || texto_[posicao_] == 'E')) {   // expoente opcional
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
        // Guarda o trecho original (o lexema), sem converter para double.
        return Json::numeroBruto(texto_.substr(inicio, posicao_ - inicio));
    }
};

// Escapa apenas o necessario e deixa UTF-8 passar direto, como faz a planta
// (json.dump com ensure_ascii=False). Aspas e barra invertida precisam de
// escape; caracteres de controle viram \n, \t... ou \u00XX.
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
                    // Outros controles: \u00 + dois digitos hexadecimais.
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

// --- fabricas: cada uma cria um Json vazio e preenche so o que o tipo usa ---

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

// Inteiro criado pelo proprio controlador (ex.: id do comando): o lexema e
// simplesmente o numero escrito em decimal.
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

// Entrada publica da leitura: cria um Analisador para o texto e analisa.
Json Json::analisar(const std::string& documento) {
    Analisador analisador(documento);
    return analisador.analisarDocumento();
}

// Inteiro JSON = numero escrito sem ponto e sem expoente ("1", nao "1.0").
bool Json::eInteiro() const {
    if (tipo_ != Tipo::Numero) {
        return false;
    }
    return texto_.find('.') == std::string::npos &&
           texto_.find('e') == std::string::npos &&
           texto_.find('E') == std::string::npos;
}

// Busca linear pela chave: os objetos do contrato tem poucos campos.
bool Json::tem(const std::string& chave) const {
    for (const Campo& campo : campos_) {
        if (campo.first == chave) {
            return true;
        }
    }
    return false;
}

// Como tem(), mas a chave e obrigatoria: se faltar, lanca ErroJson com o
// nome do campo, para o diagnostico dizer exatamente o que faltou.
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

// Converte o lexema em double. Um numero sintaticamente valido mas enorme
// ("1e999") viraria infinito; o contrato exige numeros finitos, entao recusa.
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

// Converte o lexema em inteiro de 64 bits. Recusa fracionario ("1.0") e
// tambem inteiro que nao cabe em long long, em vez de trocar silenciosamente
// por outro valor.
long long Json::comoInteiro() const {
    if (!eInteiro()) {
        throw ErroJson("esperava inteiro JSON, sem ponto nem expoente");
    }
    // strtoll avisa estouro colocando ERANGE em errno (e devolve o maior
    // valor possivel). Zera errno antes para nao ler um aviso antigo.
    errno = 0;
    const long long convertido = std::strtoll(texto_.c_str(), nullptr, 10);
    if (errno == ERANGE) {
        throw ErroJson("inteiro fora da faixa de 64 bits: " + texto_);
    }
    return convertido;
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

// Escrita: percorre a arvore e monta o texto. Numero volta como o lexema
// original; objeto mantem a ordem dos campos. Separadores ", " e ": " deixam
// a saida legivel e igual ao estilo do json.dump da planta.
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
                saida += itens_[indice].serializar();   // recursao em cada item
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
    // Inalcancavel com os seis tipos acima; existe para o compilador saber
    // que a funcao sempre devolve ou lanca.
    throw ErroJson("tipo JSON desconhecido");
}

}  // namespace controlador
