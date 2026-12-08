// fixtura_aquisicao.hpp -- um planta.json de exemplo para os testes C++.

#pragma once
#include <sstream>
#include <string>

// Monta um documento de aquisicao valido, com campos ajustaveis. Serve para os
// testes partirem de um caso bom e alterarem um campo por vez: assim a causa
// da falha fica obvia.
inline std::string documentoPlanta(long long ciclo = 1,
                                   long long ultimoComando = 0,
                                   double nivel = 50.0,
                                   double temperatura = 26.0,
                                   const std::string& sessao = "sessao-teste") {
    std::ostringstream saida;
    // Numeros com duas casas fixas (50 -> "50.00"): assim os testes sabem o
    // texto exato que vai aparecer e podem troca-lo com find/substr.
    saida.setf(std::ios::fixed);
    saida.precision(2);
    // R"(...)" e string crua: as aspas do JSON nao precisam de barra.
    saida << R"({"versao": 1, "sessao": ")" << sessao << R"(", "ciclo": )" << ciclo
          << R"(, "timestamp": "2026-01-01T00:00:00Z", "leituras": [)"
          << R"({"tag": "LT-01", "tipo": "nivel", "valor": )" << nivel
          << R"(, "unidade": "%", "status": "operando"}, )"
          << R"({"tag": "TT-01", "tipo": "temperatura", "valor": )" << temperatura
          << R"(, "unidade": "C", "status": "operando"}], )"
          << R"("atuadores": {"bomba": 0.0, "aquecedor": 0.0}, "ultimo_comando": )"
          << ultimoComando
          << R"(, "erro_comando": null, "motivo_seguro": null})";
    return saida.str();
}

// Instante do timestamp da fixtura, em segundos desde a epoca.
// 1767225600 = 2026-01-01T00:00:00Z. Usado com RelogioFixo nos testes de idade.
inline long long instanteDaFixtura() { return 1767225600LL; }
