// telemetria.cpp -- monta e grava dados/telemetria.json.

#include "telemetria.hpp"

#include <sstream>   // std::ostringstream: formata numero como texto

#include "arquivo.hpp"   // gravarAtomico

namespace controlador {
namespace {   // auxiliares visiveis so neste arquivo

// Numeros de atuacao sao publicados com uma casa decimal: e a precisao que a
// planta aceita e que a tela mostra, e evita ruido de ponto flutuante.
// Ex.: 33.333333 -> "33.3". Json::numeroBruto guarda esse texto exato.
Json numeroComUmaCasa(double valor) {
    std::ostringstream saida;
    saida.setf(std::ios::fixed);   // notacao fixa (nunca 3.3e+01)
    saida.precision(1);            // uma casa depois da virgula
    saida << valor;
    return Json::numeroBruto(saida.str());
}

// Converte um Alarme (struct C++) no objeto JSON do contrato:
// {"codigo": ..., "mensagem": ..., "severidade": ...}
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
    // Lista de pares (chave, valor) na ordem em que vao aparecer no arquivo.
    std::vector<Json::Campo> campos;

    // Campos que o controlador acrescenta. Declarados antes para que a copia
    // da origem nunca gere chave duplicada.
    const std::string nossos[] = {"alarmes", "atuacao_solicitada", "confirmacao",
                                  "idade_segundos",
                                  "limite_obsolescencia_segundos", "politica"};

    // PASSO 1: copia os campos da aquisicao (versao, sessao, ciclo,
    // timestamp, leituras, atuadores, ultimo_comando, erro_comando,
    // motivo_seguro), pulando qualquer um que tenha nome de campo nosso.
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

    // PASSO 2: "alarmes" -- lista obrigatoria do contrato (vazia se nao ha
    // alarme ativo).
    std::vector<Json> lista;
    lista.reserve(alarmes.size());   // reserva espaco de uma vez so
    for (const Alarme& alarme : alarmes) {
        lista.push_back(alarmeParaJson(alarme));
    }
    campos.emplace_back("alarmes", Json::vetor(std::move(lista)));

    // PASSO 3: "atuacao_solicitada" -- o que o controlador PEDIU, com o id do
    // comando. Fica separado de "atuadores" (o que a planta APLICOU).
    if (solicitada.has_value()) {
        campos.emplace_back(
            "atuacao_solicitada",
            Json::objeto({{"id", Json::inteiro(solicitada->id())},
                          {"bomba", numeroComUmaCasa(solicitada->bomba())},
                          {"aquecedor", numeroComUmaCasa(solicitada->aquecedor())}}));
    } else {
        campos.emplace_back("atuacao_solicitada", Json::nulo());
    }

    // PASSO 4: "confirmacao" -- a planta ja confirmou (via ultimo_comando) o
    // comando que o controlador enviou antes? "Enviar nao e confirmar."
    campos.emplace_back(
        "confirmacao",
        Json::objeto({{"confirmado", Json::booleano(confirmacao.confirmado)},
                      {"id_confirmado", Json::inteiro(confirmacao.id)}}));

    // PASSO 5: dados para o supervisorio mostrar idade/origem do dado e
    // qual politica (Strategy) esta ativa.
    campos.emplace_back("idade_segundos", Json::inteiro(idadeSegundos));
    campos.emplace_back("limite_obsolescencia_segundos",
                        Json::inteiro(limiteObsolescencia));
    campos.emplace_back("politica", Json::texto(nomePolitica));
    // std::move: entrega o vetor ao objeto sem copiar elemento por elemento.
    return Json::objeto(std::move(campos));
}

// Serializa (Json -> texto) e grava de forma atomica.
void publicarTelemetria(const std::string& caminho, const Json& telemetria) {
    gravarAtomico(caminho, telemetria.serializar());
}

}  // namespace controlador
