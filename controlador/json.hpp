// json.hpp -- leitura e escrita de JSON dentro do controlador.
//
// Onde entra no sistema: os tres arquivos do contrato sao JSON. O controlador
// usa esta classe para transformar o texto de planta.json em uma arvore de
// valores (analisar) e para montar o texto de comando_planta.json e
// telemetria.json (serializar).
//
// Leitor e escritor de um subconjunto de JSON, suficiente para o contrato do
// projeto (docs/CONTRATO.md). Escolhemos escrever este modulo em vez de usar
// uma biblioteca externa por dois motivos registrados no README: o contrato usa
// poucos tipos, e todo o codigo precisa ser explicavel na defesa. Ele NAO usa
// expressoes regulares (o contrato proibe analisar JSON com regex): e um
// analisador descendente recursivo, que le caractere por caractere.
//
// Decisao de projeto importante: um numero guarda o TEXTO original lido do
// arquivo (o lexema). A telemetria precisa "preservar a origem da aquisicao",
// e reescrever o texto original garante que 63.25 volte como 63.25, sem
// depender de como o double seria formatado.
//
// Tudo que nao e JSON valido e recusado com ErroJson, nunca adivinhado:
// zeros a esquerda ("01"), caractere de controle cru dentro de texto, chave
// repetida no mesmo objeto, inteiro que nao cabe em 64 bits e aninhamento
// mais fundo que o limite (que poderia esgotar a pilha e derrubar o programa).
#pragma once
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace controlador {

// Erro de sintaxe ou de tipo durante a leitura do documento.
class ErroJson : public std::runtime_error {
public:
    explicit ErroJson(const std::string& mensagem) : std::runtime_error(mensagem) {}
};

// Um valor JSON qualquer. Um unico tipo de objeto representa os seis tipos
// do JSON; o atributo tipo_ diz qual deles este valor e, e so os atributos
// daquele tipo sao usados.
class Json {
public:
    // Os seis tipos de valor que existem em JSON.
    enum class Tipo { Nulo, Booleano, Numero, Texto, Vetor, Objeto };

    // Um campo de objeto: par (nome da chave, valor).
    using Campo = std::pair<std::string, Json>;

    Json() = default;   // valor padrao: null

    // --- construcao ---------------------------------------------------------
    // "Fabricas" estaticas: cada uma cria um Json de um tipo. Usadas pelo
    // analisador e por quem monta a telemetria e o comando.
    static Json nulo();
    static Json booleano(bool valor);
    static Json inteiro(long long valor);
    // Cria um numero a partir do texto ja pronto (usado para copiar a origem).
    static Json numeroBruto(std::string lexema);
    static Json texto(std::string valor);
    static Json vetor(std::vector<Json> itens);
    // Objeto com ordem de insercao preservada, para a saida ser deterministica.
    // (Por isso e um vector de pares e nao um std::map, que reordenaria.)
    static Json objeto(std::vector<Campo> campos);

    // --- leitura ------------------------------------------------------------
    // Analisa o documento inteiro. Sobra de texto depois do valor e erro.
    // Lanca ErroJson em qualquer violacao da sintaxe JSON.
    static Json analisar(const std::string& documento);

    // Perguntas sobre o tipo deste valor.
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

    // Diz se o objeto tem a chave (sem lancar excecao).
    bool tem(const std::string& chave) const;
    // Acesso a campo obrigatorio: lanca ErroJson quando a chave falta.
    const Json& em(const std::string& chave) const;
    // Itens de um vetor; lanca ErroJson se este valor nao for vetor.
    const std::vector<Json>& itens() const;
    const std::vector<Campo>& campos() const { return campos_; }

    // Conversoes com verificacao de tipo: cada uma lanca ErroJson se o valor
    // nao for do tipo pedido (ex.: pedir texto de um numero).
    bool comoBooleano() const;
    double comoNumero() const;      // recusa numero que vira infinito
    long long comoInteiro() const;  // recusa fracionario e inteiro fora de 64 bits
    const std::string& comoTexto() const;
    const std::string& lexema() const;   // texto original do numero

    // Transforma o valor de volta em texto JSON (para gravar em arquivo).
    std::string serializar() const;

private:
    Tipo tipo_ = Tipo::Nulo;
    bool booleano_ = false;      // usado quando tipo_ == Booleano
    std::string texto_;          // texto, ou lexema quando tipo_ == Numero
    std::vector<Json> itens_;    // usado quando tipo_ == Vetor
    std::vector<Campo> campos_;  // usado quando tipo_ == Objeto
};

}  // namespace controlador
