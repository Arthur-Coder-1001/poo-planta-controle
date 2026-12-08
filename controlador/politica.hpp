#pragma once
#include <map>
#include <memory>
#include <string>

namespace controlador {

// Estado do processo visto pela politica: so os numeros de que ela precisa.
//
// A politica NAO recebe a Aquisicao inteira de proposito. A aula de Strategy
// define a entrada como "leituras ja validadas, sem ligacao com o arquivo de
// origem": assim a politica nao conhece JSON, nem arquivo, nem sessao, e o
// teste dela e so montar dois numeros.
struct EstadoProcesso {
    double nivel;        // %
    double temperatura;  // C
};

// Atuacao decidida pela politica, em percentual de 0 a 100.
struct Atuacao {
    double bomba;
    double aquecedor;
};

// Memoria de uma politica, como pares nome->numero.
//
// Deliberadamente simples: a politica precisa poder sobreviver ao fim do
// processo (o controlador roda com --uma-vez), mas nao pode conhecer JSON nem
// arquivo. Quem traduz isto para o disco e o EstadoControlador.
using MemoriaPolitica = std::map<std::string, double>;

// Contrato da politica de controle: a estrategia do padrao Strategy.
//
// decidir() nao e const porque uma politica pode guardar estado entre ciclos
// (a de histerese guarda). A aula avisa: "se a politica guardar estado entre
// ciclos, os testes devem verificar sequencias de leituras".
class Politica {
public:
    virtual ~Politica() = default;
    virtual std::string nome() const = 0;
    virtual Atuacao decidir(const EstadoProcesso& estado) = 0;

    // Politica sem memoria nao precisa redefinir nada: o padrao e memoria
    // vazia e restauracao que nao faz nada. Assim a PoliticaProporcional
    // continua com duas operacoes, e so quem tem estado paga por ele.
    virtual MemoriaPolitica memoria() const { return {}; }
    virtual void restaurarMemoria(const MemoriaPolitica&) {}
};

// Montagem: associa um nome de configuracao a um objeto concreto, como o
// criar_frete da aula. Lanca std::invalid_argument para nome desconhecido.
std::unique_ptr<Politica> criarPolitica(const std::string& nome);

}  // namespace controlador
