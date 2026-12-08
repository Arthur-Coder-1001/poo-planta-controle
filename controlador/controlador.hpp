#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "alarmes.hpp"
#include "aquisicao.hpp"
#include "comando.hpp"
#include "politica.hpp"
#include "relogio.hpp"
#include "telemetria.hpp"

namespace controlador {

// Os quatro arquivos do contrato, montados a partir do diretorio de dados.
struct Caminhos {
    std::string planta;
    std::string comando;
    std::string telemetria;
    std::string estado;

    static Caminhos apartirDoDiretorio(const std::string& diretorio);
};

// O que aconteceu em um ciclo, para o log da CLI e para os testes.
struct ResultadoCiclo {
    long long ciclo = 0;
    bool comandoConfirmado = false;
    long long idConfirmado = 0;
    std::optional<ComandoAtuacao> solicitada;
    std::vector<Alarme> alarmes;
    std::int64_t idadeSegundos = 0;
};

// Contexto do padrao Strategy: conhece a interface Politica, nunca as politicas
// concretas. Trocar de politica nao muda uma linha desta classe.
//
// Limite de responsabilidade (tabela do enunciado): valida a aquisicao, aplica
// a politica, solicita a atuacao e emite telemetria. Nao desenha tela e nao
// inventa medicoes.
class Controlador {
    std::unique_ptr<Politica> politica_;
    AvaliadorAlarmes avaliador_;
    const Relogio& relogio_;
    Caminhos caminhos_;
    EmissorComando emissor_;

public:
    Controlador(std::unique_ptr<Politica> politica, AvaliadorAlarmes avaliador,
                const Relogio& relogio, Caminhos caminhos);

    const Politica& politica() const { return *politica_; }

    // Executa um ciclo completo: le, valida, decide, solicita e publica.
    // Propaga ErroArquivo, ErroJson ou FalhaAquisicao quando a aquisicao nao
    // pode ser aceita; nesse caso nada e publicado e o snapshot anterior de
    // telemetria continua intacto.
    ResultadoCiclo executarCiclo();
};

}  // namespace controlador
