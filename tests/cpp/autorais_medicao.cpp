#include <cmath>
#include <iostream>
#include <stdexcept>

#include "medicao.hpp"
#include "verificar.hpp"

using controlador::Faixa;
using controlador::Medicao;

// Objeto verificado: Medicao (controlador/medicao.hpp).
// Responsabilidade: manter uma leitura sempre dentro da faixa declarada.
int main() {
    try {
        const Faixa faixa{0.0, 100.0};

        // CASO COMUM: guarda o valor recebido e a identidade da leitura.
        Medicao nivel("LT-01", "nivel", "%", "operando", faixa, 50.0);
        verificar(nivel.valor() == 50.0, "construtor perdeu o valor inicial");
        verificar(nivel.tag() == "LT-01", "construtor perdeu a tag");
        verificar(nivel.unidade() == "%", "construtor perdeu a unidade");

        // FRONTEIRA: os dois extremos da faixa sao validos.
        verificar(nivel.atualizar(0.0), "limite inferior deve ser aceito");
        verificar(nivel.valor() == 0.0, "limite inferior nao foi guardado");
        verificar(nivel.atualizar(100.0), "limite superior deve ser aceito");
        verificar(nivel.valor() == 100.0, "limite superior nao foi guardado");

        // FALHA + PRESERVACAO DE ESTADO: recusa devolve false e nao corrompe.
        verificar(!nivel.atualizar(-1.0), "valor abaixo da faixa deve ser recusado");
        verificar(nivel.valor() == 100.0, "recusa deve preservar o estado anterior");
        verificar(!nivel.atualizar(100.5), "valor acima da faixa deve ser recusado");
        verificar(nivel.valor() == 100.0, "recusa acima da faixa corrompeu o estado");

        // FALHA: nao numero. NaN nao pertence a nenhuma faixa.
        verificar(!nivel.atualizar(std::nan("")), "NaN deve ser recusado");
        verificar(nivel.valor() == 100.0, "NaN corrompeu o estado");

        // FALHA NA CONSTRUCAO: aqui nao existe estado anterior para preservar,
        // entao a classe lanca em vez de devolver false (capitulo 10).
        verificarLanca<std::invalid_argument>(
            [&] { Medicao("LT-01", "nivel", "%", "operando", faixa, 120.0); },
            "construir fora da faixa deve lancar");
        verificarLanca<std::invalid_argument>(
            [&] { Medicao("", "nivel", "%", "operando", faixa, 10.0); },
            "tag vazia deve lancar");
        verificarLanca<std::invalid_argument>(
            [&] { Medicao("LT-01", "nivel", "%", "operando", Faixa{100.0, 0.0}, 10.0); },
            "faixa invertida deve lancar");

        std::cout << "OK: Medicao - caso comum, fronteiras, recusa e preservacao\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
