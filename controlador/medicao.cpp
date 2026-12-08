// medicao.cpp -- implementacao das regras de Faixa e Medicao (ver medicao.hpp).

#include "medicao.hpp"

#include <cmath>       // std::isfinite: diz se um double e um numero "normal"
#include <stdexcept>   // std::invalid_argument: excecao de argumento invalido
#include <utility>     // std::move: transfere o texto sem copiar

namespace controlador {

// Um valor pertence a faixa quando:
//   1) e finito (NaN e infinito nao sao medicoes validas; o contrato exige
//      numeros finitos), e
//   2) esta entre minimo e maximo, com os dois extremos incluidos.
// A ordem importa: isfinite vem primeiro porque comparacoes com NaN sempre
// dao false e poderiam esconder o problema.
bool Faixa::contem(double valor) const {
    return std::isfinite(valor) && valor >= minimo && valor <= maximo;
}

// Construtor. A lista depois dos ":" (lista de inicializacao) preenche os
// atributos antes do corpo rodar. std::move "empresta" as strings recebidas
// por valor, evitando uma segunda copia.
// valor_ comeca em 0 de proposito: so recebe o valor de verdade no fim, DEPOIS
// de todas as verificacoes passarem.
Medicao::Medicao(std::string tag, std::string tipo, std::string unidade,
                 std::string status, Faixa faixa, double valor)
    : tag_(std::move(tag)),
      tipo_(std::move(tipo)),
      unidade_(std::move(unidade)),
      status_(std::move(status)),
      faixa_(faixa),
      valor_(0) {
    // Sem tag nao ha como saber de que instrumento e a leitura.
    if (tag_.empty()) {
        throw std::invalid_argument("medicao exige tag nao vazia");
    }
    // Faixa invertida (minimo > maximo) ou com NaN nao aceitaria nenhum valor.
    // Escrito como !(a <= b) e nao como a > b porque, com NaN, a > b daria
    // false e a faixa defeituosa passaria; !(a <= b) da true e recusa.
    if (!(faixa_.minimo <= faixa_.maximo)) {
        throw std::invalid_argument("faixa invertida para a tag " + tag_);
    }
    // O valor inicial tambem precisa obedecer a invariante.
    if (!faixa_.contem(valor)) {
        throw std::invalid_argument("valor fora da faixa para a tag " + tag_);
    }
    valor_ = valor;   // so chega aqui se tudo estiver valido
}

// Atualizacao com recusa: devolve true se aceitou, false se recusou.
// Por que devolver false em vez de lancar excecao? Porque aqui JA existe um
// valor anterior valido; recusar e um evento esperado (leitura ruim), e o
// objeto continua util com o valor antigo. Na construcao, ao contrario, nao
// ha valor anterior, entao la a resposta e excecao.
bool Medicao::atualizar(double valor) {
    if (!faixa_.contem(valor)) {
        return false;  // Estado anterior preservado de proposito.
    }
    valor_ = valor;
    return true;
}

}  // namespace controlador
