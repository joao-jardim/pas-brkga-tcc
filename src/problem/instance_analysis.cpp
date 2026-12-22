#include "problem/instance_analysis.hpp"

#include "brkga/blocks.hpp"
#include "problem/solution.hpp"

#include <algorithm>
#include <vector>

namespace pas {

namespace {

// Conta os horários sobrecarregados e soma o maior excesso de cada sequência de horários
// sobrecarregados seguidos do mesmo dia. A soma só é um mínimo válido de aulas sem sala se
// nenhuma aula ocupar duas sequências, o que vale para aulas em horários seguidos.
void analyze_overload(const Instance& instance, InstanceAnalysis& analysis) {
    std::vector<std::vector<int>> demand(LAST_DAY + 1, std::vector<int>(LAST_SLOT + 1, 0));
    for (const auto& m : instance.get_meetings()) {
        for (int slot : m.schedules) ++demand[m.day_of_week][slot];
    }

    const Solution empty(instance);
    for (int day = 1; day <= LAST_DAY; ++day) {
        int sequence_max = 0;
        for (int slot = 1; slot <= LAST_SLOT; ++slot) {
            const int free_rooms = instance.num_classrooms() - empty.count_occupied_rooms(day, slot);
            const int excess = demand[day][slot] - free_rooms;
            if (excess > 0) {
                ++analysis.overloaded_slots;
                sequence_max = std::max(sequence_max, excess);
            } else {
                analysis.min_unallocated += sequence_max;
                sequence_max = 0;
            }
        }
        analysis.min_unallocated += sequence_max;
    }
}

// Cada aula fica com a sua sala mais barata, permitindo duas aulas na mesma sala e horário e
// ignorando o custo dos pares. As aulas que não podem ter sala trocam esse custo pelo da sala
// virtual; para o limite ser válido, supõe-se que sejam as de maior custo.
double compute_lower_bound(const Instance& instance, const Evaluator& evaluator, int min_unallocated) {
    const Solution empty(instance);
    double sum = 0.0;
    double largest = 0.0;
    for (int m = 0; m < instance.num_meetings(); ++m) {
        double cheapest = weight::UNALLOCATED;
        for (int r = 0; r < instance.num_classrooms(); ++r) {
            if (empty.is_room_available(m, r) && !evaluator.violates_restrictions(m, r)) {
                cheapest = std::min(cheapest, evaluator.meeting_cost(m, r));
            }
        }
        sum += cheapest;
        largest = std::max(largest, cheapest);
    }
    return sum + min_unallocated * (weight::UNALLOCATED - largest);
}

}  // namespace

InstanceAnalysis analyze_instance(const Instance& instance, const Evaluator& evaluator,
                                  int max_block_size) {
    InstanceAnalysis analysis;
    for (const auto& pair : instance.get_consecutive_pairs()) {
        if (pair.is_student) ++analysis.student_pairs;
        if (pair.is_professor) ++analysis.professor_pairs;
        if (pair.is_student && pair.is_professor) ++analysis.common_pairs;
    }
    for (const auto& block :
         build_blocks(instance.get_consecutive_pairs(), instance.num_meetings(), max_block_size)) {
        if (block.size() > 1) analysis.meetings_in_blocks += static_cast<int>(block.size());
    }
    for (const auto& m : instance.get_meetings()) {
        if (!instance.is_mandatory(m.subject_code)) ++analysis.non_mandatory;
    }
    analyze_overload(instance, analysis);
    analysis.lower_bound = compute_lower_bound(instance, evaluator, analysis.min_unallocated);
    return analysis;
}

}  // namespace pas
