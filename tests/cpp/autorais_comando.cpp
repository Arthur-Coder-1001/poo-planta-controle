#include <iostream>
#include <limits>
#include <stdexcept>

#include "arquivo.hpp"
#include "aquisicao.hpp"
#include "comando.hpp"
#include "fixtura_aquisicao.hpp"
#include "json.hpp"
#include "politica.hpp"
#include "verificar.hpp"

using controlador::Aquisicao;
using controlador::Atuacao;
using controlador::ComandoAtuacao;
using controlador::EmissorComando;
using controlador::EstadoControlador;
using controlador::gravarAtomico;
using controlador::Json;
using controlador::lerTexto;

namespace {

Aquisicao aquisicaoDe(long long ciclo, long long ultimoComando,
                      const std::string& sessao = "sessao-teste") {
    return Aquisicao::validar(
        Json::analisar(documentoPlanta(ciclo, ultimoComando, 50.0, 26.0, sessao)));
}

}  // namespace

// Objetos verificados: ComandoAtuacao, EstadoControlador e EmissorComando
// (controlador/comando.hpp).
int main() {
    try {
        // ================= ComandoAtuacao =================
        // CASO COMUM: o documento sai no formato que a planta aceita.
        const ComandoAtuacao comando(4, "sessao-teste", 100.0, 37.5);
        const Json documento = comando.paraJson();
        verificar(documento.em("versao").eInteiro(),
                  "versao precisa ser inteiro JSON, a planta recusa 1.0");
        verificar(documento.em("id").eInteiro(),
                  "id precisa ser inteiro JSON, a planta recusa 4.0");
        verificar(documento.em("id").comoInteiro() == 4, "id gravado errado");
        verificar(documento.em("sessao").comoTexto() == "sessao-teste",
                  "sessao gravada errada");
        verificar(documento.em("atuadores").campos().size() == 2,
                  "atuadores deve ter exatamente bomba e aquecedor");
        verificar(documento.em("atuadores").em("bomba").lexema() == "100.0",
                  "bomba deveria sair com uma casa decimal");

        // FRONTEIRA: 0 e 100 sao atuacoes validas.
        verificar(ComandoAtuacao(1, "s", 0.0, 100.0).bomba() == 0.0,
                  "atuacao 0 deveria ser aceita");

        // FALHA: identidade e faixa invalidas nao geram comando.
        verificarLanca<std::invalid_argument>(
            [] { ComandoAtuacao(0, "s", 0.0, 0.0); }, "id zero deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { ComandoAtuacao(-1, "s", 0.0, 0.0); },
            "id negativo deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { ComandoAtuacao(1, "", 0.0, 0.0); },
            "sessao vazia deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { ComandoAtuacao(1, "s", 100.5, 0.0); },
            "atuacao acima de 100 deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { ComandoAtuacao(1, "s", -0.5, 0.0); },
            "atuacao negativa deveria lancar");

        // ================= EstadoControlador =================
        {
            const DiretorioTemporario pasta;
            const std::string caminho = pasta.arquivo("controlador_estado.json");

            // FALHA TOLERADA: sem arquivo, comeca do zero em vez de quebrar.
            const EstadoControlador vazio = EstadoControlador::carregar(caminho);
            verificar(vazio.sessao.empty() && vazio.cicloProcessado == 0 &&
                          vazio.idEmitido == 0,
                      "memoria ausente deveria devolver estado zerado");

            // CASO COMUM: ida e volta pelo arquivo.
            EstadoControlador gravado;
            gravado.sessao = "abc";
            gravado.cicloProcessado = 12;
            gravado.idEmitido = 5;
            gravado.salvar(caminho);
            const EstadoControlador lido = EstadoControlador::carregar(caminho);
            verificar(lido.sessao == "abc" && lido.cicloProcessado == 12 &&
                          lido.idEmitido == 5,
                      "memoria deveria voltar igual do arquivo");

            // FALHA TOLERADA: arquivo corrompido nao trava o controlador, pois
            // a verdade sobre o ultimo comando esta no planta.json.
            gravarAtomico(caminho, "{ isto nao e json");
            verificar(EstadoControlador::carregar(caminho).idEmitido == 0,
                      "memoria corrompida deveria devolver estado zerado");

            gravarAtomico(caminho, R"({"sessao": "abc", "id_emitido": -9})");
            verificar(EstadoControlador::carregar(caminho).idEmitido == 0,
                      "memoria com id negativo deveria ser descartada");

            // A memoria da politica tambem faz a ida e volta pelo arquivo.
            EstadoControlador comPolitica;
            comPolitica.sessao = "s";
            comPolitica.cicloProcessado = 3;
            comPolitica.idEmitido = 3;
            comPolitica.nomePolitica = "histerese";
            comPolitica.memoriaPolitica = {{"bomba_ligada", 1.0},
                                           {"aquecedor_ligado", 0.0}};
            comPolitica.salvar(caminho);
            const EstadoControlador voltou = EstadoControlador::carregar(caminho);
            verificar(voltou.nomePolitica == "histerese",
                      "o nome da politica deveria voltar do arquivo");
            verificar(voltou.memoriaPolitica.at("bomba_ligada") == 1.0,
                      "a memoria da politica deveria voltar do arquivo");
            verificar(voltou.memoriaPolitica.at("aquecedor_ligado") == 0.0,
                      "memoria com valor zero tambem deveria voltar");
        }

        // ================= EmissorComando =================
        {
            const DiretorioTemporario pasta;
            const std::string arquivoComando = pasta.arquivo("comando_planta.json");
            const std::string arquivoEstado = pasta.arquivo("controlador_estado.json");
            EmissorComando emissor(arquivoComando, arquivoEstado);
            EstadoControlador estado;
            const Atuacao atuacao{100.0, 0.0};

            // CASO COMUM: primeiro ciclo emite id 1.
            auto emitido = emissor.emitir(aquisicaoDe(1, 0), atuacao, estado);
            verificar(emitido.has_value(), "primeiro ciclo deveria emitir comando");
            verificar(emitido->id() == 1, "primeiro id deveria ser 1");
            const std::string primeiroTexto = lerTexto(arquivoComando);

            // REGRA CENTRAL: reler o MESMO ciclo nao renova o comando.
            auto repetido = emissor.emitir(aquisicaoDe(1, 0), atuacao, estado);
            verificar(!repetido.has_value(),
                      "mesmo ciclo nao deveria gerar comando novo");
            verificar(lerTexto(arquivoComando) == primeiroTexto,
                      "o arquivo de comando nao deveria ter sido reescrito");

            // CASO COMUM: ciclo novo com o comando anterior ja confirmado.
            auto segundo = emissor.emitir(aquisicaoDe(2, 1), atuacao, estado);
            verificar(segundo.has_value(), "ciclo novo deveria emitir");
            verificar(segundo->id() == 2, "id deveria avancar para 2");

            // FRONTEIRA: a planta ainda nao confirmou (ultimo_comando=1) mas ja
            // emitimos o 2. O proximo tem de ser 3, nunca 2 de novo.
            auto terceiro = emissor.emitir(aquisicaoDe(3, 1), atuacao, estado);
            verificar(terceiro->id() == 3,
                      "id deveria ser maior que o emitido pendente");

            // MEMORIA DA CONFIRMACAO: o ciclo 3 aguardava o id 2 (o pendente
            // antes dele). Isso fica gravado para que uma releitura do ciclo 3
            // confira a confirmacao contra o mesmo id.
            verificar(estado.idAguardado == 2,
                      "o id aguardado pelo ciclo 3 deveria ser o pendente 2");
            verificar(EstadoControlador::carregar(arquivoEstado).idAguardado == 2,
                      "o id aguardado deveria sobreviver ao fim do processo");

            // FRONTEIRA: a planta confirmou um id maior do que o nosso registro
            // (comando manual por tools/enviar_comando.py). Respeita o maior.
            auto depoisDeManual = emissor.emitir(aquisicaoDe(4, 40), atuacao, estado);
            verificar(depoisDeManual->id() == 41,
                      "id deveria partir do ultimo_comando da planta quando maior");

            // REINICIO DE SESSAO: ciclo volta a 1 e os ids antigos morrem.
            auto novaSessao =
                emissor.emitir(aquisicaoDe(1, 0, "sessao-nova"), atuacao, estado);
            verificar(novaSessao.has_value(),
                      "sessao nova deveria permitir emitir no ciclo 1");
            verificar(novaSessao->id() == 1,
                      "sessao nova deveria reiniciar a contagem de id");
            verificar(estado.sessao == "sessao-nova",
                      "a memoria deveria passar a apontar para a sessao nova");

            // O comando publicado tem de ser legivel e trazer a sessao nova.
            const Json publicado = Json::analisar(lerTexto(arquivoComando));
            verificar(publicado.em("sessao").comoTexto() == "sessao-nova",
                      "comando publicado deveria usar a sessao atual");

            // A sessao nova invalida ciclo e ids, mas NAO a memoria da
            // politica: quem reiniciou foi o simulador, e o estado do atuador
            // que a politica lembra continua valendo.
            EstadoControlador comMemoria;
            comMemoria.sessao = "antiga";
            comMemoria.cicloProcessado = 9;
            comMemoria.idEmitido = 9;
            comMemoria.nomePolitica = "histerese";
            comMemoria.memoriaPolitica = {{"bomba_ligada", 1.0}};
            emissor.emitir(aquisicaoDe(1, 0, "mais-nova"), atuacao, comMemoria);
            verificar(comMemoria.cicloProcessado == 1,
                      "sessao nova deveria reiniciar o ciclo processado");
            verificar(comMemoria.idEmitido == 1,
                      "sessao nova deveria reiniciar o id");
            verificar(comMemoria.memoriaPolitica.at("bomba_ligada") == 1.0,
                      "sessao nova nao deveria apagar a memoria da politica");
            verificar(comMemoria.nomePolitica == "histerese",
                      "sessao nova nao deveria apagar o nome da politica");

            // FRONTEIRA DE 64 BITS: ultimo_comando no maior long long nao tem
            // sucessor. O ciclo falha com erro, sem somar 1 (estouro e
            // comportamento indefinido) e sem gravar comando.
            const std::string antes = lerTexto(arquivoComando);
            EstadoControlador limite;
            verificarLanca<std::runtime_error>(
                [&] {
                    emissor.emitir(
                        aquisicaoDe(1, std::numeric_limits<long long>::max(), "s64"),
                        atuacao, limite);
                },
                "ids esgotados deveriam lancar em vez de estourar");
            verificar(lerTexto(arquivoComando) == antes,
                      "ids esgotados nao deveriam gravar comando");
        }

        std::cout << "OK: Comando - formato, identidade, nao renovacao, reinicio de sessao\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
