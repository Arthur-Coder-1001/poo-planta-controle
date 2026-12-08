// arquivo.hpp -- a fronteira entre o controlador e o disco.
//
// Onde entra no sistema: e por aqui que o controlador LE planta.json e
// ESCREVE comando_planta.json, telemetria.json e controlador_estado.json.
// Nenhuma outra parte do controlador abre arquivo; assim, "como se le e se
// grava" fica num lugar so (coesao, modulo 01).
//
// Regra do contrato atendida aqui (docs/CONTRATO.md, secao 5): cada escritor
// grava primeiro num arquivo temporario no mesmo diretorio e depois substitui
// o destino por renomeacao. Assim quem le nunca pega um JSON pela metade.

#pragma once
#include <stdexcept>
#include <string>

namespace controlador {

// Falha ao ler o arquivo de entrada: ausente, ilegivel ou vazio. Separada de
// ErroJson porque a causa e diferente e o diagnostico precisa dizer qual foi.
// Herda de std::runtime_error, entao pode ser capturada como std::exception
// em geral ou como ErroArquivo em particular.
class ErroArquivo : public std::runtime_error {
public:
    explicit ErroArquivo(const std::string& mensagem) : std::runtime_error(mensagem) {}
};

// Le o arquivo inteiro e devolve o conteudo como texto.
// Lanca ErroArquivo se nao existir, nao abrir, for um diretorio ou falhar
// durante a leitura.
std::string lerTexto(const std::string& caminho);

// Publica o documento completo: grava em "<caminho>.tmp" no mesmo diretorio,
// fecha, e renomeia sobre o destino. O rename e atomico no sistema de
// arquivos, entao um leitor concorrente ve o arquivo antigo inteiro ou o novo
// inteiro, nunca metade. Mesma tecnica do gravar_json da planta (os.replace).
// Lanca ErroArquivo se nao conseguir criar, escrever ou renomear.
void gravarAtomico(const std::string& caminho, const std::string& conteudo);

}  // namespace controlador
