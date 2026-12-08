#pragma once
#include <cstdint>
#include <string>

namespace controlador {

// Abstracao de tempo. Existe para o teste poder decidir que horas sao: sem
// isso, verificar obsolescencia exigiria esperar o tempo passar de verdade.
// E a injecao de dependencia (o D de SOLID) aplicada ao relogio.
class Relogio {
public:
    virtual ~Relogio() = default;
    // Segundos desde 1970-01-01T00:00:00Z (relogio de parede, nao monotonico:
    // precisa ser comparavel com o timestamp que a planta escreveu).
    virtual std::int64_t agoraEmSegundos() const = 0;
};

// Implementacao de producao: le o relogio do sistema.
class RelogioSistema : public Relogio {
public:
    std::int64_t agoraEmSegundos() const override;
};

// Implementacao para teste: devolve sempre o instante configurado.
class RelogioFixo : public Relogio {
    std::int64_t instante_;

public:
    explicit RelogioFixo(std::int64_t instante) : instante_(instante) {}
    void definir(std::int64_t instante) { instante_ = instante; }
    std::int64_t agoraEmSegundos() const override { return instante_; }
};

// Converte "AAAA-MM-DDTHH:MM:SSZ" em segundos desde a epoca. Lanca
// std::invalid_argument quando o formato nao e o do contrato.
std::int64_t interpretarInstanteUtc(const std::string& texto);

// Formata segundos desde a epoca como "AAAA-MM-DDTHH:MM:SSZ".
std::string formatarInstanteUtc(std::int64_t segundos);

}  // namespace controlador
