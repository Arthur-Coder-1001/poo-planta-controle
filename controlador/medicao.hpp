// medicao.hpp -- o menor bloco do dominio: UMA leitura de um instrumento.
//
// Onde entra no sistema: a planta escreve em planta.json uma lista "leituras",
// e cada item dessa lista (LT-01 = nivel, TT-01 = temperatura) vira, dentro do
// controlador, um objeto Medicao. Todo o resto do controlador (politica,
// alarmes, telemetria) trabalha com Medicao ja validada, nunca com o JSON cru.
//
// Conceitos da disciplina que aparecem aqui:
//   - encapsulamento: os atributos sao privados; ninguem de fora consegue
//     colocar um valor invalido dentro do objeto;
//   - invariante de classe: uma regra que vale durante toda a vida do objeto
//     (aqui: "o valor esta dentro da faixa e e finito");
//   - "leituras invalidas nao viram medicoes novas" (enunciado, requisito 6).

#pragma once   // impede que o cabecalho seja incluido duas vezes na mesma compilacao
#include <string>

namespace controlador {   // todas as classes do controlador moram neste namespace

// Faixa fechada [minimo, maximo] de valores aceitos por uma grandeza.
// E uma struct (tudo publico) porque e so um par de numeros, sem regra propria
// para proteger alem da verificacao feita em contem().
struct Faixa {
    double minimo;   // menor valor aceito (incluso)
    double maximo;   // maior valor aceito (incluso)

    // true quando o valor e finito e esta entre minimo e maximo (incluindo
    // os dois extremos). NaN e infinito sempre ficam de fora.
    bool contem(double valor) const;
};

// Uma leitura do contrato: tag, tipo, valor, unidade e status
// (os mesmos campos de cada item de "leituras" em docs/CONTRATO.md).
//
// Invariante da classe: valor_ sempre esta dentro de faixa_ e e finito. Quem
// constroi uma Medicao recebe um objeto valido ou uma excecao; nunca um objeto
// pela metade. O estado e privado, e so atualizar() pode muda-lo.
class Medicao {
    // Atributos privados (em class, o padrao e private). Ficam com "_" no fim
    // do nome para diferenciar atributo de parametro/variavel local.
    std::string tag_;       // identificador do instrumento, ex.: "LT-01"
    std::string tipo_;      // grandeza medida, ex.: "nivel" ou "temperatura"
    std::string unidade_;   // unidade do valor, ex.: "%" ou "C"
    std::string status_;    // estado do instrumento informado pela planta, ex.: "operando"
    Faixa faixa_;           // faixa valida para esta grandeza (contrato: 0 a 100)
    double valor_;          // ultimo valor aceito; nunca fica fora de faixa_

public:
    // Construtor: monta a medicao ja conferindo as regras.
    // Lanca std::invalid_argument quando tag esta vazia, a faixa e invertida
    // ou o valor esta fora da faixa. Na construcao nao existe estado anterior
    // para preservar, entao a falha interrompe o fluxo (capitulo 10).
    Medicao(std::string tag, std::string tipo, std::string unidade,
            std::string status, Faixa faixa, double valor);

    // Troca o valor por um novo, mas so se o novo for valido.
    // Recusa de atualizacao, nao falha de aquisicao: devolve false e mantem o
    // valor anterior. E a regra "leituras invalidas nao viram medicoes novas"
    // do enunciado, e o mesmo criterio do SensorNivel.atualizar do capitulo 10.
    bool atualizar(double valor);

    // Metodos de leitura (getters). Sao "const": prometem nao alterar o
    // objeto. As strings voltam por referencia constante (const std::string&)
    // para evitar copia e impedir que quem chama altere o texto interno.
    const std::string& tag() const { return tag_; }
    const std::string& tipo() const { return tipo_; }
    const std::string& unidade() const { return unidade_; }
    const std::string& status() const { return status_; }
    const Faixa& faixa() const { return faixa_; }
    double valor() const { return valor_; }
    // Nao existe setter publico para valor_: a unica porta de entrada e
    // atualizar(), que confere a faixa. E isso que garante a invariante.
};

}  // namespace controlador
