#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

#include "politica.hpp"
#include "politicas.hpp"
#include "verificar.hpp"

using controlador::Atuacao;
using controlador::criarPolitica;
using controlador::EstadoProcesso;
using controlador::PoliticaHisterese;
using controlador::PoliticaProporcional;

// Objetos verificados: PoliticaHisterese e PoliticaProporcional, pela interface
// Politica (controlador/politica.hpp).
//
// Todos os casos usam valores escolhidos, nunca sorteados: o enunciado pede que
// os testes de regra prefiram valores escolhidos a sorteios.
int main() {
    try {
        // ------------------------------------------------------------------
        // REQUISITO CENTRAL: as duas politicas decidem DIFERENTE para a MESMA
        // entrada. Se este caso falhar, nao existe variacao real de politica.
        // ------------------------------------------------------------------
        const EstadoProcesso entrada{48.0, 25.0};
        PoliticaHisterese histerese(45.0, 55.0, 24.0, 28.0);
        PoliticaProporcional proporcional(50.0, 26.0, 5.0);
        const Atuacao porHisterese = histerese.decidir(entrada);
        const Atuacao porProporcional = proporcional.decidir(entrada);
        verificar(porHisterese.bomba != porProporcional.bomba,
                  "as duas politicas deveriam decidir diferente para a mesma entrada");
        verificar(porHisterese.bomba == 0.0,
                  "dentro da banda morta e partindo de desligada, a bomba fica em 0");
        verificar(porProporcional.bomba == 10.0,
                  "proporcional: ganho 5 sobre erro 2 deveria dar 10%");

        // ------------------------------------------------------------------
        // HISTERESE - tem memoria, entao o teste verifica uma SEQUENCIA.
        // ------------------------------------------------------------------
        PoliticaHisterese sequencia(45.0, 55.0, 24.0, 28.0);

        // CASO COMUM: dentro da banda e partindo de desligado, nada liga.
        Atuacao passo = sequencia.decidir({50.0, 26.0});
        verificar(passo.bomba == 0.0 && passo.aquecedor == 0.0,
                  "estado inicial deveria ser desligado");

        // FRONTEIRA: no limite de ligar, liga (a regra e <=, nao <).
        passo = sequencia.decidir({45.0, 24.0});
        verificar(passo.bomba == 100.0 && passo.aquecedor == 100.0,
                  "no limite inferior os atuadores deveriam ligar");

        // MEMORIA: de volta para dentro da banda, continua ligado. E isto que
        // diferencia histerese de um simples comparador.
        passo = sequencia.decidir({50.0, 26.0});
        verificar(passo.bomba == 100.0 && passo.aquecedor == 100.0,
                  "dentro da banda morta a decisao anterior deve ser mantida");
        verificar(sequencia.bombaLigada(), "estado interno deveria registrar ligada");

        // FRONTEIRA: no limite de desligar, desliga (a regra e >=, nao >).
        passo = sequencia.decidir({55.0, 28.0});
        verificar(passo.bomba == 0.0 && passo.aquecedor == 0.0,
                  "no limite superior os atuadores deveriam desligar");

        // MEMORIA: volta para dentro da banda e continua desligado.
        passo = sequencia.decidir({50.0, 26.0});
        verificar(passo.bomba == 0.0 && passo.aquecedor == 0.0,
                  "apos desligar, a banda morta deve manter desligado");

        // ------------------------------------------------------------------
        // PROPORCIONAL - sem memoria e saturada em 0..100.
        // ------------------------------------------------------------------
        PoliticaProporcional sem(50.0, 26.0, 5.0);
        verificar(sem.decidir({50.0, 26.0}).bomba == 0.0,
                  "erro zero deveria dar atuacao zero");
        verificar(sem.decidir({40.0, 20.0}).bomba == 50.0,
                  "erro 10 com ganho 5 deveria dar 50%");

        // FRONTEIRA/SATURACAO: erro grande nao pode passar de 100.
        const Atuacao cheia = sem.decidir({0.0, 0.0});
        verificar(cheia.bomba == 100.0 && cheia.aquecedor == 100.0,
                  "atuacao deveria saturar em 100");

        // FRONTEIRA/SATURACAO: erro negativo nao pode virar atuacao negativa.
        const Atuacao vazia = sem.decidir({60.0, 30.0});
        verificar(vazia.bomba == 0.0 && vazia.aquecedor == 0.0,
                  "atuacao deveria saturar em 0, nunca negativa");

        // SEM MEMORIA: a mesma entrada repetida da a mesma saida.
        verificar(sem.decidir({40.0, 20.0}).bomba == 50.0,
                  "politica sem memoria deveria repetir a decisao");

        // ------------------------------------------------------------------
        // FALHA DE CONSTRUCAO: configuracao sem sentido nao gera objeto.
        // ------------------------------------------------------------------
        verificarLanca<std::invalid_argument>(
            [] { PoliticaHisterese(55.0, 45.0, 24.0, 28.0); },
            "banda de histerese invertida deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { PoliticaHisterese(45.0, 45.0, 24.0, 28.0); },
            "banda de histerese nula deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { PoliticaProporcional(50.0, 26.0, 0.0); },
            "ganho zero deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { PoliticaProporcional(50.0, 26.0, -1.0); },
            "ganho negativo deveria lancar");
        // NaN e infinito nao sao configuracao: com eles decidir() devolveria
        // lixo em vez de um percentual.
        verificarLanca<std::invalid_argument>(
            [] { PoliticaHisterese(-std::numeric_limits<double>::infinity(), 55.0, 24.0, 28.0); },
            "limite infinito na histerese deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { PoliticaProporcional(std::nan(""), 26.0, 5.0); },
            "alvo NaN na proporcional deveria lancar");
        verificarLanca<std::invalid_argument>(
            [] { PoliticaProporcional(50.0, std::numeric_limits<double>::infinity(), 5.0); },
            "alvo infinito na proporcional deveria lancar");

        // ------------------------------------------------------------------
        // MONTAGEM: a fabrica entrega o objeto certo pelo nome e recusa nome
        // desconhecido, como o criar_frete da aula.
        // ------------------------------------------------------------------
        verificar(criarPolitica("histerese")->nome() == "histerese",
                  "fabrica deveria devolver a politica de histerese");
        verificar(criarPolitica("proporcional")->nome() == "proporcional",
                  "fabrica deveria devolver a politica proporcional");
        verificarLanca<std::invalid_argument>(
            [] { criarPolitica("pid"); },
            "politica desconhecida deveria lancar");

        // POLIMORFISMO: usada pela interface, a politica concreta nao aparece.
        std::unique_ptr<controlador::Politica> pelaInterface =
            criarPolitica("proporcional");
        verificar(pelaInterface->decidir({40.0, 20.0}).bomba == 50.0,
                  "chamada pela interface deveria produzir a mesma decisao");

        // ------------------------------------------------------------------
        // MEMORIA PERSISTIVEL: com --uma-vez o processo morre a cada ciclo, e a
        // banda morta so existe se o estado atravessar essa fronteira.
        // ------------------------------------------------------------------
        PoliticaHisterese ligada(45.0, 55.0, 24.0, 28.0);
        ligada.decidir({45.0, 24.0});  // liga os dois
        const controlador::MemoriaPolitica guardada = ligada.memoria();
        verificar(guardada.at("bomba_ligada") == 1.0,
                  "memoria deveria registrar a bomba ligada");
        verificar(guardada.at("aquecedor_ligado") == 1.0,
                  "memoria deveria registrar o aquecedor ligado");

        // Objeto NOVO, como num processo novo: sem restaurar, perde a banda.
        PoliticaHisterese recemCriada(45.0, 55.0, 24.0, 28.0);
        verificar(recemCriada.decidir({50.0, 26.0}).bomba == 0.0,
                  "sem restaurar, a politica nova nao sabe que estava ligada");

        // Com a memoria restaurada, dentro da banda ela MANTEM ligada.
        PoliticaHisterese restaurada(45.0, 55.0, 24.0, 28.0);
        restaurada.restaurarMemoria(guardada);
        verificar(restaurada.decidir({50.0, 26.0}).bomba == 100.0,
                  "restaurada, a politica deveria manter a bomba ligada na banda morta");
        verificar(restaurada.decidir({55.0, 28.0}).bomba == 0.0,
                  "restaurada, ainda deveria desligar no limite superior");

        // Memoria parcial ou desconhecida nao quebra nem inventa estado.
        PoliticaHisterese parcial(45.0, 55.0, 24.0, 28.0);
        parcial.restaurarMemoria({{"bomba_ligada", 1.0}});
        verificar(parcial.decidir({50.0, 26.0}).bomba == 100.0,
                  "memoria parcial deveria restaurar o que existe");
        verificar(parcial.decidir({50.0, 26.0}).aquecedor == 0.0,
                  "chave ausente deveria manter o padrao desligado");
        parcial.restaurarMemoria({{"chave_desconhecida", 1.0}});
        verificar(parcial.decidir({50.0, 26.0}).bomba == 100.0,
                  "chave desconhecida nao deveria alterar o estado");

        // Politica sem memoria nao paga por isso: memoria vazia.
        verificar(PoliticaProporcional(50.0, 26.0, 5.0).memoria().empty(),
                  "politica sem estado deveria ter memoria vazia");

        // PARAMETROS DA FABRICA: o README documenta banda 45..55 e 24..28 para a
        // histerese, e alvos 50/26 com ganho 5 para a proporcional. Estes casos
        // existem para que mudar a configuracao de producao quebre um teste em
        // vez de deixar a documentacao desatualizada sem aviso.
        std::unique_ptr<controlador::Politica> daFabricaHisterese =
            criarPolitica("histerese");
        verificar(daFabricaHisterese->decidir({45.0, 24.0}).bomba == 100.0,
                  "fabrica: histerese deveria ligar em 45% de nivel");
        verificar(daFabricaHisterese->decidir({55.0, 28.0}).bomba == 0.0,
                  "fabrica: histerese deveria desligar em 55% de nivel");

        std::unique_ptr<controlador::Politica> daFabricaProporcional =
            criarPolitica("proporcional");
        const Atuacao daFabrica = daFabricaProporcional->decidir({40.0, 20.0});
        verificar(daFabrica.bomba == 50.0,
                  "fabrica: proporcional com alvo 50 e ganho 5 deveria dar 50% em nivel 40");
        verificar(daFabrica.aquecedor == 30.0,
                  "fabrica: proporcional com alvo 26 e ganho 5 deveria dar 30% em 20C");

        std::cout << "OK: Politicas - variacao real, fronteiras, memoria, saturacao, fabrica\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
