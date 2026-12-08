// relogio.cpp -- implementacao do relogio de producao e das conversoes entre
// o texto do timestamp do contrato e "segundos desde 1970" (ver relogio.hpp).

#include "relogio.hpp"

#include <chrono>      // std::chrono::system_clock: relogio do sistema
#include <cstdio>      // std::sscanf: le campos numericos de um texto
#include <iomanip>     // std::setw / std::setfill: zeros a esquerda na formatacao
#include <sstream>     // std::ostringstream: monta texto em memoria
#include <stdexcept>   // std::invalid_argument

namespace controlador {
namespace {   // namespace anonimo: o que esta aqui so e visivel neste arquivo

// Dias desde 1970-01-01 para uma data civil, sem depender de timegm (que e
// extensao POSIX e nao existe em todo compilador). Algoritmo de calendario
// proleptico gregoriano (o calendario atual, estendido para tras).
// Ideia geral: trata o ano como se comecasse em marco (assim o dia extra do
// bissexto fica no fim do "ano"), conta eras de 400 anos (146097 dias cada,
// ja com todos os bissextos) e no fim desloca para a epoca de 1970.
std::int64_t diasDesdeEpoca(std::int64_t ano, int mes, int dia) {
    ano -= mes <= 2 ? 1 : 0;   // janeiro e fevereiro contam como fim do ano anterior
    const std::int64_t era = (ano >= 0 ? ano : ano - 399) / 400;   // bloco de 400 anos
    const unsigned anoDaEra = static_cast<unsigned>(ano - era * 400);   // 0..399
    // Dia do ano contado a partir de 1 de marco (0..365). A formula
    // (153 * m + 2) / 5 da quantos dias existem antes do mes m.
    const unsigned diaDoAno =
        (153 * static_cast<unsigned>(mes + (mes > 2 ? -3 : 9)) + 2) / 5 +
        static_cast<unsigned>(dia) - 1;
    // Dias dentro da era: 365 por ano + 1 a cada 4 anos - 1 a cada 100
    // (as regras do bissexto; a de 400 ja esta embutida no tamanho da era).
    const unsigned diaDaEra =
        anoDaEra * 365 + anoDaEra / 4 - anoDaEra / 100 + diaDoAno;
    // 719468 = dias entre 0000-03-01 e 1970-01-01: muda a origem para 1970.
    return era * 146097 + static_cast<std::int64_t>(diaDaEra) - 719468;
}

}  // namespace

// Relogio de producao: pega o instante atual do sistema e converte para
// segundos inteiros desde 1970 (mesma unidade do timestamp da planta).
std::int64_t RelogioSistema::agoraEmSegundos() const {
    const auto agora = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(
               agora.time_since_epoch())
        .count();
}

// Le "AAAA-MM-DDTHH:MM:SSZ" e devolve segundos desde 1970 (UTC).
// Passos:
//   1) extrai os seis numeros e o caractere final;
//   2) recusa campos fora da faixa (mes 13, hora 24, minuto 60...);
//   3) recusa qualquer texto que nao seja exatamente a forma canonica do
//      contrato: o instante calculado, formatado de volta, precisa dar o mesmo
//      texto recebido. Isso recusa dia que nao existe (31 de fevereiro), falta
//      de zeros a esquerda ("2026-1-1"), espaco antes e lixo depois do "Z".
// Em qualquer recusa lanca std::invalid_argument: o chamador (Aquisicao) trata
// isso como aquisicao invalida, e nao como medicao nova.
std::int64_t interpretarInstanteUtc(const std::string& texto) {
    int ano = 0;
    int mes = 0;
    int dia = 0;
    int hora = 0;
    int minuto = 0;
    int segundo = 0;
    char sufixo = '\0';   // deve ser o 'Z' do contrato (Z = UTC, "Zulu")
    // sscanf devolve quantos campos conseguiu ler; precisam ser os 7.
    const int lidos = std::sscanf(texto.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d%c",
                                  &ano, &mes, &dia, &hora, &minuto, &segundo,
                                  &sufixo);
    // Passo 2: cada campo precisa estar na sua faixa.
    if (lidos != 7 || sufixo != 'Z' || mes < 1 || mes > 12 || dia < 1 ||
        dia > 31 || hora < 0 || hora > 23 || minuto < 0 || minuto > 59 ||
        segundo < 0 || segundo > 60) {
        throw std::invalid_argument("timestamp fora do formato do contrato: " + texto);
    }
    // Converte: dias inteiros * 86400 s + horas, minutos e segundos do dia.
    const std::int64_t segundos = diasDesdeEpoca(ano, mes, dia) * 86400 +
                                  hora * 3600 + minuto * 60 + segundo;
    // Passo 3: ida e volta. Se o texto nao for exatamente a forma canonica
    // (zeros a esquerda, data existente, nada antes ou depois), formatar de
    // volta produz outro texto, e a entrada e recusada.
    if (formatarInstanteUtc(segundos) != texto) {
        throw std::invalid_argument("timestamp fora do formato do contrato: " + texto);
    }
    return segundos;
}

// Operacao inversa: segundos desde 1970 -> "AAAA-MM-DDTHH:MM:SSZ".
std::string formatarInstanteUtc(std::int64_t segundos) {
    const std::time_t bruto = static_cast<std::time_t>(segundos);
    std::tm partes{};   // estrutura com ano, mes, dia, hora... separados
    // Quebra o instante em partes NO FUSO UTC. O #if escolhe a funcao certa
    // para cada sistema: gmtime_s no Windows, gmtime_r no Linux.
#if defined(_WIN32)
    gmtime_s(&partes, &bruto);
#else
    // gmtime_r, nunca localtime_r: o sufixo Z do contrato afirma que e UTC.
    gmtime_r(&bruto, &partes);
#endif
    // Monta o texto com zeros a esquerda (setfill('0') + setw(n)).
    // tm_year conta anos desde 1900 e tm_mon vai de 0 a 11, por isso o +1900 e o +1.
    std::ostringstream saida;
    saida << std::setfill('0') << std::setw(4) << (partes.tm_year + 1900) << '-'
          << std::setw(2) << (partes.tm_mon + 1) << '-' << std::setw(2)
          << partes.tm_mday << 'T' << std::setw(2) << partes.tm_hour << ':'
          << std::setw(2) << partes.tm_min << ':' << std::setw(2)
          << partes.tm_sec << 'Z';
    return saida.str();
}

}  // namespace controlador
