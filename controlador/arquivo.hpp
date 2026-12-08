#pragma once
#include <stdexcept>
#include <string>

namespace controlador {

// Falha ao ler o arquivo de entrada: ausente, ilegivel ou vazio. Separada de
// ErroJson porque a causa e diferente e o diagnostico precisa dizer qual foi.
class ErroArquivo : public std::runtime_error {
public:
    explicit ErroArquivo(const std::string& mensagem) : std::runtime_error(mensagem) {}
};

// Le o arquivo inteiro. Lanca ErroArquivo se nao existir ou nao abrir.
std::string lerTexto(const std::string& caminho);

// Publica o documento completo: grava em "<caminho>.tmp" no mesmo diretorio,
// fecha, e renomeia sobre o destino. O rename e atomico no sistema de
// arquivos, entao um leitor concorrente ve o arquivo antigo inteiro ou o novo
// inteiro, nunca metade. Mesma tecnica do gravar_json da planta (os.replace).
void gravarAtomico(const std::string& caminho, const std::string& conteudo);

}  // namespace controlador
