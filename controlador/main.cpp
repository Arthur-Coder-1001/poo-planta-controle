#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <thread>

#include "alarmes.hpp"
#include "controlador.hpp"
#include "politica.hpp"
#include "relogio.hpp"

// Ponto de entrada. Responsabilidade unica: ler a linha de comando, montar os
// objetos e repassar o trabalho. Nenhuma regra de controle mora aqui, por isso
// os testes autorais podem ligar as classes sem este main (o Makefile exclui
// main.o da biblioteca usada pelos testes).
namespace {

struct Opcoes {
    std::string dados = "dados";
    std::string politica = "histerese";
    bool umaVez = false;
    double intervalo = 1.0;
    long long limiteObsolescencia = 10;
};

void imprimirAjuda() {
    std::cout
        << "Uso: controlador [opcoes]\n"
        << "  --dados DIR                 diretorio dos arquivos JSON (padrao: dados)\n"
        << "  --uma-vez                   executa um ciclo e encerra\n"
        << "  --politica NOME             histerese (padrao) ou proporcional\n"
        << "  --intervalo SEGUNDOS        espera entre ciclos no modo continuo\n"
        << "  --limite-obsolescencia SEG  idade maxima da aquisicao (padrao: 10)\n"
        << "  --ajuda                     mostra esta mensagem\n";
}

// Devolve false quando a linha de comando esta errada.
bool interpretarOpcoes(int argc, char* argv[], Opcoes& opcoes, bool& pediuAjuda) {
    for (int indice = 1; indice < argc; ++indice) {
        const std::string argumento = argv[indice];
        const bool temValor = indice + 1 < argc;
        if (argumento == "--ajuda") {
            pediuAjuda = true;
            return true;
        }
        if (argumento == "--uma-vez") {
            opcoes.umaVez = true;
        } else if (argumento == "--dados" && temValor) {
            opcoes.dados = argv[++indice];
        } else if (argumento == "--politica" && temValor) {
            opcoes.politica = argv[++indice];
        } else if (argumento == "--intervalo" && temValor) {
            opcoes.intervalo = std::strtod(argv[++indice], nullptr);
        } else if (argumento == "--limite-obsolescencia" && temValor) {
            opcoes.limiteObsolescencia = std::strtoll(argv[++indice], nullptr, 10);
        } else {
            std::cerr << "argumento desconhecido ou sem valor: " << argumento << '\n';
            return false;
        }
    }
    if (opcoes.intervalo < 0.0 || opcoes.limiteObsolescencia < 0) {
        std::cerr << "intervalo e limite-obsolescencia nao podem ser negativos\n";
        return false;
    }
    return true;
}

void relatar(const controlador::ResultadoCiclo& resultado,
             const std::string& nomePolitica) {
    std::cout << "ciclo=" << resultado.ciclo << " politica=" << nomePolitica
              << " idade=" << resultado.idadeSegundos << "s";
    if (resultado.solicitada.has_value()) {
        std::cout << " pedido id=" << resultado.solicitada->id()
                  << " bomba=" << resultado.solicitada->bomba()
                  << " aquecedor=" << resultado.solicitada->aquecedor();
    } else {
        std::cout << " sem comando novo (ciclo ja processado)";
    }
    if (resultado.comandoConfirmado) {
        std::cout << " | confirmado id=" << resultado.idConfirmado;
    }
    for (const controlador::Alarme& alarme : resultado.alarmes) {
        std::cout << " | ALARME " << alarme.codigo;
    }
    std::cout << std::endl;
}

}  // namespace

int main(int argc, char* argv[]) {
    Opcoes opcoes;
    bool pediuAjuda = false;
    if (!interpretarOpcoes(argc, argv, opcoes, pediuAjuda)) {
        return 2;
    }
    if (pediuAjuda) {
        imprimirAjuda();
        return 0;
    }

    const controlador::RelogioSistema relogio;
    controlador::LimitesAlarme limites;
    limites.idadeMaximaSegundos = opcoes.limiteObsolescencia;

    try {
        controlador::Controlador maquina(
            controlador::criarPolitica(opcoes.politica),
            controlador::AvaliadorAlarmes(limites), relogio,
            controlador::Caminhos::apartirDoDiretorio(opcoes.dados));

        if (opcoes.umaVez) {
            // Um ciclo: falha na aquisicao precisa chegar ao codigo de saida,
            // porque e assim que a automacao percebe o problema.
            relatar(maquina.executarCiclo(), maquina.politica().nome());
            return 0;
        }

        // Modo continuo: uma falha de aquisicao e diagnosticada e o laco
        // continua, para demonstrar recuperacao sem reiniciar o processo.
        const auto espera = std::chrono::milliseconds(
            static_cast<long long>(opcoes.intervalo * 1000.0));
        std::cout << "Controlador iniciado: politica=" << maquina.politica().nome()
                  << " dados=" << opcoes.dados << std::endl;
        while (true) {
            try {
                relatar(maquina.executarCiclo(), maquina.politica().nome());
            } catch (const std::exception& erro) {
                std::cerr << "aquisicao recusada: " << erro.what() << std::endl;
            }
            std::this_thread::sleep_for(espera);
        }
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
