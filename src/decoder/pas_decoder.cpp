#include "decoder/pas_decoder.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace pas {

PASDecoder::PASDecoder(const Instance& instance, const Evaluator& evaluator)
    : instance_(&instance), evaluator_(&evaluator) {}

bool PASDecoder::is_viable(const Solution& solution, int meeting, int room) const {
    return solution.is_room_available(meeting, room) && !evaluator_->violates_restrictions(meeting, room);
}

// Aumento do custo ao alocar a aula na sala, dadas as aulas já alocadas. Os pares com aulas na
// sala virtual ficam de fora, pois custariam o mesmo em qualquer sala. Quando o par tem alunos e
// professor em comum, só a troca dos alunos é considerada aqui.
double PASDecoder::marginal_cost(const Solution& solution, int meeting, int room) const {
    const auto& rooms = instance_->get_classrooms();
    double cost = evaluator_->seat_cost(meeting, room);

    // Entre salas de mesmo custo, prefere a que deixa menos lugares livres.
    const int free_seats = rooms[room].capacity - instance_->get_meetings()[meeting].demand;
    if (free_seats >= 0) cost += free_seats * 0.001;

    for (const auto& pair : instance_->get_consecutive_pairs()) {
        int neighbor;
        if (pair.meeting_a == meeting) neighbor = pair.meeting_b;
        else if (pair.meeting_b == meeting) neighbor = pair.meeting_a;
        else continue;

        const int neighbor_room = solution.get_room(neighbor);
        if (neighbor_room == VIRTUAL_ROOM_INDEX || neighbor_room == room) continue;

        if (rooms[neighbor_room].building_id == rooms[room].building_id) {
            cost += weight::ROOM_CHANGE;
        } else {
            cost += weight::ROOM_CHANGE + weight::BUILDING_CHANGE +
                    (pair.is_student ? weight::STUDENT_MOVE : weight::PROFESSOR_MOVE);
        }
    }

    cost += evaluator_->count_unmet_preferences(meeting, room) * weight::PREFERENCE;
    return cost;
}

int PASDecoder::find_best_room(const Solution& solution, int meeting) const {
    int best_room = VIRTUAL_ROOM_INDEX;
    double best_cost = std::numeric_limits<double>::infinity();
    for (int r = 0; r < instance_->num_classrooms(); ++r) {
        if (!is_viable(solution, meeting, r)) continue;
        const double cost = marginal_cost(solution, meeting, r);
        if (cost < best_cost) {
            best_cost = cost;
            best_room = r;
        }
    }
    return best_room;
}

Solution PASDecoder::first_fit() const {
    Solution solution(*instance_);
    for (int m = 0; m < instance_->num_meetings(); ++m) {
        for (int r = 0; r < instance_->num_classrooms(); ++r) {
            if (is_viable(solution, m, r)) {
                solution.assign(m, r);
                break;
            }
        }
    }
    return solution;
}

Solution PASDecoder::best_fit() const {
    Solution solution(*instance_);
    for (int m = 0; m < instance_->num_meetings(); ++m) {
        solution.assign(m, find_best_room(solution, m));
    }
    return solution;
}

Solution PASDecoder::build_solution(const Chromosome& chromosome) const {
    std::vector<std::pair<double, int>> order(chromosome.size());
    for (size_t i = 0; i < chromosome.size(); ++i) order[i] = {chromosome[i], static_cast<int>(i)};
    std::sort(order.begin(), order.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });

    Solution solution(*instance_);
    for (const auto& [key, meeting] : order) {
        solution.assign(meeting, find_best_room(solution, meeting));
    }
    return solution;
}

double PASDecoder::decode(const Chromosome& chromosome) const {
    return evaluator_->compute_cost(build_solution(chromosome));
}

double PASDecoder::decode_with_gene_cost(const Chromosome& chromosome,
                                         std::vector<float>& gene_cost) const {
    const Solution solution = build_solution(chromosome);
    evaluator_->compute_gene_cost(solution, gene_cost);
    return evaluator_->compute_cost(solution);
}

double PASDecoder::decode_with_gene_score(const Chromosome& chromosome,
                                          std::vector<float>& gene_score) const {
    const Solution solution = build_solution(chromosome);
    evaluator_->compute_gene_score(solution, gene_score);
    return evaluator_->compute_cost(solution);
}

}  // namespace pas
