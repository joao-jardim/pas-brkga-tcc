#ifndef PAS_PROBLEM_EVALUATOR_HPP
#define PAS_PROBLEM_EVALUATOR_HPP

#include "problem/instance.hpp"
#include "problem/solution.hpp"

#include <vector>

namespace pas {

// Pesos da função objetivo. Todas as parcelas são penalidades não negativas.
namespace weight {
inline constexpr double UNALLOCATED = 25000.0;     // aula na sala virtual
inline constexpr double HARD_VIOLATION = 100000.0; // restrição obrigatória violada
inline constexpr double EXCESS_STUDENT = 20.0;     // aluno acima da capacidade
inline constexpr double IDLE_SEAT = 1.0;           // lugar que falta para a ocupação mínima
inline constexpr double PREFERENCE = 10.0;         // atributo de preferência não atendido
inline constexpr double ROOM_CHANGE = 35.0;        // par de aulas consecutivas em salas diferentes
inline constexpr double BUILDING_CHANGE = 25.0;    // adicional se as salas são de prédios diferentes
inline constexpr double STUDENT_MOVE = 50.0;       // adicional se há alunos trocando de prédio
inline constexpr double PROFESSOR_MOVE = 20.0;     // adicional se há professor trocando de prédio
}  // namespace weight

inline constexpr double MIN_OCCUPANCY = 0.60;

// Custo de uma solução separado por parcela, com as contagens usadas nas tabelas.
struct CostBreakdown {
    double total_cost = 0.0;

    int unallocated = 0;
    int hard_violations = 0;
    int excess_students = 0;
    int low_occupancy = 0;
    int unmet_preferences = 0;
    int student_moves = 0;    // trocas de prédio de alunos
    int professor_moves = 0;  // trocas de prédio de professores
    int same_room = 0;        // pares consecutivos na mesma sala
    int same_building = 0;    // pares consecutivos em outra sala do mesmo prédio

    double low_occupancy_cost = 0.0;
    double pairs_cost = 0.0;
};

class Evaluator {
public:
    explicit Evaluator(const Instance& instance);

    double compute_cost(const Solution& solution) const;
    CostBreakdown evaluate(const Solution& solution) const;

    // Reparte o custo entre as aulas: cada uma recebe o próprio custo e metade do custo de cada
    // par consecutivo de que participa. A soma do vetor é igual a compute_cost.
    void compute_gene_cost(const Solution& solution, std::vector<float>& gene_cost) const;

    // Nota heurística de 0 (ruim) a 1 (boa) de cada aula, usada pela primeira versão do
    // cruzamento por blocos.
    void compute_gene_score(const Solution& solution, std::vector<float>& gene_score) const;

    // As funções abaixo exigem uma sala física, exceto meeting_cost e pair_cost, que também
    // aceitam a sala virtual.
    bool violates_restrictions(int meeting, int room) const;
    double seat_cost(int meeting, int room) const;        // capacidade e ocupação mínima
    int count_unmet_preferences(int meeting, int room) const;
    double meeting_cost(int meeting, int room) const;     // custo da aula sem os pares
    double pair_cost(const ConsecutivePair& pair, int room_a, int room_b) const;

private:
    const Instance* instance_;
    std::vector<std::vector<RoomRule>> preferences_;   // regras que se aplicam a cada aula
    std::vector<std::vector<RoomRule>> restrictions_;
};

}  // namespace pas

#endif  // PAS_PROBLEM_EVALUATOR_HPP
