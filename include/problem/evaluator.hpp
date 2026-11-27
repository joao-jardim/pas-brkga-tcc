#ifndef PAS_PROBLEM_EVALUATOR_HPP
#define PAS_PROBLEM_EVALUATOR_HPP

#include "problem/instance.hpp"
#include "problem/solution.hpp"
#include <vector>
#include <string>

namespace pas {

// Estrutura detalhada do custo e violações da solução
struct CostBreakdown {
    double total_cost = 0.0;

    // Desalocação (Sala Virtual)
    int unallocated_count = 0;
    double unallocated_penalty = 0.0;

    // Violações de restrições duras (conflitos de sala / reservas / restrictions)
    int hard_violations = 0;
    double hard_penalty = 0.0;

    // Capacidade da sala excedida (alunos em pé)
    int capacity_violations = 0;
    double capacity_penalty = 0.0;

    // Ociosidade excessiva (> 50% da sala vazia)
    int high_waste_count = 0;
    double high_waste_penalty = 0.0;

    // Violações de preferências de professores e turmas
    int preference_violations = 0;
    double preference_penalty = 0.0;

        // Deslocamento de turmas e professores (ICEB <-> PSA)
    int student_displacement_count = 0;   // Trocas de prédio de turmas de alunos
    int professor_displacement_count = 0; // Trocas de prédio de professores
    int same_room_count = 0;              // Turmas consecutivas alocadas na mesma sala
    int same_building_count = 0;          // Turmas consecutivas no mesmo prédio (salas vizinhas)
    double displacement_penalty = 0.0;    // Bônus/penalidade total acumulada de deslocamento

    void print() const;
};

class Evaluator {
public:
    explicit Evaluator(const Instance& instance);

    // Configuração dos pesos das penalidades
    void set_weight_unallocated(double w) { weight_unallocated_ = w; }
    void set_weight_hard(double w) { weight_hard_ = w; }
    void set_weight_capacity(double w) { weight_capacity_ = w; }
    void set_weight_high_waste(double w) { weight_high_waste_ = w; }
    void set_weight_preference(double w) { weight_preference_ = w; }
    void set_weight_student_displacement(double w) { weight_student_displacement_ = w; }
    void set_weight_professor_displacement(double w) { weight_professor_displacement_ = w; }
    void set_bonus_same_room(double b) { bonus_same_room_ = b; }
    void set_bonus_same_building(double b) { bonus_same_building_ = b; }
    void set_weight_idle_seat(double w) { weight_idle_seat_ = w; }

    // Calcula a nota de qualidade de cada gene/reunião [0.0 a 1.0] para guiar o crossover adaptativo
    void compute_gene_quality(const Solution& solution, std::vector<float>& quality) const;

    // Reparte o fitness entre as aulas: cada aula recebe as próprias penalidades e metade
    // do bônus/penalidade de cada transição consecutiva de que participa.
    // A soma do vetor é exatamente igual a compute_cost(solution). Quanto menor, melhor.
    void compute_gene_cost(const Solution& solution, std::vector<float>& gene_cost) const;

    // Avaliação rápida (retorna apenas o valor de fitness / custo total para o BRKGA)
    double compute_cost(const Solution& solution) const;

    // Avaliação detalhada com diagnóstico completo de cada penalidade
    CostBreakdown evaluate(const Solution& solution) const;

    // Verifica se a atribuição de uma sala a um encontro respeita as regras duras (restrictions)
    bool violates_hard_restrictions(int meeting_id, int room_index) const;

    // Parcelas do custo usadas pela busca local (mesmas fórmulas de compute_cost):
    // custo próprio da aula na sala (sala virtual, regra dura, capacidade, ociosidade, preferências)
    double meeting_room_cost(int meeting_id, int room_index) const;
    // valor de uma transição consecutiva dadas as salas das duas aulas (0 se alguma for virtual)
    double transition_cost(const ConsecutiveTransition& t, int room_a, int room_b) const;

private:
    const Instance* instance_;

    // Pesos da função objetivo atualizados (Configuração Agressiva com Bônus Puros)
    double weight_unallocated_ = 25000.0; // Penalidade aumentada para aula na Sala Virtual
    double weight_hard_ = 100000.0;       // Penalidade severa por violação dura (choque)
    double weight_capacity_ = 20.0;       // Penalidade por aluno excedente na capacidade
    double weight_idle_seat_ = 1.0;       // Penalidade proporcional por espaço vazio até 60% da capacidade
    double weight_high_waste_ = 5.0;      // Manter retrocompatibilidade
    double weight_preference_ = 10.0;
    double weight_student_displacement_ = 50.0;   // Penalidade balanceada por troca de prédio de alunos (ICEB <-> PSA)
    double weight_professor_displacement_ = 20.0; // Penalidade por troca de prédio docente
    double bonus_same_room_ = 60.0;       // Bônus máximo quando turma continua na mesma sala
    double bonus_same_building_ = 25.0;   // Bônus para continuidade no mesmo prédio (salas vizinhas)

    // Pré-computação de restrições e preferências para cada encontro
    std::vector<std::vector<Preference>> meeting_preferences_;
    std::vector<std::vector<Restriction>> meeting_restrictions_;

    void precompute_meeting_rules();
};

} // namespace pas

#endif // PAS_PROBLEM_EVALUATOR_HPP
