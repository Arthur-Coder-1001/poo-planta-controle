#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"
#include "comando.hpp"
#include "json.hpp"

namespace controlador {

// Monta o documento de telemetria: copia os campos da aquisicao exatamente
// como vieram (preservando a origem) e acrescenta as extensoes documentadas.
//
// Extensoes sobre o contrato base, registradas no README:
//   alarmes                        lista obrigatoria do contrato
//   atuacao_solicitada             o que o controlador PEDIU neste ciclo
//   confirmacao                    se a planta confirmou o id anterior
//   idade_segundos                 idade da aquisicao no momento da publicacao
//   limite_obsolescencia_segundos  limite usado para o alarme de obsolescencia
//   politica                       nome da politica de controle ativa
//
// "atuadores" continua sendo a atuacao OBSERVADA na planta. O contrato exige
// que observado e solicitado fiquem em campos distintos, e eles ficam.
Json montarTelemetria(const Aquisicao& aquisicao,
                      const std::vector<Alarme>& alarmes,
                      const std::optional<ComandoAtuacao>& solicitada,
                      const Confirmacao& confirmacao,
                      std::int64_t idadeSegundos,
                      std::int64_t limiteObsolescencia,
                      const std::string& nomePolitica);

// Publica a telemetria de forma atomica em dados/telemetria.json.
void publicarTelemetria(const std::string& caminho, const Json& telemetria);

}  // namespace controlador
