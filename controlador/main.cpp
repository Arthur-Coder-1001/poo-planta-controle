// main.cpp -- o programa "controlador" que roda no terminal.
//
// Exemplos de uso:
//   ./build/controlador --dados dados --uma-vez            (um ciclo e sai)
//   ./build/controlador --dados dados --politica proporcional   (laco continuo)
//
// Codigos de saida: 0 = ok; 1 = o ciclo falhou (arquivo ausente, JSON
// invalido, aquisicao fora do contrato, politica desconhecida); 2 = linha de
// comando errada.

#include <cerrno>      // errno: avisa numero fora da faixa
#include <chrono>      // std::chrono::milliseconds
#include <cmath>       // std::isfinite
#include <cstdlib>     // std::strtod, std::strtoll
#include <exception>
#include <iostream>
#include <string>
#include <thread>      // std::this_thread::sleep_for

#include "alarmes.hpp"
#include "controlador.hpp"
#include "politica.hpp"
#include "relogio.hpp"

// Ponto de entrada. Responsabilidade unica: ler a linha de comando, montar os
// objetos e repassar o trabalho. Nenhuma regra de controle mora aqui, por isso
// os testes autorais podem ligar as classes sem este main (o Makefile exclui
// main.o da biblioteca usada pelos testes).
namespace {

// Opcoes da linha de comando, ja com os valores padrao.
struct Opcoes {
    std::string dados = "dados";           // pasta dos arquivos JSON
    std::string politica = "histerese";    // estrategia de controle
    bool umaVez = false;                   // true: um ciclo e encerra
    double intervalo = 1.0;                // segundos entre ciclos (modo continuo)
    long long limiteObsolescencia = 10;    // segundos ate AQUISICAO_OBSOLETA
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

// Maior intervalo aceito (1 hora). Tambem garante que intervalo * 1000 cabe
// em long long na conversao para milissegundos.
constexpr double kIntervaloMaximo = 3600.0;

// Le um numero real do texto INTEIRO: "1.5" ok; "abc", "1.5x", "", NaN e
// infinito sao recusados. fim aponta para onde strtod parou de ler.
bool lerReal(const char* texto, double& valor) {
    char* fim = nullptr;
    errno = 0;
    const double lido = std::strtod(texto, &fim);
    if (fim == texto || *fim != '\0' || errno != 0 || !std::isfinite(lido)) {
        return false;
    }
    valor = lido;
    return true;
}

// Mesmo cuidado para inteiro: "10" ok; "10abc", "abc" e estouro recusados.
bool lerInteiro(const char* texto, long long& valor) {
    char* fim = nullptr;
    errno = 0;
    const long long lido = std::strtoll(texto, &fim, 10);
    if (fim == texto || *fim != '\0' || errno != 0) {
        return false;
    }
    valor = lido;
    return true;
}

// Devolve false quando a linha de comando esta errada.
// Os numeros sao lidos por inteiro: texto que nao e numero ("abc"), numero
// com lixo no fim ("10abc"), NaN, infinito ou intervalo acima de 1 hora sao
// recusados com codigo 2, em vez de virarem 0 em silencio.
bool interpretarOpcoes(int argc, char* argv[], Opcoes& opcoes, bool& pediuAjuda) {
    for (int indice = 1; indice < argc; ++indice) {
        const std::string argumento = argv[indice];
        const bool temValor = indice + 1 < argc;   // existe algo depois da opcao?
        if (argumento == "--ajuda") {
            pediuAjuda = true;
            return true;
        }
        if (argumento == "--uma-vez") {
            opcoes.umaVez = true;
        } else if (argumento == "--dados" && temValor) {
            opcoes.dados = argv[++indice];   // ++indice: consome o valor da opcao
        } else if (argumento == "--politica" && temValor) {
            opcoes.politica = argv[++indice];
        } else if (argumento == "--intervalo" && temValor) {
            if (!lerReal(argv[++indice], opcoes.intervalo)) {
                std::cerr << "--intervalo precisa de um numero: " << argv[indice] << '\n';
                return false;
            }
        } else if (argumento == "--limite-obsolescencia" && temValor) {
            if (!lerInteiro(argv[++indice], opcoes.limiteObsolescencia)) {
                std::cerr << "--limite-obsolescencia precisa de um inteiro: "
                          << argv[indice] << '\n';
                return false;
            }
        } else {
            std::cerr << "argumento desconhecido ou sem valor: " << argumento << '\n';
            return false;
        }
    }
    if (opcoes.intervalo < 0.0 || opcoes.limiteObsolescencia < 0) {
        std::cerr << "intervalo e limite-obsolescencia nao podem ser negativos\n";
        return false;
    }
    if (opcoes.intervalo > kIntervaloMaximo) {
        std::cerr << "intervalo acima de " << kIntervaloMaximo << " segundos\n";
        return false;
    }
    return true;
}

// Uma linha de log por ciclo, ex.:
// ciclo=2 politica=histerese idade=0s pedido id=2 bomba=100 aquecedor=0 | confirmado id=1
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

    // Montagem dos objetos (composicao): aqui, e so aqui, se escolhem as
    // pecas concretas -- relogio do sistema, politica pelo nome, limites.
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
                // Ex.: planta.json ausente ou invalido neste instante. O
                // snapshot anterior de telemetria fica como estava.
                std::cerr << "aquisicao recusada: " << erro.what() << std::endl;
            }
            std::this_thread::sleep_for(espera);
        }
    } catch (const std::exception& erro) {
        // Erro de montagem ou de ciclo no modo --uma-vez: diagnostico + codigo 1.
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
