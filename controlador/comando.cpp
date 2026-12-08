// comando.cpp -- ComandoAtuacao, EstadoControlador e EmissorComando.

#include "comando.hpp"

#include <algorithm>   // std::max
#include <cmath>       // std::isfinite
#include <limits>      // std::numeric_limits: maior long long
#include <sstream>
#include <stdexcept>
#include <utility>     // std::move

#include "arquivo.hpp"   // lerTexto, gravarAtomico

namespace controlador {
namespace {

// Uma casa decimal, igual a telemetria: o que vai no comando e exatamente o
// que aparece em "atuacao_solicitada", entao solicitado e observado batem.
Json numeroComUmaCasa(double valor) {
    std::ostringstream saida;
    saida.setf(std::ios::fixed);
    saida.precision(1);
    saida << valor;
    return Json::numeroBruto(saida.str());
}

}  // namespace

// Construtor com invariante: id positivo, sessao preenchida, atuacao finita
// entre 0 e 100 (as mesmas regras que a planta usa para aceitar o comando).
ComandoAtuacao::ComandoAtuacao(long long id, std::string sessao, double bomba,
                               double aquecedor)
    : id_(id), sessao_(std::move(sessao)), bomba_(bomba), aquecedor_(aquecedor) {
    if (id_ <= 0) {
        throw std::invalid_argument("id de comando deve ser inteiro positivo");
    }
    if (sessao_.empty()) {
        throw std::invalid_argument("comando exige a sessao da planta");
    }
    // Lambda: uma funcaozinha local usada duas vezes logo abaixo.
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

// Le a memoria do disco campo a campo. Campo ausente ou com tipo errado fica
// com o valor padrao; arquivo ausente ou JSON quebrado devolve memoria vazia.
// Nunca lanca: perder a memoria so faz o controlador recomecar pelo
// ultimo_comando da planta.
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
        if (documento.tem("id_aguardado") && documento.em("id_aguardado").eInteiro()) {
            estado.idAguardado = documento.em("id_aguardado").comoInteiro();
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
    // Numero negativo nao faz sentido aqui: descarta a memoria inteira.
    if (estado.cicloProcessado < 0 || estado.idEmitido < 0 || estado.idAguardado < 0) {
        return EstadoControlador{};
    }
    return estado;
}

// Grava a memoria de forma atomica. A memoria da politica sai com 3 casas.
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
                      {"id_aguardado", Json::inteiro(idAguardado)},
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
    //    Ex.: planta confirmou 1, nos ja emitimos 2 (ainda nao lido) -> 3.
    //    Se o maior id ja e o ultimo numero de 64 bits, nao existe proximo:
    //    o ciclo falha com erro em vez de somar 1 e estourar (estouro de
    //    inteiro com sinal e comportamento indefinido em C++).
    const long long maior = std::max(aquisicao.ultimoComando(), estado.idEmitido);
    if (maior == std::numeric_limits<long long>::max()) {
        throw std::runtime_error("ids de comando esgotados nesta sessao");
    }
    const long long proximo = maior + 1;

    const ComandoAtuacao comando(proximo, aquisicao.sessao(), atuacao.bomba,
                                 atuacao.aquecedor);
    // 4. Grava o comando primeiro. Se a gravacao falhar, a memoria nao avanca
    //    e o proximo ciclo tenta de novo com o mesmo numero.
    gravarAtomico(caminhoComando_, comando.paraJson().serializar());

    estado.cicloProcessado = aquisicao.ciclo();
    estado.idAguardado = estado.idEmitido;   // o que ESTA aquisicao podia confirmar
    estado.idEmitido = comando.id();
    estado.salvar(caminhoEstado_);

    return comando;
}

}  // namespace controlador
