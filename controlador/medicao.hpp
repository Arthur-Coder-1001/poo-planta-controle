#pragma once
#include <string>

namespace controlador {

// Faixa fechada de valores aceitos por uma grandeza.
struct Faixa {
    double minimo;
    double maximo;
    bool contem(double valor) const;
};

// Uma leitura do contrato: tag, tipo, valor, unidade e status.
//
// Invariante da classe: valor_ sempre esta dentro de faixa_ e e finito. Quem
// constroi uma Medicao recebe um objeto valido ou uma excecao; nunca um objeto
// pela metade. O estado e privado, e so atualizar() pode muda-lo.
class Medicao {
    std::string tag_;
    std::string tipo_;
    std::string unidade_;
    std::string status_;
    Faixa faixa_;
    double valor_;

public:
    // Lanca std::invalid_argument quando tag esta vazia, a faixa e invertida
    // ou o valor esta fora da faixa. Na construcao nao existe estado anterior
    // para preservar, entao a falha interrompe o fluxo (capitulo 10).
    Medicao(std::string tag, std::string tipo, std::string unidade,
            std::string status, Faixa faixa, double valor);

    // Recusa de atualizacao, nao falha de aquisicao: devolve false e mantem o
    // valor anterior. E a regra "leituras invalidas nao viram medicoes novas"
    // do enunciado, e o mesmo criterio do SensorNivel.atualizar do capitulo 10.
    bool atualizar(double valor);

    const std::string& tag() const { return tag_; }
    const std::string& tipo() const { return tipo_; }
    const std::string& unidade() const { return unidade_; }
    const std::string& status() const { return status_; }
    const Faixa& faixa() const { return faixa_; }
    double valor() const { return valor_; }
};

}  // namespace controlador
