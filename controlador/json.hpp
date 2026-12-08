#pragma once
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Leitor e escritor de um subconjunto de JSON, suficiente para o contrato do
// projeto (docs/CONTRATO.md). Escolhemos escrever este modulo em vez de usar
// uma biblioteca externa por dois motivos registrados no README: o contrato usa
// poucos tipos, e todo o codigo precisa ser explicavel na defesa.
//
// Decisao de projeto importante: um numero guarda o TEXTO original lido do
// arquivo (o lexema). A telemetria precisa "preservar a origem da aquisicao",
// e reescrever o texto original garante que 63.25 volte como 63.25, sem
// depender de como o double seria formatado.
namespace controlador {

// Erro de sintaxe ou de tipo durante a leitura do documento.
class ErroJson : public std::runtime_error {
public:
    explicit ErroJson(const std::string& mensagem) : std::runtime_error(mensagem) {}
};

class Json {
public:
    enum class Tipo { Nulo, Booleano, Numero, Texto, Vetor, Objeto };

    using Campo = std::pair<std::string, Json>;

    Json() = default;

    // --- construcao ---------------------------------------------------------
    static Json nulo();
    static Json booleano(bool valor);
    static Json inteiro(long long valor);
    // Cria um numero a partir do texto ja pronto (usado para copiar a origem).
    static Json numeroBruto(std::string lexema);
    static Json texto(std::string valor);
    static Json vetor(std::vector<Json> itens);
    // Objeto com ordem de insercao preservada, para a saida ser deterministica.
    static Json objeto(std::vector<Campo> campos);

    // --- leitura ------------------------------------------------------------
    // Analisa o documento inteiro. Sobra de texto depois do valor e erro.
    static Json analisar(const std::string& documento);

    Tipo tipo() const { return tipo_; }
    bool eNulo() const { return tipo_ == Tipo::Nulo; }
    bool eObjeto() const { return tipo_ == Tipo::Objeto; }
    bool eVetor() const { return tipo_ == Tipo::Vetor; }
    bool eTexto() const { return tipo_ == Tipo::Texto; }
    bool eNumero() const { return tipo_ == Tipo::Numero; }
    bool eBooleano() const { return tipo_ == Tipo::Booleano; }
    // Verdadeiro so quando o lexema nao tem ponto nem expoente. Serve para
    // distinguir 1 de 1.0, porque o contrato exige inteiro em versao e id.
    bool eInteiro() const;

    bool tem(const std::string& chave) const;
    // Acesso a campo obrigatorio: lanca ErroJson quando a chave falta.
    const Json& em(const std::string& chave) const;
    const std::vector<Json>& itens() const;
    const std::vector<Campo>& campos() const { return campos_; }

    bool comoBooleano() const;
    double comoNumero() const;
    long long comoInteiro() const;
    const std::string& comoTexto() const;
    const std::string& lexema() const;

    std::string serializar() const;

private:
    Tipo tipo_ = Tipo::Nulo;
    bool booleano_ = false;
    std::string texto_;          // texto, ou lexema quando tipo_ == Numero
    std::vector<Json> itens_;
    std::vector<Campo> campos_;
};

}  // namespace controlador
