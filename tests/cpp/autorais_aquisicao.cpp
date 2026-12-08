#include <iostream>

#include "aquisicao.hpp"
#include "fixtura_aquisicao.hpp"
#include "json.hpp"
#include "relogio.hpp"
#include "arquivo.hpp"
#include "verificar.hpp"

using controlador::Aquisicao;
using controlador::ErroArquivo;
using controlador::ErroJson;
using controlador::FalhaAquisicao;
using controlador::Json;
using controlador::lerAquisicao;
using controlador::RelogioFixo;

namespace {

Aquisicao validar(const std::string& texto) {
    return Aquisicao::validar(Json::analisar(texto));
}

// Toda recusa de aquisicao precisa chegar como FalhaAquisicao, para o main
// poder transformar em diagnostico e codigo de saida diferente de zero.
void recusa(const std::string& texto, const char* mensagem) {
    verificarLanca<FalhaAquisicao>([&] { validar(texto); }, mensagem);
}

}  // namespace

// Objeto verificado: Aquisicao (controlador/aquisicao.hpp).
// Responsabilidade: aceitar somente envelopes que cumprem docs/CONTRATO.md.
int main() {
    try {
        // ---------------- CASO COMUM ----------------
        const Aquisicao boa = validar(documentoPlanta(7, 3, 48.5, 24.25));
        verificar(boa.versao() == 1, "versao lida errada");
        verificar(boa.sessao() == "sessao-teste", "sessao lida errada");
        verificar(boa.ciclo() == 7, "ciclo lido errado");
        verificar(boa.ultimoComando() == 3, "ultimo_comando lido errado");
        verificar(boa.leituras().size() == 2, "deveria ter duas leituras");
        verificar(boa.porTipo("nivel") != nullptr, "nivel deveria existir");
        verificar(boa.porTipo("nivel")->valor() == 48.5, "valor do nivel errado");
        verificar(boa.porTipo("temperatura")->valor() == 24.25,
                  "valor da temperatura errado");
        verificar(boa.porTipo("vazao") == nullptr,
                  "porTipo deveria devolver nullptr para grandeza ausente");
        verificar(!boa.erroComando().has_value(), "erro_comando null deveria virar vazio");

        // erro_comando preenchido fala do COMANDO anterior, nao da aquisicao:
        // a leitura continua valida. Este caso existe porque a planta manda
        // "arquivo de comando ausente" no primeiro ciclo.
        const std::string comErro = documentoPlanta(1, 0, 50.0, 26.0);
        const Aquisicao aindaValida = validar(
            comErro.substr(0, comErro.find(R"("erro_comando": null)")) +
            R"("erro_comando": "arquivo de comando ausente", "motivo_seguro": "sem_arquivo"})");
        verificar(aindaValida.erroComando().has_value(),
                  "erro_comando deveria ter sido lido");
        verificar(aindaValida.motivoSeguro().value() == "sem_arquivo",
                  "motivo_seguro deveria ter sido lido");

        // ---------------- IDADE COM RELOGIO CONTROLADO ----------------
        // Sem a abstracao de relogio este caso exigiria esperar de verdade.
        const long long instante = boa.instanteEmSegundos();
        verificar(boa.idadeEmSegundos(RelogioFixo(instante)) == 0,
                  "idade no mesmo instante deveria ser zero");
        verificar(boa.idadeEmSegundos(RelogioFixo(instante + 42)) == 42,
                  "idade deveria ser a diferenca em segundos");
        verificar(boa.idadeEmSegundos(RelogioFixo(instante - 5)) == -5,
                  "timestamp no futuro deveria dar idade negativa");

        // ---------------- FALHAS: ENVELOPE ----------------
        recusa("null", "null nao e aquisicao");
        recusa("[]", "vetor nao e aquisicao");
        recusa("123", "numero nao e aquisicao");
        recusa("{}", "objeto vazio nao tem os campos obrigatorios");

        // FRONTEIRA DE TIPO: o contrato pede inteiro, e 1.0 e true nao sao.
        recusa(R"({"versao": 1.0})", "versao fracionaria deveria ser recusada");
        recusa(R"({"versao": true})", "versao booleana deveria ser recusada");
        recusa(R"({"versao": 2})", "versao 2 nao e suportada");

        // ---------------- FALHAS: CAMPO POR CAMPO ----------------
        const std::string base = documentoPlanta();
        const auto trocar = [&base](const std::string& de, const std::string& para) {
            const std::size_t onde = base.find(de);
            verificar(onde != std::string::npos, "fixtura nao contem o trecho a trocar");
            return base.substr(0, onde) + para + base.substr(onde + de.size());
        };

        recusa(trocar(R"("sessao": "sessao-teste")", R"("sessao": "")"),
               "sessao vazia deveria ser recusada");
        recusa(trocar(R"("ciclo": 1)", R"("ciclo": 0)"),
               "ciclo zero deveria ser recusado");
        recusa(trocar(R"("ciclo": 1)", R"("ciclo": -3)"),
               "ciclo negativo deveria ser recusado");
        recusa(trocar(R"("timestamp": "2026-01-01T00:00:00Z")",
                      R"("timestamp": "01/01/2026 00:00")"),
               "timestamp fora do formato deveria ser recusado");
        recusa(trocar(R"("timestamp": "2026-01-01T00:00:00Z")",
                      R"("timestamp": "2026-13-01T00:00:00Z")"),
               "mes 13 deveria ser recusado");
        recusa(trocar(R"("unidade": "%")", R"("unidade": "C")"),
               "unidade incompativel com o tipo deveria ser recusada");
        recusa(trocar(R"("tipo": "nivel")", R"("tipo": "vazao")"),
               "tipo de grandeza desconhecido deveria ser recusado");
        recusa(trocar(R"("valor": 50.00)", R"("valor": 150.0)"),
               "valor fora da faixa deveria ser recusado");
        recusa(trocar(R"("valor": 50.00)", R"("valor": "50")"),
               "valor como texto deveria ser recusado");
        recusa(trocar(R"("ultimo_comando": 0)", R"("ultimo_comando": -1)"),
               "ultimo_comando negativo deveria ser recusado");
        recusa(trocar(R"("erro_comando": null)", R"("erro_comando": 7)"),
               "erro_comando numerico deveria ser recusado");
        recusa(trocar(R"({"bomba": 0.0, "aquecedor": 0.0})", R"({"bomba": 0.0})"),
               "atuadores incompletos deveriam ser recusados");
        recusa(trocar(R"({"bomba": 0.0, "aquecedor": 0.0})",
                      R"({"bomba": 0.0, "aquecedor": 0.0, "valvula": 1.0})"),
               "atuador desconhecido deveria ser recusado");
        recusa(trocar(R"({"bomba": 0.0, "aquecedor": 0.0})",
                      R"({"bomba": 101.0, "aquecedor": 0.0})"),
               "atuador acima de 100 deveria ser recusado");

        // SIGNIFICADO: so "operando" e medicao atual. Sensor em falha (ou
        // status desconhecido) nao pode virar valor usado pela politica.
        recusa(trocar(R"("unidade": "%", "status": "operando")",
                      R"("unidade": "%", "status": "falha")"),
               "leitura com status falha deveria ser recusada");
        recusa(trocar(R"("unidade": "%", "status": "operando")",
                      R"("unidade": "%", "status": "banana")"),
               "status desconhecido deveria ser recusado");
        recusa(trocar(R"("motivo_seguro": null)", R"("motivo_seguro": "banana")"),
               "motivo_seguro fora da lista do contrato deveria ser recusado");
        verificar(validar(trocar(R"("motivo_seguro": null)",
                                 R"("motivo_seguro": "comando_expirado")"))
                          .motivoSeguro()
                          .value() == "comando_expirado",
                  "motivo_seguro comando_expirado e do contrato e deveria ser aceito");

        // AMBIGUIDADE: duas leituras da mesma grandeza (ou do mesmo
        // instrumento) deixariam a politica sem saber qual vale.
        recusa(trocar(R"("leituras": [)",
                      R"("leituras": [{"tag": "LT-02", "tipo": "nivel", "valor": 90.0, )"
                      R"("unidade": "%", "status": "operando"}, )"),
               "duas leituras de nivel deveriam ser recusadas");
        recusa(trocar(R"({"tag": "TT-01", "tipo": "temperatura")",
                      R"({"tag": "LT-01", "tipo": "temperatura")"),
               "tag repetida deveria ser recusada");

        // REQUISITO: duas grandezas. Documento com so uma e recusado.
        const std::size_t corte = base.find(R"(, {"tag": "TT-01")");
        verificar(corte != std::string::npos, "fixtura mudou de formato");
        recusa(base.substr(0, corte) + "]" +
                   base.substr(base.find(R"(, "atuadores")")),
               "aquisicao com uma grandeza deveria ser recusada");

        // ---------------- FALHAS NA LEITURA DO ARQUIVO ----------------
        const DiretorioTemporario pasta;
        verificarLanca<ErroArquivo>(
            [&] { lerAquisicao(pasta.arquivo("nao_existe.json")); },
            "arquivo ausente deveria lancar ErroArquivo");

        const std::string truncado = pasta.arquivo("truncado.json");
        controlador::gravarAtomico(truncado, "{");
        verificarLanca<ErroJson>([&] { lerAquisicao(truncado); },
                                 "JSON truncado deveria lancar ErroJson");

        const std::string valido = pasta.arquivo("planta.json");
        controlador::gravarAtomico(valido, documentoPlanta(9, 2));
        verificar(lerAquisicao(valido).ciclo() == 9,
                  "leitura de arquivo valido deveria funcionar depois da falha");

        std::cout << "OK: Aquisicao - caso comum, idade, e 27 recusas de contrato\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
