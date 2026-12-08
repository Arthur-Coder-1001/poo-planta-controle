// alarmes.hpp -- as REGRAS de alarme (o formato do alarme mora em alarme.hpp).
//
// Requisito 7 do enunciado: "pelo menos dois alarmes relevantes, com regra e
// fronteira explicitas, alem do diagnostico de aquisicao indisponivel ou
// obsoleta". Aqui ha os dois alarmes de processo (NIVEL_ALTO e
// TEMPERATURA_ALTA) e o diagnostico de obsolescencia (AQUISICAO_OBSOLETA).

#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"

namespace controlador {

// Limites de alarme. Ficam num objeto de configuracao para a regra poder ser
// testada com valores escolhidos, e nao com os limites de producao.
// Valores de producao: nivel 90%, temperatura 80C, idade 10 s (o limite de
// idade pode ser trocado com --limite-obsolescencia).
struct LimitesAlarme {
    double nivelAlto = 90.0;
    double temperaturaAlta = 80.0;
    std::int64_t idadeMaximaSegundos = 10;
};

// Concentra as regras de alarme num lugar so. A aula de modularidade mostra o
// custo de espalhar um limite por tres sistemas: muda-se um e os outros ficam
// mentindo. Aqui o limite mora apenas aqui.
//
// Fronteiras explicitas, porque viram caso de teste:
//   NIVEL_ALTO          dispara quando nivel        >= nivelAlto
//   TEMPERATURA_ALTA    dispara quando temperatura  >= temperaturaAlta
//   AQUISICAO_OBSOLETA  dispara quando idade        >  idadeMaximaSegundos
//
// Com os valores de producao: nivel 90.0 dispara e 89.99 nao; temperatura
// 80.0 dispara e 79.99 nao; idade 11 s dispara e 10 s nao.
class AvaliadorAlarmes {
    LimitesAlarme limites_;

public:
    // "explicit": impede converter LimitesAlarme em avaliador sem querer.
    // O argumento padrao permite criar com os limites de producao: AvaliadorAlarmes{}.
    explicit AvaliadorAlarmes(LimitesAlarme limites = LimitesAlarme{})
        : limites_(limites) {}

    const LimitesAlarme& limites() const { return limites_; }

    // Devolve a lista de alarmes ATIVOS nesta aquisicao (vazia se nenhum).
    // Ordem estavel: grandezas primeiro, diagnostico de aquisicao por ultimo.
    std::vector<Alarme> avaliar(const Aquisicao& aquisicao,
                                std::int64_t idadeSegundos) const;
};

}  // namespace controlador
