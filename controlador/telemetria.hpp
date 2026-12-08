// telemetria.hpp -- a SAIDA do controlador para o supervisorio.
//
// Onde entra no sistema: no fim de cada ciclo o controlador grava
// dados/telemetria.json, que o Streamlit le. O contrato (secao 4) diz o que
// esse documento precisa ter: os campos da aquisicao copiados como vieram,
// mais a lista "alarmes". O controlador acrescenta alguns campos proprios,
// listados abaixo e documentados no README.
//
// Este modulo so MONTA e PUBLICA. Quem decide alarmes e atuacao sao outros
// modulos (alarmes, politicas, comando): aqui ninguem toma decisao, so se
// escreve o resultado das decisoes.

#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "alarme.hpp"      // Alarme: codigo, mensagem, severidade
#include "aquisicao.hpp"   // Aquisicao: o que foi lido da planta
#include "comando.hpp"     // ComandoAtuacao e Confirmacao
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
//
// "solicitada" e std::optional porque nem todo ciclo gera comando novo (ex.:
// a mesma aquisicao relida); nesse caso o campo sai como null.
Json montarTelemetria(const Aquisicao& aquisicao,
                      const std::vector<Alarme>& alarmes,
                      const std::optional<ComandoAtuacao>& solicitada,
                      const Confirmacao& confirmacao,
                      std::int64_t idadeSegundos,
                      std::int64_t limiteObsolescencia,
                      const std::string& nomePolitica);

// Publica a telemetria de forma atomica em dados/telemetria.json.
// Usa gravarAtomico (arquivo temporario + renomear): o Streamlit nunca le um
// arquivo pela metade, e um ciclo que falha antes daqui nao apaga o ultimo
// snapshot valido.
void publicarTelemetria(const std::string& caminho, const Json& telemetria);

}  // namespace controlador
