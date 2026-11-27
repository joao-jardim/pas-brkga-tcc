#ifndef PAS_LOCALSEARCH_LOCAL_SEARCH_HPP
#define PAS_LOCALSEARCH_LOCAL_SEARCH_HPP

#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/solution.hpp"

namespace pas {

// Resumo de uma execução da busca local
struct LocalSearchStats {
    double cost_before = 0.0;   // compute_cost antes da busca
    double cost_after = 0.0;    // compute_cost depois da busca
    int moves = 0;              // aulas movidas para outra sala (inclui saídas da sala virtual)
    int moves_from_virtual = 0; // aulas tiradas da sala virtual
    int swaps = 0;              // trocas de sala entre duas aulas com os mesmos horários
    int passes = 0;             // passadas completas pela vizinhança
    double time_sec = 0.0;
    bool delta_ok = true;       // soma dos deltas locais confere com o custo completo
};

// Busca local de pós-otimização (primeira melhora, repete até não haver melhora).
// Vizinhanças: (1) mover uma aula para outra sala física livre em todos os seus horários;
// (2) trocar as salas de duas aulas do mesmo dia com exatamente os mesmos horários.
// Só aceita movimentos que reduzem o custo. A solução é alterada no lugar.
LocalSearchStats local_search(Solution& solution, const Instance& instance,
                              const Evaluator& evaluator);

} // namespace pas

#endif // PAS_LOCALSEARCH_LOCAL_SEARCH_HPP
