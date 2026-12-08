// alarme.hpp -- o formato de UM alarme publicado na telemetria.
//
// Exemplo do contrato (secao 4):
//   {"codigo": "NIVEL_BAIXO", "mensagem": "Nivel abaixo da faixa definida",
//    "severidade": "aviso"}

#pragma once
#include <string>

namespace controlador {

// O alarme como DADO: e parte do contrato da telemetria (codigo, mensagem e
// severidade), nao uma regra.
//
// Este tipo mora num modulo so dele de proposito. A telemetria precisa do tipo
// para publicar a lista; o AvaliadorAlarmes precisa do tipo para produzi-la.
// Se o tipo morasse junto das regras, a telemetria dependeria do avaliador, e
// publicar passaria a depender de decidir -- duas responsabilidades que o
// enunciado separa.
struct Alarme {
    std::string codigo;       // identificador fixo, ex.: "NIVEL_ALTO"
    std::string mensagem;     // texto para o operador ler
    std::string severidade;   // gravidade: "alta" ou "media" neste projeto
};

}  // namespace controlador
