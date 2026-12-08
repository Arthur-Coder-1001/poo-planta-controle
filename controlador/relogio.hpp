// relogio.hpp -- de onde o controlador tira "que horas sao agora" e como ele
// le/escreve o timestamp do contrato.
//
// Para que serve no sistema: o enunciado (requisito 6) pede tratar "dados
// antigos". Para saber se uma aquisicao e antiga, o controlador compara o
// timestamp que a planta escreveu com o instante atual:
//     idade = agora - timestamp da aquisicao
// Se a idade passar do limite de obsolescencia, a aquisicao e considerada velha.
//
// Conceitos da disciplina (modulo 02 - Principios e primeiros testes):
//   - DIP (inversao de dependencia): quem precisa de tempo depende da
//     abstracao Relogio, nao do relogio do sistema operacional;
//   - duble de teste: RelogioFixo e um relogio "de mentira" que o teste
//     controla, para verificar obsolescencia sem esperar o tempo passar;
//   - polimorfismo: as duas implementacoes sao usadas pela mesma interface.

#pragma once
#include <cstdint>   // std::int64_t: inteiro de 64 bits (segundos cabem com folga)
#include <string>

namespace controlador {

// Abstracao de tempo (classe abstrata = interface em C++). Existe para o teste
// poder decidir que horas sao: sem isso, verificar obsolescencia exigiria
// esperar o tempo passar de verdade.
// E a injecao de dependencia (o D de SOLID) aplicada ao relogio.
class Relogio {
public:
    // Destrutor virtual: obrigatorio em classe base usada por ponteiro ou
    // referencia, para que o destrutor da classe filha tambem seja chamado.
    virtual ~Relogio() = default;

    // "= 0" torna o metodo puro: Relogio nao pode ser instanciado, so as
    // classes filhas que implementam este metodo.
    // Segundos desde 1970-01-01T00:00:00Z (relogio de parede, nao monotonico:
    // precisa ser comparavel com o timestamp que a planta escreveu).
    virtual std::int64_t agoraEmSegundos() const = 0;
};

// Implementacao de producao: le o relogio do sistema.
// E a que o programa de verdade (main.cpp) usa.
class RelogioSistema : public Relogio {
public:
    std::int64_t agoraEmSegundos() const override;   // override: confere que sobrescreve
};

// Implementacao para teste (duble): devolve sempre o instante configurado.
// O teste escolhe "agora" e pode avancar o tempo com definir().
class RelogioFixo : public Relogio {
    std::int64_t instante_;   // o "agora" escolhido pelo teste

public:
    // explicit: impede conversao automatica de numero para RelogioFixo.
    explicit RelogioFixo(std::int64_t instante) : instante_(instante) {}
    void definir(std::int64_t instante) { instante_ = instante; }
    std::int64_t agoraEmSegundos() const override { return instante_; }
};

// Converte "AAAA-MM-DDTHH:MM:SSZ" em segundos desde a epoca (1970-01-01 UTC).
// Aceita SOMENTE o formato exato do contrato: 20 caracteres, zeros a
// esquerda, data que existe no calendario e nada depois do "Z". Qualquer
// outro texto lanca std::invalid_argument -- um timestamp torto daria uma
// idade errada e a tela mostraria dado velho como se fosse atual.
std::int64_t interpretarInstanteUtc(const std::string& texto);

// Operacao inversa: formata segundos desde a epoca como "AAAA-MM-DDTHH:MM:SSZ".
std::string formatarInstanteUtc(std::int64_t segundos);

}  // namespace controlador
