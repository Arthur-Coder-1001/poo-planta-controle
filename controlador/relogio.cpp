#include "relogio.hpp"

#include <chrono>
#include <cstdio>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace controlador {
namespace {

// Dias desde 1970-01-01 para uma data civil, sem depender de timegm (que e
// extensao POSIX). Algoritmo de calendario proleptico gregoriano.
std::int64_t diasDesdeEpoca(std::int64_t ano, int mes, int dia) {
    ano -= mes <= 2 ? 1 : 0;
    const std::int64_t era = (ano >= 0 ? ano : ano - 399) / 400;
    const unsigned anoDaEra = static_cast<unsigned>(ano - era * 400);
    const unsigned diaDoAno =
        (153 * static_cast<unsigned>(mes + (mes > 2 ? -3 : 9)) + 2) / 5 +
        static_cast<unsigned>(dia) - 1;
    const unsigned diaDaEra =
        anoDaEra * 365 + anoDaEra / 4 - anoDaEra / 100 + diaDoAno;
    return era * 146097 + static_cast<std::int64_t>(diaDaEra) - 719468;
}

}  // namespace

std::int64_t RelogioSistema::agoraEmSegundos() const {
    const auto agora = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(
               agora.time_since_epoch())
        .count();
}

std::int64_t interpretarInstanteUtc(const std::string& texto) {
    int ano = 0;
    int mes = 0;
    int dia = 0;
    int hora = 0;
    int minuto = 0;
    int segundo = 0;
    char sufixo = '\0';
    const int lidos = std::sscanf(texto.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d%c",
                                  &ano, &mes, &dia, &hora, &minuto, &segundo,
                                  &sufixo);
    if (lidos != 7 || sufixo != 'Z' || mes < 1 || mes > 12 || dia < 1 ||
        dia > 31 || hora < 0 || hora > 23 || minuto < 0 || minuto > 59 ||
        segundo < 0 || segundo > 60) {
        throw std::invalid_argument("timestamp fora do formato do contrato: " + texto);
    }
    return diasDesdeEpoca(ano, mes, dia) * 86400 + hora * 3600 + minuto * 60 +
           segundo;
}

std::string formatarInstanteUtc(std::int64_t segundos) {
    const std::time_t bruto = static_cast<std::time_t>(segundos);
    std::tm partes{};
#if defined(_WIN32)
    gmtime_s(&partes, &bruto);
#else
    // gmtime_r, nunca localtime_r: o sufixo Z do contrato afirma que e UTC.
    gmtime_r(&bruto, &partes);
#endif
    std::ostringstream saida;
    saida << std::setfill('0') << std::setw(4) << (partes.tm_year + 1900) << '-'
          << std::setw(2) << (partes.tm_mon + 1) << '-' << std::setw(2)
          << partes.tm_mday << 'T' << std::setw(2) << partes.tm_hour << ':'
          << std::setw(2) << partes.tm_min << ':' << std::setw(2)
          << partes.tm_sec << 'Z';
    return saida.str();
}

}  // namespace controlador
