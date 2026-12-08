#include "telemetria.hpp"

#include <sstream>

#include "arquivo.hpp"

namespace controlador {
namespace {

// Numeros de atuacao sao publicados com uma casa decimal: e a precisao que a
// planta aceita e que a tela mostra, e evita ruido de ponto flutuante.
Json numeroComUmaCasa(double valor) {
    std::ostringstream saida;
    saida.setf(std::ios::fixed);
    saida.precision(1);
    saida << valor;
    return Json::numeroBruto(saida.str());
}

Json alarmeParaJson(const Alarme& alarme) {
    return Json::objeto({{"codigo", Json::texto(alarme.codigo)},
                         {"mensagem", Json::texto(alarme.mensagem)},
                         {"severidade", Json::texto(alarme.severidade)}});
}

}  // namespace

Json montarTelemetria(const Aquisicao& aquisicao,
                      const std::vector<Alarme>& alarmes,
                      const std::optional<ComandoAtuacao>& solicitada,
                      const Confirmacao& confirmacao,
                      std::int64_t idadeSegundos,
                      std::int64_t limiteObsolescencia,
                      const std::string& nomePolitica) {
    std::vector<Json::Campo> campos;

    // Campos que o controlador acrescenta. Declarados antes para que a copia
    // da origem nunca gere chave duplicada.
    const std::string nossos[] = {"alarmes", "atuacao_solicitada", "confirmacao",
                                  "idade_segundos",
                                  "limite_obsolescencia_segundos", "politica"};

    for (const Json::Campo& campo : aquisicao.origem().campos()) {
        bool colide = false;
        for (const std::string& nosso : nossos) {
            if (campo.first == nosso) {
                colide = true;
            }
        }
        if (!colide) {
            // Copia o valor original, inclusive o texto exato dos numeros.
            campos.push_back(campo);
        }
    }

    std::vector<Json> lista;
    lista.reserve(alarmes.size());
    for (const Alarme& alarme : alarmes) {
        lista.push_back(alarmeParaJson(alarme));
    }
    campos.emplace_back("alarmes", Json::vetor(std::move(lista)));

    if (solicitada.has_value()) {
        campos.emplace_back(
            "atuacao_solicitada",
            Json::objeto({{"id", Json::inteiro(solicitada->id())},
                          {"bomba", numeroComUmaCasa(solicitada->bomba())},
                          {"aquecedor", numeroComUmaCasa(solicitada->aquecedor())}}));
    } else {
        campos.emplace_back("atuacao_solicitada", Json::nulo());
    }

    campos.emplace_back(
        "confirmacao",
        Json::objeto({{"confirmado", Json::booleano(confirmacao.confirmado)},
                      {"id_confirmado", Json::inteiro(confirmacao.id)}}));

    campos.emplace_back("idade_segundos", Json::inteiro(idadeSegundos));
    campos.emplace_back("limite_obsolescencia_segundos",
                        Json::inteiro(limiteObsolescencia));
    campos.emplace_back("politica", Json::texto(nomePolitica));
    return Json::objeto(std::move(campos));
}

void publicarTelemetria(const std::string& caminho, const Json& telemetria) {
    gravarAtomico(caminho, telemetria.serializar());
}

}  // namespace controlador
