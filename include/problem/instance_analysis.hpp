#ifndef PAS_PROBLEM_INSTANCE_ANALYSIS_HPP
#define PAS_PROBLEM_INSTANCE_ANALYSIS_HPP

#include "problem/evaluator.hpp"
#include "problem/instance.hpp"

namespace pas {

// Características de uma instância que não dependem de nenhuma solução.
struct InstanceAnalysis {
    int student_pairs = 0;         // pares consecutivos com alunos em comum
    int professor_pairs = 0;       // pares consecutivos com professor em comum
    int common_pairs = 0;          // pares com alunos e professor em comum
    int meetings_in_blocks = 0;    // aulas em blocos com mais de uma aula
    int non_mandatory = 0;         // aulas de disciplinas que não são obrigatórias em nenhum curso
    int overloaded_slots = 0;      // horários com mais aulas que salas livres
    int min_unallocated = 0;       // número mínimo de aulas sem sala em qualquer solução
    double lower_bound = 0.0;      // limite inferior do custo
};

InstanceAnalysis analyze_instance(const Instance& instance, const Evaluator& evaluator,
                                  int max_block_size);

}  // namespace pas

#endif  // PAS_PROBLEM_INSTANCE_ANALYSIS_HPP
