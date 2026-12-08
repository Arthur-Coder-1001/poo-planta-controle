// politicas.hpp -- as DUAS estrategias concretas de controle.
//
// As duas herdam de Politica (politica.hpp) e implementam decidir(). Para a
// MESMA entrada elas decidem DIFERENTE (requisito de variacao real de
// politica): com nivel 48%, a histerese partindo de desligada deixa a bomba
// em 0%, e a proporcional liga em 10% (ganho 5 x erro 2).

#pragma once
#include <string>

#include "politica.hpp"

namespace controlador {

// Politica 1 - LIGA/DESLIGA COM HISTERESE
//
// Liga o atuador em 100% quando a grandeza cai ate o limite inferior e so
// desliga quando ela sobe ate o limite superior. Entre os dois limites a
// decisao anterior e mantida: isso e a banda morta.
//
// Por que esta politica: sem banda morta, um valor oscilando em volta do alvo
// faria o atuador ligar e desligar a cada ciclo. A histerese troca precisao
// por menos chaveamento, que em equipamento real e desgaste.
//
// Tem MEMORIA: a saida depende do que foi decidido no ciclo anterior.
//
// Comportamento com a planta do projeto: o nivel oscila entre 45% e 55%
// (bomba ligada sobe ~2%/ciclo, desligada desce ~1%/ciclo) e a temperatura
// fica entre ~24C e ~29C.
class PoliticaHisterese : public Politica {
    double nivelLiga_;            // nivel <= este valor: liga a bomba
    double nivelDesliga_;         // nivel >= este valor: desliga a bomba
    double temperaturaLiga_;      // temperatura <= este valor: liga o aquecedor
    double temperaturaDesliga_;   // temperatura >= este valor: desliga o aquecedor
    bool bombaLigada_ = false;       // memoria: decisao anterior da bomba
    bool aquecedorLigado_ = false;   // memoria: decisao anterior do aquecedor

public:
    // Lanca std::invalid_argument se algum limite nao for numero finito ou se
    // liga >= desliga (banda invertida ou nula).
    PoliticaHisterese(double nivelLiga, double nivelDesliga,
                      double temperaturaLiga, double temperaturaDesliga);

    // "override": o compilador confere que isto redefine um metodo da base.
    std::string nome() const override { return "histerese"; }
    Atuacao decidir(const EstadoProcesso& estado) override;

    // A memoria desta politica precisa atravessar o fim do processo: com
    // --uma-vez o controlador morre a cada ciclo, e sem persistir o estado a
    // banda morta deixaria de existir -- o atuador voltaria a chavear a cada
    // ciclo, que e exatamente o que a histerese existe para evitar.
    MemoriaPolitica memoria() const override;
    void restaurarMemoria(const MemoriaPolitica& memoria) override;

    // Getters usados pelos testes para conferir o estado interno.
    bool bombaLigada() const { return bombaLigada_; }
    bool aquecedorLigado() const { return aquecedorLigado_; }
};

// Politica 2 - PROPORCIONAL SATURADA
//
// A atuacao cresce com a distancia ate o alvo: atuacao = ganho * (alvo - medido),
// limitada a 0..100. Perto do alvo atua pouco, longe atua muito.
//
// Por que esta politica: a aproximacao e suave, sem o degrau do liga/desliga.
// O custo e que ela nunca zera o erro completamente (erro em regime) e que o
// ganho precisa ser escolhido.
//
// Comportamento com a planta do projeto: estabiliza em nivel ~43,3% (alvo 50)
// e temperatura ~23,9C (alvo 26). E o erro em regime: para segurar o nivel a
// bomba precisa de ~33%, e 33% so sai da formula com erro de ~6,7%.
//
// NAO tem memoria: a mesma entrada da sempre a mesma saida.
class PoliticaProporcional : public Politica {
    double alvoNivel_;         // % que a politica tenta alcancar
    double alvoTemperatura_;   // C que a politica tenta alcancar
    double ganho_;             // % de atuacao por unidade de erro

public:
    // Lanca std::invalid_argument se o ganho nao for finito e positivo ou se
    // algum alvo nao for numero finito.
    PoliticaProporcional(double alvoNivel, double alvoTemperatura, double ganho);

    std::string nome() const override { return "proporcional"; }
    Atuacao decidir(const EstadoProcesso& estado) override;
};

}  // namespace controlador
