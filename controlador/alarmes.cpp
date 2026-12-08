// alarmes.cpp -- aplica as regras de alarme a uma aquisicao.

#include "alarmes.hpp"

#include <sstream>

namespace controlador {
namespace {

// Formata o numero com uma casa para a mensagem: 90 -> "90.0".
std::string comUmaCasa(double valor) {
    std::ostringstream saida;
    saida.setf(std::ios::fixed);
    saida.precision(1);
    saida << valor;
    return saida.str();
}

}  // namespace

// Cada regra e independente: varios alarmes podem estar ativos ao mesmo tempo.
// O avaliador nao guarda estado; a mesma aquisicao gera sempre a mesma lista.
std::vector<Alarme> AvaliadorAlarmes::avaliar(const Aquisicao& aquisicao,
                                              std::int64_t idadeSegundos) const {
    std::vector<Alarme> alarmes;

    // Regra 1: nivel alto (risco de transbordar). Fronteira: >= nivelAlto.
    const Medicao* nivel = aquisicao.porTipo("nivel");
    if (nivel != nullptr && nivel->valor() >= limites_.nivelAlto) {
        alarmes.push_back(Alarme{
            "NIVEL_ALTO",
            "Nivel em " + comUmaCasa(nivel->valor()) + "% (limite " +
                comUmaCasa(limites_.nivelAlto) + "%)",
            "alta"});
    }

    // Regra 2: temperatura alta (superaquecimento). Fronteira: >= temperaturaAlta.
    const Medicao* temperatura = aquisicao.porTipo("temperatura");
    if (temperatura != nullptr &&
        temperatura->valor() >= limites_.temperaturaAlta) {
        alarmes.push_back(Alarme{
            "TEMPERATURA_ALTA",
            "Temperatura em " + comUmaCasa(temperatura->valor()) + "C (limite " +
                comUmaCasa(limites_.temperaturaAlta) + "C)",
            "alta"});
    }

    // Diagnostico de aquisicao obsoleta. Separado dos alarmes de processo
    // porque nao fala do tanque, fala da comunicacao.
    // Fronteira: idade > limite (exatamente no limite ainda e aceitavel).
    if (idadeSegundos > limites_.idadeMaximaSegundos) {
        alarmes.push_back(Alarme{
            "AQUISICAO_OBSOLETA",
            "Aquisicao com " + std::to_string(idadeSegundos) +
                "s, acima do limite de " +
                std::to_string(limites_.idadeMaximaSegundos) + "s",
            "media"});
    }

    return alarmes;
}

}  // namespace controlador
