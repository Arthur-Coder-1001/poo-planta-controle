#include <iostream>

#include "json.hpp"
#include "verificar.hpp"

using controlador::ErroJson;
using controlador::Json;

// Objeto verificado: Json (controlador/json.hpp).
// Responsabilidades: aceitar o subconjunto do contrato, recusar sintaxe
// invalida, distinguir inteiro de fracionario e preservar o texto do numero.
int main() {
    try {
        // CASO COMUM: le objeto aninhado e acha os campos.
        const Json documento = Json::analisar(
            R"({"versao": 1, "valor": 63.25, "lista": [1, 2], "nada": null})");
        verificar(documento.eObjeto(), "documento deveria ser objeto");
        verificar(documento.em("versao").comoInteiro() == 1, "versao lida errada");
        verificar(documento.em("lista").itens().size() == 2, "lista lida errada");
        verificar(documento.em("nada").eNulo(), "null deveria ser nulo");
        verificar(!documento.tem("ausente"), "tem() achou campo inexistente");

        // REGRA CENTRAL: o numero preserva o texto original, para a telemetria
        // poder republicar 63.25 como 63.25 e nao como 63.249999...
        verificar(documento.em("valor").lexema() == "63.25",
                  "o lexema do numero precisa ser preservado");
        verificar(Json::analisar(R"({"a": 0.0})").serializar() == R"({"a": 0.0})",
                  "serializar deveria devolver o mesmo texto de numero");

        // FRONTEIRA: inteiro contra fracionario. O contrato exige inteiro em
        // versao e id, e 1.0 nao e inteiro JSON.
        verificar(documento.em("versao").eInteiro(), "1 deveria ser inteiro");
        verificar(!Json::analisar("1.0").eInteiro(), "1.0 nao e inteiro JSON");
        verificar(!Json::analisar("1e2").eInteiro(), "1e2 nao e inteiro JSON");
        verificar(!Json::analisar("true").eInteiro(), "true nao e inteiro JSON");
        verificarLanca<ErroJson>([] { Json::analisar("1.5").comoInteiro(); },
                                 "comoInteiro em fracionario deve lancar");

        // FALHA: sintaxe invalida precisa ser recusada, nao adivinhada.
        for (const char* mau : {"{", "", "{\"a\":1,}", "[1,]", "1 2", "{'a':1}",
                                "nulo", "--1", "01.", "\"sem fim"}) {
            verificarLanca<ErroJson>([mau] { Json::analisar(mau); },
                                     "sintaxe invalida foi aceita");
        }

        // FALHA: textos "quase JSON" que a especificacao proibe. Zero a
        // esquerda, quebra de linha crua dentro de aspas e chave repetida
        // precisam ser recusados, nao interpretados de algum jeito.
        for (const char* mau : {"01", "-01", "{\"ciclo\": 01}", "\"a\nb\"",
                                "{\"a\": 1, \"a\": 2}"}) {
            verificarLanca<ErroJson>([mau] { Json::analisar(mau); },
                                     "JSON proibido pela especificacao foi aceito");
        }
        // FRONTEIRA: zero sozinho e zero com fracao continuam validos.
        verificar(Json::analisar("0").lexema() == "0", "0 deveria ser aceito");
        verificar(Json::analisar("-0.5").lexema() == "-0.5", "-0.5 deveria ser aceito");

        // FALHA: aninhamento absurdo e recusado com ErroJson em vez de
        // esgotar a pilha e derrubar o processo. Ate o limite, funciona.
        verificarLanca<ErroJson>([] { Json::analisar(std::string(200000, '[')); },
                                 "aninhamento profundo deveria ser recusado");
        verificar(Json::analisar("[[[[[[[[[[1]]]]]]]]]]").eVetor(),
                  "aninhamento de 10 niveis deveria ser aceito");

        // FALHA: inteiro que nao cabe em 64 bits nao vira outro numero.
        verificarLanca<ErroJson>([] { Json::analisar("99999999999999999999").comoInteiro(); },
                                 "inteiro gigante deveria ser recusado");

        // FALHA: campo obrigatorio ausente e erro de tipo.
        verificarLanca<ErroJson>([&] { documento.em("ausente"); },
                                 "campo ausente deveria lancar");
        verificarLanca<ErroJson>([&] { documento.em("versao").comoTexto(); },
                                 "numero lido como texto deveria lancar");

        // CASO COMUM: escapes e UTF-8 passam e voltam.
        verificar(Json::analisar(R"("a\nb")").comoTexto() == "a\nb",
                  "escape \\n lido errado");
        // Texto UTF-8 passa direto, como a planta grava (ensure_ascii=False).
        const std::string acentuado = "\xc3\xa9";  // e-agudo em UTF-8
        verificar(Json::analisar("\"\xc3\xa9\"").comoTexto() == acentuado,
                  "UTF-8 deveria passar direto");

        // O escape \\u do JSON deve produzir os mesmos bytes UTF-8.
        const std::string escapado = std::string("\"") + "\\u00e9" + "\"";
        verificar(Json::analisar(escapado).comoTexto() == acentuado,
                  "escape \\u deveria virar UTF-8");

        std::cout << "OK: Json - leitura, lexema preservado, inteiro vs fracionario, recusas\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
