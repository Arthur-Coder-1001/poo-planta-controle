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
class PoliticaHisterese : public Politica {
    double nivelLiga_;
    double nivelDesliga_;
    double temperaturaLiga_;
    double temperaturaDesliga_;
    bool bombaLigada_ = false;
    bool aquecedorLigado_ = false;

public:
    // Lanca std::invalid_argument se liga >= desliga (banda invertida ou nula).
    PoliticaHisterese(double nivelLiga, double nivelDesliga,
                      double temperaturaLiga, double temperaturaDesliga);

    std::string nome() const override { return "histerese"; }
    Atuacao decidir(const EstadoProcesso& estado) override;

    // A memoria desta politica precisa atravessar o fim do processo: com
    // --uma-vez o controlador morre a cada ciclo, e sem persistir o estado a
    // banda morta deixaria de existir -- o atuador voltaria a chavear a cada
    // ciclo, que e exatamente o que a histerese existe para evitar.
    MemoriaPolitica memoria() const override;
    void restaurarMemoria(const MemoriaPolitica& memoria) override;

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
// NAO tem memoria: a mesma entrada da sempre a mesma saida.
class PoliticaProporcional : public Politica {
    double alvoNivel_;
    double alvoTemperatura_;
    double ganho_;

public:
    // Lanca std::invalid_argument se o ganho nao for finito e positivo.
    PoliticaProporcional(double alvoNivel, double alvoTemperatura, double ganho);

    std::string nome() const override { return "proporcional"; }
    Atuacao decidir(const EstadoProcesso& estado) override;
};

}  // namespace controlador
