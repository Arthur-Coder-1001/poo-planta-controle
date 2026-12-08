// controlador.cpp -- o ciclo de controle, passo a passo.

#include "controlador.hpp"

#include <utility>

namespace controlador {

// Monta os quatro caminhos, acrescentando "/" ao diretorio se faltar.
Caminhos Caminhos::apartirDoDiretorio(const std::string& diretorio) {
    const std::string base =
        diretorio.empty() || diretorio.back() == '/' ? diretorio : diretorio + "/";
    Caminhos caminhos;
    caminhos.planta = base + "planta.json";
    caminhos.comando = base + "comando_planta.json";
    caminhos.telemetria = base + "telemetria.json";
    caminhos.estado = base + "controlador_estado.json";
    return caminhos;
}

// Construtor: std::move transfere a posse da politica (unique_ptr nao copia).
// Sem politica nao ha controlador: o objeto nao e criado.
Controlador::Controlador(std::unique_ptr<Politica> politica,
                         AvaliadorAlarmes avaliador, const Relogio& relogio,
                         Caminhos caminhos)
    : politica_(std::move(politica)),
      avaliador_(avaliador),
      relogio_(relogio),
      caminhos_(std::move(caminhos)),
      emissor_(caminhos_.comando, caminhos_.estado) {
    if (politica_ == nullptr) {
        throw std::invalid_argument("controlador exige uma politica");
    }
}

ResultadoCiclo Controlador::executarCiclo() {
    // 1. Aquisicao. Qualquer problema aqui interrompe o ciclo por excecao, e
    //    nenhuma saida e tocada: leitura invalida nao vira medicao nova.
    const Aquisicao aquisicao = lerAquisicao(caminhos_.planta);

    ResultadoCiclo resultado;
    resultado.ciclo = aquisicao.ciclo();
    resultado.idadeSegundos = aquisicao.idadeEmSegundos(relogio_);

    // 2. Confirmacao: compara o que a planta aceitou com o que emitimos antes.
    //    Esta leitura acontece ANTES de emitir, senao o id novo apagaria a
    //    evidencia do anterior.
    //    A confirmacao e uma propriedade da AQUISICAO: o id aguardado e o que
    //    estava pendente quando este ciclo foi processado pela primeira vez.
    //    Numa releitura do mesmo ciclo a comparacao usa esse mesmo id (guardado
    //    na memoria), entao a telemetria nao "desconfirma" o que ja publicou.
    EstadoControlador estado = EstadoControlador::carregar(caminhos_.estado);
    const bool mesmaSessao = estado.sessao == aquisicao.sessao();
    const bool releitura = mesmaSessao && estado.cicloProcessado == aquisicao.ciclo();
    const long long aguardado = releitura ? estado.idAguardado : estado.idEmitido;
    if (mesmaSessao && aguardado > 0 && aquisicao.ultimoComando() == aguardado) {
        resultado.comandoConfirmado = true;
        resultado.idConfirmado = aguardado;
    }

    // 3. Restaura a memoria da politica antes de decidir. Com --uma-vez o
    //    processo morre a cada ciclo; sem isto a histerese perderia a banda
    //    morta e voltaria a chavear o atuador todo ciclo.
    //    Somente se a memoria pertence a ESTA politica: trocar --politica nao
    //    pode injetar o estado de uma dentro da outra.
    if (estado.nomePolitica == politica_->nome()) {
        politica_->restaurarMemoria(estado.memoriaPolitica);
    }

    // 4. Decisao. A politica recebe numeros, nao arquivos.
    //    Os ponteiros nunca sao nulos aqui: a validacao da aquisicao ja exigiu
    //    nivel e temperatura.
    const Medicao* nivel = aquisicao.porTipo("nivel");
    const Medicao* temperatura = aquisicao.porTipo("temperatura");
    const EstadoProcesso processo{nivel->valor(), temperatura->valor()};
    const Atuacao atuacao = politica_->decidir(processo);   // polimorfismo

    // 5. Guarda a memoria resultante antes de emitir, para que o emissor grave
    //    estado e comando de uma vez.
    estado.nomePolitica = politica_->nome();
    estado.memoriaPolitica = politica_->memoria();

    // 6. Solicitacao de atuacao (no maximo uma por aquisicao).
    resultado.solicitada = emissor_.emitir(aquisicao, atuacao, estado);
    if (!resultado.solicitada.has_value()) {
        // Ciclo repetido: nao houve comando novo, mas a memoria da politica
        // ainda precisa ficar registrada.
        estado.salvar(caminhos_.estado);
    }

    // 7. Alarmes e telemetria. Mesmo numa releitura a telemetria e publicada
    //    de novo: a idade cresce e, se a planta parou, o alarme
    //    AQUISICAO_OBSOLETA aparece.
    resultado.alarmes = avaliador_.avaliar(aquisicao, resultado.idadeSegundos);
    const Confirmacao confirmacao{resultado.comandoConfirmado,
                                  resultado.idConfirmado};
    const Json telemetria = montarTelemetria(
        aquisicao, resultado.alarmes, resultado.solicitada, confirmacao,
        resultado.idadeSegundos, avaliador_.limites().idadeMaximaSegundos,
        politica_->nome());
    publicarTelemetria(caminhos_.telemetria, telemetria);

    return resultado;
}

}  // namespace controlador
