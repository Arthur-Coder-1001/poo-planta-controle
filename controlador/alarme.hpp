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
    std::string codigo;
    std::string mensagem;
    std::string severidade;
};

}  // namespace controlador
