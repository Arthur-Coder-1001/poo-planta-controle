// arquivo.cpp -- leitura completa e publicacao atomica (ver arquivo.hpp).

#include "arquivo.hpp"

#include <cstdio>       // std::remove: apaga o temporario se o rename falhar
#include <filesystem>   // std::filesystem::rename / is_directory
#include <fstream>      // std::ifstream / std::ofstream: arquivos
#include <sstream>      // std::ostringstream: junta o conteudo lido

namespace controlador {

std::string lerTexto(const std::string& caminho) {
    // Um diretorio nao e um documento. Sem esta checagem o ifstream abre o
    // diretorio sem reclamar, a leitura devolve vazio, e o erro so apareceria
    // depois como "JSON invalido" -- apontando para o lugar errado.
    // A versao com std::error_code nao lanca excecao: se nem der para
    // consultar, segue e quem falha e a abertura logo abaixo.
    std::error_code erroTipo;
    if (std::filesystem::is_directory(caminho, erroTipo)) {
        throw ErroArquivo("'" + caminho + "' e um diretorio, nao um arquivo");
    }
    // Modo binario: le os bytes exatamente como estao (sem traduzir \r\n).
    std::ifstream arquivo(caminho, std::ios::binary);
    if (!arquivo) {   // arquivo ausente ou sem permissao
        throw ErroArquivo("nao foi possivel abrir '" + caminho + "'");
    }
    // rdbuf() despeja o arquivo inteiro de uma vez no ostringstream.
    std::ostringstream conteudo;
    conteudo << arquivo.rdbuf();
    if (arquivo.bad()) {   // erro de E/S no meio da leitura
        throw ErroArquivo("erro de leitura em '" + caminho + "'");
    }
    return conteudo.str();
}

void gravarAtomico(const std::string& caminho, const std::string& conteudo) {
    // O temporario fica no MESMO diretorio do destino: renomear dentro do
    // mesmo sistema de arquivos e uma troca atomica; entre discos nao seria.
    // O nome fixo "<destino>.tmp" e seguro porque cada arquivo tem um unico
    // escritor (contrato): ninguem mais grava esse mesmo temporario.
    const std::string temporario = caminho + ".tmp";
    {
        // trunc: se sobrou um .tmp de uma falha anterior, comeca do zero.
        std::ofstream arquivo(temporario, std::ios::binary | std::ios::trunc);
        if (!arquivo) {   // pasta inexistente ou sem permissao
            throw ErroArquivo("nao foi possivel criar '" + temporario + "'");
        }
        arquivo << conteudo << "\n";   // "\n" final, igual ao gravar_json da planta
        arquivo.flush();               // empurra os dados para o sistema operacional
        if (!arquivo) {                // disco cheio, por exemplo
            throw ErroArquivo("falha ao escrever '" + temporario + "'");
        }
    }  // O bloco fecha o arquivo antes do rename: os dados precisam estar la.
    // Troca o destino pelo temporario de uma vez. Em caso de erro, apaga o
    // temporario para nao deixar lixo e avisa quem chamou. O destino antigo
    // continua intacto: o leitor ainda ve o snapshot anterior inteiro.
    std::error_code erro;
    std::filesystem::rename(temporario, caminho, erro);
    if (erro) {
        std::remove(temporario.c_str());
        throw ErroArquivo("falha ao substituir '" + caminho + "': " + erro.message());
    }
}

}  // namespace controlador
