// controlador.hpp -- a classe que JUNTA as pecas de um ciclo de controle.
//
// Onde entra no sistema: o main monta um Controlador e chama executarCiclo()
// uma vez (--uma-vez) ou em laco (modo continuo). Cada chamada faz o ciclo
// inteiro: le planta.json, confere a confirmacao, pede a decisao a politica,
// emite o comando, avalia alarmes e publica a telemetria.
//
// Ele so coordena: cada regra mora no seu modulo (aquisicao, politica,
// comando, alarmes, telemetria). Por isso esta classe e curta.

#pragma once
#include <cstdint>
#include <memory>     // std::unique_ptr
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
    std::string planta;       // entrada: escrito pela planta
    std::string comando;      // saida: comando_planta.json
    std::string telemetria;   // saida: telemetria.json (lido pelo Streamlit)
    std::string estado;       // memoria: controlador_estado.json

    // "dados" -> "dados/planta.json", "dados/comando_planta.json", ...
    static Caminhos apartirDoDiretorio(const std::string& diretorio);
};

// O que aconteceu em um ciclo, para o log da CLI e para os testes.
struct ResultadoCiclo {
    long long ciclo = 0;                         // ciclo da aquisicao tratada
    bool comandoConfirmado = false;              // a planta confirmou o id aguardado?
    long long idConfirmado = 0;                  // qual id (0 = nenhum)
    std::optional<ComandoAtuacao> solicitada;    // comando novo (nullopt = ciclo ja processado)
    std::vector<Alarme> alarmes;                 // alarmes ativos
    std::int64_t idadeSegundos = 0;              // idade da aquisicao
};

// Contexto do padrao Strategy: conhece a interface Politica, nunca as politicas
// concretas. Trocar de politica nao muda uma linha desta classe.
//
// Limite de responsabilidade (tabela do enunciado): valida a aquisicao, aplica
// a politica, solicita a atuacao e emite telemetria. Nao desenha tela e nao
// inventa medicoes.
class Controlador {
    std::unique_ptr<Politica> politica_;   // a estrategia escolhida (dona unica)
    AvaliadorAlarmes avaliador_;           // regras de alarme
    const Relogio& relogio_;               // abstracao do relogio (DIP)
    Caminhos caminhos_;                    // onde ler e gravar
    EmissorComando emissor_;               // quem grava comando e memoria

public:
    // Recebe as dependencias prontas (injecao pelo construtor): o main decide
    // QUAL politica e QUAL relogio; os testes podem passar outros.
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
