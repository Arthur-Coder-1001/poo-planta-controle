// politicas.cpp -- implementacao das duas estrategias e da fabrica.

#include "politicas.hpp"

#include <algorithm>   // std::clamp
#include <cmath>       // std::isfinite
#include <stdexcept>   // std::invalid_argument

namespace controlador {
namespace {

// Satura a atuacao em 0..100: a planta so aceita percentuais nessa faixa.
// Ex.: 150 -> 100, -20 -> 0, 37.5 -> 37.5.
double limitar(double valor) {
    return std::clamp(valor, 0.0, 100.0);
}

}  // namespace

// Construtor: guarda os limites (lista de inicializacao) e confere a
// invariante. Limites precisam ser numeros finitos e "liga" precisa ficar
// abaixo de "desliga"; senao nao existe banda morta e o objeto nao e criado.
PoliticaHisterese::PoliticaHisterese(double nivelLiga, double nivelDesliga,
                                     double temperaturaLiga,
                                     double temperaturaDesliga)
    : nivelLiga_(nivelLiga),
      nivelDesliga_(nivelDesliga),
      temperaturaLiga_(temperaturaLiga),
      temperaturaDesliga_(temperaturaDesliga) {
    if (!std::isfinite(nivelLiga) || !std::isfinite(nivelDesliga) ||
        !std::isfinite(temperaturaLiga) || !std::isfinite(temperaturaDesliga)) {
        throw std::invalid_argument("limites da histerese devem ser finitos");
    }
    // Escrito como !(a < b) e nao como a >= b de proposito: com NaN toda
    // comparacao da false, entao !(NaN < b) e true e o NaN tambem e recusado.
    if (!(nivelLiga < nivelDesliga) || !(temperaturaLiga < temperaturaDesliga)) {
        throw std::invalid_argument(
            "histerese exige limite de ligar menor que o de desligar");
    }
}

// Regra da histerese, para cada atuador:
//   valor <= limite de ligar     -> liga (100%)
//   valor >= limite de desligar  -> desliga (0%)
//   entre os dois                -> mantem o que estava (memoria)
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

    // Operador ternario: ligado ? 100 : 0.
    return Atuacao{bombaLigada_ ? 100.0 : 0.0, aquecedorLigado_ ? 100.0 : 0.0};
}

// Exporta a memoria como numeros (1 = ligado, 0 = desligado) para o
// EstadoControlador gravar em dados/controlador_estado.json.
MemoriaPolitica PoliticaHisterese::memoria() const {
    return {{"bomba_ligada", bombaLigada_ ? 1.0 : 0.0},
            {"aquecedor_ligado", aquecedorLigado_ ? 1.0 : 0.0}};
}

// Restaura so as chaves que existem: chave ausente mantem o padrao
// (desligado) e chave desconhecida e ignorada. Memoria incompleta nunca
// inventa estado.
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

// Construtor: ganho finito e positivo e alvos finitos. Ganho zero ou negativo
// faria a politica nao reagir ou reagir ao contrario, e um alvo NaN ou
// infinito faria decidir() devolver lixo em vez de um percentual.
PoliticaProporcional::PoliticaProporcional(double alvoNivel,
                                           double alvoTemperatura, double ganho)
    : alvoNivel_(alvoNivel), alvoTemperatura_(alvoTemperatura), ganho_(ganho) {
    if (!std::isfinite(ganho) || ganho <= 0.0) {
        throw std::invalid_argument("ganho proporcional deve ser positivo e finito");
    }
    if (!std::isfinite(alvoNivel) || !std::isfinite(alvoTemperatura)) {
        throw std::invalid_argument("alvos da politica proporcional devem ser finitos");
    }
}

// erro = alvo - medido. Erro positivo (abaixo do alvo) gera atuacao; erro
// negativo (acima do alvo) daria atuacao negativa, que limitar() leva a 0.
// Ex.: alvo 50, nivel 40 -> erro 10 -> 5 x 10 = 50% de bomba.
Atuacao PoliticaProporcional::decidir(const EstadoProcesso& estado) {
    const double erroNivel = alvoNivel_ - estado.nivel;
    const double erroTemperatura = alvoTemperatura_ - estado.temperatura;
    return Atuacao{limitar(ganho_ * erroNivel), limitar(ganho_ * erroTemperatura)};
}

// Fabrica (montagem): traduz o nome vindo da linha de comando (--politica)
// no objeto concreto. Devolve unique_ptr<Politica>: quem chama fica dono do
// objeto e so enxerga a interface.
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
