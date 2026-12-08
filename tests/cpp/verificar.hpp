#pragma once
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>

// Apoio minimo para os testes autorais, no mesmo estilo do exemplo
// exemplos/testes/autorais_medicao.cpp: sem framework, so uma verificacao que
// lanca com mensagem clara. O main do teste devolve 0 em sucesso.
//
// Como um teste C++ deste projeto funciona: cada tests/cpp/autorais_*.cpp e
// um programa com main proprio. O Makefile compila esse main junto com as
// classes do controlador (sem o main.cpp do aplicativo) e tools/testar.py
// executa o binario. Codigo de saida 0 = passou; diferente de 0 = falhou.

// Se a condicao for falsa, lanca excecao com a mensagem. O try/catch do main
// do teste captura, imprime "FALHOU: <mensagem>" e devolve 1.
inline void verificar(bool condicao, const char* mensagem) {
    if (!condicao) {
        throw std::runtime_error(mensagem);
    }
}

// Verifica que a acao lanca a excecao esperada. Usado para os casos de falha.
template <typename Excecao, typename Acao>
inline void verificarLanca(Acao acao, const char* mensagem) {
    bool lancou = false;
    try {
        acao();
    } catch (const Excecao&) {
        lancou = true;
    }
    verificar(lancou, mensagem);
}

// Diretorio temporario proprio do teste, removido no destrutor. Garante que um
// teste nao veja os arquivos de outro (isolamento pedido no enunciado).
class DiretorioTemporario {
    std::filesystem::path caminho_;

public:
    DiretorioTemporario() {
        std::random_device semente;
        caminho_ = std::filesystem::temp_directory_path() /
                   ("poo-teste-" + std::to_string(semente()));
        std::filesystem::create_directories(caminho_);
    }

    ~DiretorioTemporario() {
        std::error_code erro;
        std::filesystem::remove_all(caminho_, erro);
    }

    DiretorioTemporario(const DiretorioTemporario&) = delete;
    DiretorioTemporario& operator=(const DiretorioTemporario&) = delete;

    std::string arquivo(const std::string& nome) const {
        return (caminho_ / nome).string();
    }
};
