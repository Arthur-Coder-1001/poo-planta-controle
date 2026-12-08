#include <iostream>

#include "alarmes.hpp"
#include "aquisicao.hpp"
#include "fixtura_aquisicao.hpp"
#include "json.hpp"
#include "verificar.hpp"

using controlador::Alarme;
using controlador::Aquisicao;
using controlador::AvaliadorAlarmes;
using controlador::Json;
using controlador::LimitesAlarme;

namespace {

Aquisicao com(double nivel, double temperatura) {
    return Aquisicao::validar(
        Json::analisar(documentoPlanta(1, 0, nivel, temperatura)));
}

bool contem(const std::vector<Alarme>& alarmes, const std::string& codigo) {
    for (const Alarme& alarme : alarmes) {
        if (alarme.codigo == codigo) {
            return true;
        }
    }
    return false;
}

}  // namespace

// Objeto verificado: AvaliadorAlarmes (controlador/alarmes.hpp).
// As fronteiras sao testadas nos dois lados, porque "90" e "90.01" decidem
// coisas diferentes e a regra escolhida foi >=.
int main() {
    try {
        LimitesAlarme limites;
        limites.nivelAlto = 90.0;
        limites.temperaturaAlta = 80.0;
        limites.idadeMaximaSegundos = 10;
        const AvaliadorAlarmes avaliador(limites);

        // CASO COMUM: processo em regime, nenhum alarme.
        verificar(avaliador.avaliar(com(50.0, 26.0), 0).empty(),
                  "processo normal nao deveria gerar alarme");

        // FRONTEIRA: exatamente no limite JA dispara (regra >=).
        verificar(contem(avaliador.avaliar(com(90.0, 26.0), 0), "NIVEL_ALTO"),
                  "nivel exatamente no limite deveria disparar");
        // FRONTEIRA: um passo abaixo nao dispara.
        verificar(!contem(avaliador.avaliar(com(89.99, 26.0), 0), "NIVEL_ALTO"),
                  "nivel abaixo do limite nao deveria disparar");

        verificar(contem(avaliador.avaliar(com(50.0, 80.0), 0), "TEMPERATURA_ALTA"),
                  "temperatura exatamente no limite deveria disparar");
        verificar(!contem(avaliador.avaliar(com(50.0, 79.99), 0), "TEMPERATURA_ALTA"),
                  "temperatura abaixo do limite nao deveria disparar");

        // FRONTEIRA DA OBSOLESCENCIA: a regra escolhida foi > (estritamente).
        verificar(!contem(avaliador.avaliar(com(50.0, 26.0), 10), "AQUISICAO_OBSOLETA"),
                  "idade igual ao limite ainda nao e obsoleta");
        verificar(contem(avaliador.avaliar(com(50.0, 26.0), 11), "AQUISICAO_OBSOLETA"),
                  "idade acima do limite deveria disparar obsolescencia");

        // CASO COMUM: alarmes acumulam, nao se substituem.
        const std::vector<Alarme> todos = avaliador.avaliar(com(95.0, 85.0), 60);
        verificar(todos.size() == 3, "tres condicoes deveriam gerar tres alarmes");
        verificar(todos[0].codigo == "NIVEL_ALTO" &&
                      todos[2].codigo == "AQUISICAO_OBSOLETA",
                  "ordem dos alarmes deveria ser estavel, diagnostico por ultimo");

        // Severidade e mensagem fazem parte do contrato do alarme.
        verificar(todos[0].severidade == "alta", "nivel alto deveria ser severidade alta");
        verificar(todos[2].severidade == "media",
                  "obsolescencia e diagnostico, severidade media");
        verificar(!todos[0].mensagem.empty(), "alarme deveria ter mensagem");

        // Limites diferentes mudam a decisao sem mudar a classe: a regra mora
        // num lugar so, e e configuravel para o teste.
        LimitesAlarme frouxos;
        frouxos.nivelAlto = 99.0;
        verificar(!contem(AvaliadorAlarmes(frouxos).avaliar(com(95.0, 26.0), 0),
                          "NIVEL_ALTO"),
                  "limite mais alto nao deveria disparar em 95");

        // LIMITES PADRAO: sao os valores que o README documenta (90%, 80C, 10s).
        // Sem este caso, mudar o padrao em producao nao quebraria nenhum teste,
        // e a documentacao passaria a mentir em silencio.
        const AvaliadorAlarmes padrao;
        verificar(padrao.limites().nivelAlto == 90.0,
                  "limite padrao de nivel deveria ser 90, como o README diz");
        verificar(padrao.limites().temperaturaAlta == 80.0,
                  "limite padrao de temperatura deveria ser 80, como o README diz");
        verificar(padrao.limites().idadeMaximaSegundos == 10,
                  "limite padrao de obsolescencia deveria ser 10s, como o README diz");
        verificar(contem(padrao.avaliar(com(90.0, 26.0), 0), "NIVEL_ALTO"),
                  "o padrao deveria disparar em 90%");
        verificar(!contem(padrao.avaliar(com(89.9, 79.9), 10), "NIVEL_ALTO"),
                  "o padrao nao deveria disparar abaixo dos limites");

        std::cout << "OK: Alarmes - fronteiras nos dois lados, acumulo, severidade, padroes\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
