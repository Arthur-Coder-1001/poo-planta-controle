#include <iostream>
#include <stdexcept>

#include "relogio.hpp"
#include "verificar.hpp"

using controlador::formatarInstanteUtc;
using controlador::interpretarInstanteUtc;
using controlador::Relogio;
using controlador::RelogioFixo;
using controlador::RelogioSistema;

// Objeto verificado: modulo relogio (controlador/relogio.hpp).
// Responsabilidades: traduzir o timestamp do contrato para segundos e de volta,
// recusar formato fora do contrato, e permitir que o teste controle o tempo.
int main() {
    try {
        // CASO COMUM: valor conhecido, conferido contra o calendario.
        // 2026-01-01T00:00:00Z = 56 anos * 365 dias + 14 bissextos = 20454 dias.
        verificar(interpretarInstanteUtc("2026-01-01T00:00:00Z") == 1767225600LL,
                  "instante de 2026-01-01 calculado errado");
        verificar(formatarInstanteUtc(0) == "1970-01-01T00:00:00Z",
                  "a epoca deveria formatar como 1970-01-01T00:00:00Z");

        // IDA E VOLTA: formatar o que foi interpretado devolve o original.
        for (const char* instante : {"1970-01-01T00:00:00Z", "2000-02-29T12:30:45Z",
                                     "2024-02-29T23:59:59Z", "2026-11-27T00:49:55Z",
                                     "2038-01-19T03:14:07Z"}) {
            verificar(formatarInstanteUtc(interpretarInstanteUtc(instante)) == instante,
                      "ida e volta do timestamp mudou o valor");
        }

        // FRONTEIRA: ano bissexto de verdade. 2024 e bissexto; 2100 nao seria,
        // e 2000 e (divisivel por 400) -- os tres casos do calendario.
        verificar(interpretarInstanteUtc("2024-03-01T00:00:00Z") -
                      interpretarInstanteUtc("2024-02-28T00:00:00Z") == 2 * 86400,
                  "fevereiro de 2024 deveria ter 29 dias");
        verificar(interpretarInstanteUtc("2023-03-01T00:00:00Z") -
                      interpretarInstanteUtc("2023-02-28T00:00:00Z") == 86400,
                  "fevereiro de 2023 deveria ter 28 dias");

        // FRONTEIRA: um segundo e um dia de diferenca.
        verificar(interpretarInstanteUtc("2026-01-01T00:00:01Z") -
                      interpretarInstanteUtc("2026-01-01T00:00:00Z") == 1,
                  "um segundo de diferenca calculado errado");
        verificar(interpretarInstanteUtc("2026-01-02T00:00:00Z") -
                      interpretarInstanteUtc("2026-01-01T00:00:00Z") == 86400,
                  "um dia de diferenca calculado errado");

        // FALHA: o contrato define o formato. Qualquer outro e recusado, em vez
        // de ser adivinhado -- um timestamp torto daria uma idade silenciosamente
        // errada, e a tela mostraria dado velho como se fosse atual.
        // Inclui textos que "quase" seguem o formato: dia que nao existe no
        // calendario, falta de zeros a esquerda, espaco antes, lixo depois do
        // Z e segundo 60 -- todos recusados pela verificacao de ida e volta.
        for (const char* mau : {"01/01/2026 00:00", "2026-01-01T00:00:00",
                                "2026-01-01 00:00:00Z", "2026-13-01T00:00:00Z",
                                "2026-01-32T00:00:00Z", "2026-01-01T24:00:00Z",
                                "2026-01-01T00:60:00Z", "", "abc", "Z",
                                "2026-02-31T00:00:00Z", "2023-02-29T00:00:00Z",
                                "2026-1-1T0:0:0Z", " 2026-01-01T00:00:00Z",
                                "2026-01-01T00:00:00Zlixo", "2026-01-01T00:00:60Z"}) {
            verificarLanca<std::invalid_argument>(
                [mau] { interpretarInstanteUtc(mau); },
                "timestamp fora do contrato deveria ser recusado");
        }

        // RELOGIO CONTROLADO: existe para o teste decidir que horas sao. Sem
        // isto, verificar obsolescencia exigiria esperar o tempo passar.
        RelogioFixo parado(1000);
        verificar(parado.agoraEmSegundos() == 1000, "RelogioFixo deveria devolver o instante dado");
        parado.definir(2000);
        verificar(parado.agoraEmSegundos() == 2000, "definir() deveria mudar o instante");

        // POLIMORFISMO: usado pela interface, o teste nao sabe qual relogio e.
        const Relogio& pelaInterface = parado;
        verificar(pelaInterface.agoraEmSegundos() == 2000,
                  "chamada pela interface deveria dar o mesmo resultado");

        // O relogio de producao devolve um instante plausivel (depois de 2020).
        const RelogioSistema sistema;
        verificar(sistema.agoraEmSegundos() > 1600000000LL,
                  "o relogio do sistema deveria devolver um instante atual");

        std::cout << "OK: relogio - valor conhecido, ida e volta, bissexto, recusas, relogio falso\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
