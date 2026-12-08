// politica.hpp -- a INTERFACE da politica de controle (padrao Strategy).
//
// Onde entra no sistema: a cada ciclo o controlador pega o nivel e a
// temperatura validados e pergunta a politica "quanto de bomba e quanto de
// aquecedor?". Ele so conhece esta interface (Politica), nunca a classe
// concreta: trocar a politica e trocar o objeto, sem mexer no controlador.
//
// Conceitos da disciplina que aparecem aqui:
//   - classe abstrata / interface: metodos virtuais puros (= 0);
//   - polimorfismo: o controlador chama decidir() pela referencia da base e
//     executa a versao da classe concreta;
//   - Strategy: familia de algoritmos intercambiaveis atras da mesma
//     interface, escolhida na montagem (criarPolitica).

#pragma once
#include <map>       // std::map: memoria da politica (nome -> numero)
#include <memory>    // std::unique_ptr: dono unico do objeto criado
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
    double bomba;       // % da bomba (enche o tanque)
    double aquecedor;   // % do aquecedor (esquenta a agua)
};

// Memoria de uma politica, como pares nome->numero.
//
// Deliberadamente simples: a politica precisa poder sobreviver ao fim do
// processo (o controlador roda com --uma-vez), mas nao pode conhecer JSON nem
// arquivo. Quem traduz isto para o disco e o EstadoControlador.
// Ex.: {"bomba_ligada": 1, "aquecedor_ligado": 0}.
using MemoriaPolitica = std::map<std::string, double>;

// Contrato da politica de controle: a estrategia do padrao Strategy.
//
// decidir() nao e const porque uma politica pode guardar estado entre ciclos
// (a de histerese guarda). A aula avisa: "se a politica guardar estado entre
// ciclos, os testes devem verificar sequencias de leituras".
class Politica {
public:
    // Destrutor virtual: o objeto e apagado pelo ponteiro da base
    // (unique_ptr<Politica>); sem "virtual" o destrutor da filha nao rodaria.
    virtual ~Politica() = default;
    // "= 0" = virtual pura: cada politica concreta e obrigada a implementar.
    virtual std::string nome() const = 0;   // "histerese" ou "proporcional"
    virtual Atuacao decidir(const EstadoProcesso& estado) = 0;

    // Politica sem memoria nao precisa redefinir nada: o padrao e memoria
    // vazia e restauracao que nao faz nada. Assim a PoliticaProporcional
    // continua com duas operacoes, e so quem tem estado paga por ele.
    virtual MemoriaPolitica memoria() const { return {}; }
    virtual void restaurarMemoria(const MemoriaPolitica&) {}
};

// Montagem: associa um nome de configuracao a um objeto concreto, como o
// criar_frete da aula. Lanca std::invalid_argument para nome desconhecido.
// E o UNICO lugar do controlador que conhece as classes concretas; o resto
// do codigo so ve Politica.
std::unique_ptr<Politica> criarPolitica(const std::string& nome);

}  // namespace controlador
