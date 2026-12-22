#ifndef PAS_LOCALSEARCH_LOCAL_SEARCH_HPP
#define PAS_LOCALSEARCH_LOCAL_SEARCH_HPP

#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/solution.hpp"

namespace pas {

struct LocalSearchStats {
    int moves = 0;       // aulas movidas para uma sala livre
    int swaps = 0;       // trocas de sala entre duas aulas
    double time = 0.0;   // segundos
};

// Busca local de primeira melhora aplicada à solução recebida. Repete duas vizinhanças até que
// nenhuma melhore o custo: mover uma aula para uma sala livre e trocar as salas de duas aulas do
// mesmo dia com os mesmos horários.
LocalSearchStats local_search(Solution& solution, const Instance& instance, const Evaluator& evaluator);

}  // namespace pas

#endif  // PAS_LOCALSEARCH_LOCAL_SEARCH_HPP
