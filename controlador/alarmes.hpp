#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "alarme.hpp"
#include "aquisicao.hpp"

namespace controlador {

// Limites de alarme. Ficam num objeto de configuracao para a regra poder ser
// testada com valores escolhidos, e nao com os limites de producao.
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
class AvaliadorAlarmes {
    LimitesAlarme limites_;

public:
    explicit AvaliadorAlarmes(LimitesAlarme limites = LimitesAlarme{})
        : limites_(limites) {}

    const LimitesAlarme& limites() const { return limites_; }

    // Ordem estavel: grandezas primeiro, diagnostico de aquisicao por ultimo.
    std::vector<Alarme> avaliar(const Aquisicao& aquisicao,
                                std::int64_t idadeSegundos) const;
};

}  // namespace controlador
