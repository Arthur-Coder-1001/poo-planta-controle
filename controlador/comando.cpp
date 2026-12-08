#include "comando.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "arquivo.hpp"

namespace controlador {
namespace {

Json numeroComUmaCasa(double valor) {
    std::ostringstream saida;
    saida.setf(std::ios::fixed);
    saida.precision(1);
    saida << valor;
    return Json::numeroBruto(saida.str());
}

}  // namespace

ComandoAtuacao::ComandoAtuacao(long long id, std::string sessao, double bomba,
                               double aquecedor)
    : id_(id), sessao_(std::move(sessao)), bomba_(bomba), aquecedor_(aquecedor) {
    if (id_ <= 0) {
        throw std::invalid_argument("id de comando deve ser inteiro positivo");
    }
    if (sessao_.empty()) {
        throw std::invalid_argument("comando exige a sessao da planta");
    }
    const auto valida = [](double valor) {
        return std::isfinite(valor) && valor >= 0.0 && valor <= 100.0;
    };
    if (!valida(bomba_) || !valida(aquecedor_)) {
        throw std::invalid_argument("atuacao deve ser numero finito entre 0 e 100");
    }
}

Json ComandoAtuacao::paraJson() const {
    // versao e id saem como inteiros JSON: a planta recusa 1.0 e true.
    return Json::objeto(
        {{"versao", Json::inteiro(1)},
         {"sessao", Json::texto(sessao_)},
         {"id", Json::inteiro(id_)},
         {"atuadores",
          Json::objeto({{"bomba", numeroComUmaCasa(bomba_)},
                        {"aquecedor", numeroComUmaCasa(aquecedor_)}})}});
}

EstadoControlador EstadoControlador::carregar(const std::string& caminho) {
    EstadoControlador estado;
    try {
        const Json documento = Json::analisar(lerTexto(caminho));
        if (!documento.eObjeto()) {
            return EstadoControlador{};
        }
        if (documento.tem("sessao") && documento.em("sessao").eTexto()) {
            estado.sessao = documento.em("sessao").comoTexto();
        }
        if (documento.tem("ciclo_processado") &&
            documento.em("ciclo_processado").eInteiro()) {
            estado.cicloProcessado = documento.em("ciclo_processado").comoInteiro();
        }
        if (documento.tem("id_emitido") && documento.em("id_emitido").eInteiro()) {
            estado.idEmitido = documento.em("id_emitido").comoInteiro();
        }
        if (documento.tem("politica") && documento.em("politica").eTexto()) {
            estado.nomePolitica = documento.em("politica").comoTexto();
        }
        if (documento.tem("memoria_politica") &&
            documento.em("memoria_politica").eObjeto()) {
            for (const Json::Campo& campo :
                 documento.em("memoria_politica").campos()) {
                if (campo.second.eNumero()) {
                    estado.memoriaPolitica[campo.first] = campo.second.comoNumero();
                }
            }
        }
    } catch (const std::exception&) {
        // Memoria ausente ou corrompida nao e motivo para parar: a planta
        // informa o ultimo_comando aceito e a reconciliacao usa esse numero.
        return EstadoControlador{};
    }
    if (estado.cicloProcessado < 0 || estado.idEmitido < 0) {
        return EstadoControlador{};
    }
    return estado;
}

void EstadoControlador::salvar(const std::string& caminho) const {
    std::vector<Json::Campo> memoria;
    for (const auto& par : memoriaPolitica) {
        std::ostringstream valor;
        valor.setf(std::ios::fixed);
        valor.precision(3);
        valor << par.second;
        memoria.emplace_back(par.first, Json::numeroBruto(valor.str()));
    }
    const Json documento =
        Json::objeto({{"sessao", Json::texto(sessao)},
                      {"ciclo_processado", Json::inteiro(cicloProcessado)},
                      {"id_emitido", Json::inteiro(idEmitido)},
                      {"politica", Json::texto(nomePolitica)},
                      {"memoria_politica", Json::objeto(std::move(memoria))}});
    gravarAtomico(caminho, documento.serializar());
}

EmissorComando::EmissorComando(std::string caminhoComando,
                               std::string caminhoEstado)
    : caminhoComando_(std::move(caminhoComando)),
      caminhoEstado_(std::move(caminhoEstado)) {}

std::optional<ComandoAtuacao> EmissorComando::emitir(
    const Aquisicao& aquisicao, const Atuacao& atuacao,
    EstadoControlador& estado) {
    // 1. Reinicio da planta: a sessao mudou, entao ciclo e ids antigos nao
    //    valem mais nada (o contrato diz que a nova sessao os invalida).
    if (estado.sessao != aquisicao.sessao()) {
        // Sessao nova invalida ciclo e ids, como o contrato manda. A memoria da
        // politica NAO e invalidada: quem reiniciou foi o simulador, e o estado
        // do atuador que a politica lembra continua valendo.
        const std::string politica = estado.nomePolitica;
        const MemoriaPolitica memoria = estado.memoriaPolitica;
        estado = EstadoControlador{};
        estado.sessao = aquisicao.sessao();
        estado.nomePolitica = politica;
        estado.memoriaPolitica = memoria;
    }

    // 2. Mesmo ciclo relido: nao renova o comando. Sem isto, rodar duas vezes
    //    sobre o mesmo planta.json geraria dois ids para uma unica aquisicao.
    if (estado.cicloProcessado == aquisicao.ciclo()) {
        return std::nullopt;
    }

    // 3. O proximo id tem de ser maior que tudo que ja circulou: o que a
    //    planta confirmou e o que emitimos e ainda pode estar pendente.
    const long long proximo =
        std::max(aquisicao.ultimoComando(), estado.idEmitido) + 1;

    const ComandoAtuacao comando(proximo, aquisicao.sessao(), atuacao.bomba,
                                 atuacao.aquecedor);
    // 4. Grava o comando primeiro. Se a gravacao falhar, a memoria nao avanca
    //    e o proximo ciclo tenta de novo com o mesmo numero.
    gravarAtomico(caminhoComando_, comando.paraJson().serializar());

    estado.cicloProcessado = aquisicao.ciclo();
    estado.idEmitido = comando.id();
    estado.salvar(caminhoEstado_);

    return comando;
}

}  // namespace controlador
