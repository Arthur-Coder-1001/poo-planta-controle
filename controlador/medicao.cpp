#include "medicao.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace controlador {

bool Faixa::contem(double valor) const {
    return std::isfinite(valor) && valor >= minimo && valor <= maximo;
}

Medicao::Medicao(std::string tag, std::string tipo, std::string unidade,
                 std::string status, Faixa faixa, double valor)
    : tag_(std::move(tag)),
      tipo_(std::move(tipo)),
      unidade_(std::move(unidade)),
      status_(std::move(status)),
      faixa_(faixa),
      valor_(0) {
    if (tag_.empty()) {
        throw std::invalid_argument("medicao exige tag nao vazia");
    }
    if (!(faixa_.minimo <= faixa_.maximo)) {
        throw std::invalid_argument("faixa invertida para a tag " + tag_);
    }
    if (!faixa_.contem(valor)) {
        throw std::invalid_argument("valor fora da faixa para a tag " + tag_);
    }
    valor_ = valor;
}

bool Medicao::atualizar(double valor) {
    if (!faixa_.contem(valor)) {
        return false;  // Estado anterior preservado de proposito.
    }
    valor_ = valor;
    return true;
}

}  // namespace controlador
