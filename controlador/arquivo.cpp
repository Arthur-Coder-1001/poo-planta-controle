#include "arquivo.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace controlador {

std::string lerTexto(const std::string& caminho) {
    // Um diretorio nao e um documento. Sem esta checagem o ifstream abre o
    // diretorio sem reclamar, a leitura devolve vazio, e o erro so apareceria
    // depois como "JSON invalido" -- apontando para o lugar errado.
    std::error_code erroTipo;
    if (std::filesystem::is_directory(caminho, erroTipo)) {
        throw ErroArquivo("'" + caminho + "' e um diretorio, nao um arquivo");
    }
    std::ifstream arquivo(caminho, std::ios::binary);
    if (!arquivo) {
        throw ErroArquivo("nao foi possivel abrir '" + caminho + "'");
    }
    std::ostringstream conteudo;
    conteudo << arquivo.rdbuf();
    if (arquivo.bad()) {
        throw ErroArquivo("erro de leitura em '" + caminho + "'");
    }
    return conteudo.str();
}

void gravarAtomico(const std::string& caminho, const std::string& conteudo) {
    const std::string temporario = caminho + ".tmp";
    {
        std::ofstream arquivo(temporario, std::ios::binary | std::ios::trunc);
        if (!arquivo) {
            throw ErroArquivo("nao foi possivel criar '" + temporario + "'");
        }
        arquivo << conteudo << "\n";
        arquivo.flush();
        if (!arquivo) {
            throw ErroArquivo("falha ao escrever '" + temporario + "'");
        }
    }  // O bloco fecha o arquivo antes do rename: os dados precisam estar la.
    std::error_code erro;
    std::filesystem::rename(temporario, caminho, erro);
    if (erro) {
        std::remove(temporario.c_str());
        throw ErroArquivo("falha ao substituir '" + caminho + "': " + erro.message());
    }
}

}  // namespace controlador
