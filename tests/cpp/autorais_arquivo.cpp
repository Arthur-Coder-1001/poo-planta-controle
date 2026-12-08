#include <filesystem>
#include <iostream>

#include "arquivo.hpp"
#include "verificar.hpp"

using controlador::ErroArquivo;
using controlador::gravarAtomico;
using controlador::lerTexto;

// Objeto verificado: modulo arquivo (controlador/arquivo.hpp).
// Responsabilidades: ler o arquivo inteiro, e publicar um documento de forma
// que um leitor concorrente nunca veja metade dele.
int main() {
    try {
        const DiretorioTemporario pasta;
        const std::string caminho = pasta.arquivo("saida.json");

        // CASO COMUM: gravar e ler de volta.
        gravarAtomico(caminho, "{\"a\": 1}");
        verificar(lerTexto(caminho) == "{\"a\": 1}\n",
                  "o conteudo gravado deveria voltar na leitura, com fim de linha");

        // REGRA CENTRAL: depois da publicacao nao pode sobrar arquivo temporario.
        // Se sobrasse, um leitor poderia abrir o .tmp pensando ser o destino.
        verificar(!std::filesystem::exists(caminho + ".tmp"),
                  "o arquivo temporario deveria ter sido renomeado, nao deixado para tras");

        // CASO COMUM: publicar de novo substitui por inteiro, sem sobra do
        // conteudo antigo (que era maior).
        gravarAtomico(caminho, "{}");
        verificar(lerTexto(caminho) == "{}\n",
                  "a segunda publicacao deveria substituir o documento inteiro");
        verificar(!std::filesystem::exists(caminho + ".tmp"),
                  "a segunda publicacao tambem nao deveria deixar .tmp");

        // FRONTEIRA: documento vazio ainda e um documento.
        gravarAtomico(caminho, "");
        verificar(lerTexto(caminho) == "\n", "documento vazio deveria gravar so o fim de linha");

        // FRONTEIRA: documento grande, para exercitar o caminho de escrita.
        const std::string grande(200000, 'x');
        gravarAtomico(caminho, grande);
        verificar(lerTexto(caminho).size() == grande.size() + 1,
                  "documento grande deveria ser gravado inteiro");

        // FALHA: ler arquivo que nao existe e erro de ARQUIVO, nao de conteudo.
        verificarLanca<ErroArquivo>(
            [&] { lerTexto(pasta.arquivo("nao_existe.json")); },
            "ler arquivo ausente deveria lancar ErroArquivo");

        // FALHA: gravar em diretorio que nao existe.
        verificarLanca<ErroArquivo>(
            [&] { gravarAtomico(pasta.arquivo("sem/essa/pasta.json"), "{}"); },
            "gravar em diretorio inexistente deveria lancar ErroArquivo");

        // FALHA: ler um diretorio como se fosse arquivo.
        verificarLanca<ErroArquivo>(
            [&] { lerTexto(pasta.arquivo("")); },
            "ler um diretorio deveria lancar ErroArquivo");

        std::cout << "OK: arquivo - publicacao atomica, substituicao, e falhas de E/S\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << "FALHOU: " << erro.what() << '\n';
        return 1;
    }
}
