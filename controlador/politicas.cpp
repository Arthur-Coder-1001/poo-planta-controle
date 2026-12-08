#include "politicas.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace controlador {
namespace {

double limitar(double valor) {
    return std::clamp(valor, 0.0, 100.0);
}

}  // namespace

PoliticaHisterese::PoliticaHisterese(double nivelLiga, double nivelDesliga,
                                     double temperaturaLiga,
                                     double temperaturaDesliga)
    : nivelLiga_(nivelLiga),
      nivelDesliga_(nivelDesliga),
      temperaturaLiga_(temperaturaLiga),
      temperaturaDesliga_(temperaturaDesliga) {
    if (!(nivelLiga < nivelDesliga) || !(temperaturaLiga < temperaturaDesliga)) {
        throw std::invalid_argument(
            "histerese exige limite de ligar menor que o de desligar");
    }
}

Atuacao PoliticaHisterese::decidir(const EstadoProcesso& estado) {
    if (estado.nivel <= nivelLiga_) {
        bombaLigada_ = true;
    } else if (estado.nivel >= nivelDesliga_) {
        bombaLigada_ = false;
    }
    // Entre os limites nada muda: a banda morta e exatamente este "else" ausente.

    if (estado.temperatura <= temperaturaLiga_) {
        aquecedorLigado_ = true;
    } else if (estado.temperatura >= temperaturaDesliga_) {
        aquecedorLigado_ = false;
    }

    return Atuacao{bombaLigada_ ? 100.0 : 0.0, aquecedorLigado_ ? 100.0 : 0.0};
}

MemoriaPolitica PoliticaHisterese::memoria() const {
    return {{"bomba_ligada", bombaLigada_ ? 1.0 : 0.0},
            {"aquecedor_ligado", aquecedorLigado_ ? 1.0 : 0.0}};
}

void PoliticaHisterese::restaurarMemoria(const MemoriaPolitica& memoria) {
    const auto bomba = memoria.find("bomba_ligada");
    if (bomba != memoria.end()) {
        bombaLigada_ = bomba->second != 0.0;
    }
    const auto aquecedor = memoria.find("aquecedor_ligado");
    if (aquecedor != memoria.end()) {
        aquecedorLigado_ = aquecedor->second != 0.0;
    }
}

PoliticaProporcional::PoliticaProporcional(double alvoNivel,
                                           double alvoTemperatura, double ganho)
    : alvoNivel_(alvoNivel), alvoTemperatura_(alvoTemperatura), ganho_(ganho) {
    if (!std::isfinite(ganho) || ganho <= 0.0) {
        throw std::invalid_argument("ganho proporcional deve ser positivo e finito");
    }
}

Atuacao PoliticaProporcional::decidir(const EstadoProcesso& estado) {
    const double erroNivel = alvoNivel_ - estado.nivel;
    const double erroTemperatura = alvoTemperatura_ - estado.temperatura;
    return Atuacao{limitar(ganho_ * erroNivel), limitar(ganho_ * erroTemperatura)};
}

std::unique_ptr<Politica> criarPolitica(const std::string& nome) {
    if (nome == "histerese") {
        // Enche entre 45% e 55%; aquece entre 24C e 28C.
        return std::make_unique<PoliticaHisterese>(45.0, 55.0, 24.0, 28.0);
    }
    if (nome == "proporcional") {
        // Alvos no meio da faixa, ganho 5 (%de atuacao por unidade de erro).
        return std::make_unique<PoliticaProporcional>(50.0, 26.0, 5.0);
    }
    throw std::invalid_argument("politica desconhecida: " + nome +
                                " (use histerese ou proporcional)");
}

}  // namespace controlador
