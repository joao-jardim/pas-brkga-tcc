#include "problem/evaluator.hpp"

#include <algorithm>
#include <iterator>

namespace pas {

namespace {

std::vector<std::vector<RoomRule>> rules_by_meeting(const std::vector<RoomRule>& rules,
                                                    const std::vector<Meeting>& meetings) {
    std::vector<std::vector<RoomRule>> result(meetings.size());
    for (size_t m = 0; m < meetings.size(); ++m) {
        std::copy_if(rules.begin(), rules.end(), std::back_inserter(result[m]),
                     [&](const RoomRule& rule) { return rule.applies_to(meetings[m]); });
    }
    return result;
}

}  // namespace

Evaluator::Evaluator(const Instance& instance)
    : instance_(&instance),
      preferences_(rules_by_meeting(instance.get_preferences(), instance.get_meetings())),
      restrictions_(rules_by_meeting(instance.get_restrictions(), instance.get_meetings())) {}

bool Evaluator::violates_restrictions(int meeting, int room) const {
    const auto& c = instance_->get_classrooms()[room];
    for (const auto& rule : restrictions_[meeting]) {
        if (rule.building && *rule.building != c.building_id) return true;
        if (rule.floor && *rule.floor != c.floor) return true;
        if (rule.projector && *rule.projector != c.projector) return true;
        if (rule.board && *rule.board != c.board) return true;
    }
    return false;
}

double Evaluator::seat_cost(int meeting, int room) const {
    const int demand = instance_->get_meetings()[meeting].demand;
    const int capacity = instance_->get_classrooms()[room].capacity;
    if (demand > capacity) return (demand - capacity) * weight::EXCESS_STUDENT;

    const double min_demand = MIN_OCCUPANCY * capacity;
    if (demand > 0 && demand < min_demand) return (min_demand - demand) * weight::IDLE_SEAT;
    return 0.0;
}

// Uma preferência por sala sem projetor não é penalizada quando a sala tem projetor.
int Evaluator::count_unmet_preferences(int meeting, int room) const {
    const auto& c = instance_->get_classrooms()[room];
    int unmet = 0;
    for (const auto& rule : preferences_[meeting]) {
        if (rule.building && *rule.building != c.building_id) ++unmet;
        if (rule.floor && *rule.floor != c.floor) ++unmet;
        if (rule.projector && *rule.projector && !c.projector) ++unmet;
        if (rule.board && *rule.board != c.board) ++unmet;
    }
    return unmet;
}

double Evaluator::meeting_cost(int meeting, int room) const {
    if (room == VIRTUAL_ROOM_INDEX) return weight::UNALLOCATED;

    double cost = violates_restrictions(meeting, room) ? weight::HARD_VIOLATION : 0.0;
    cost += seat_cost(meeting, room);
    cost += count_unmet_preferences(meeting, room) * weight::PREFERENCE;
    return cost;
}

double Evaluator::pair_cost(const ConsecutivePair& pair, int room_a, int room_b) const {
    if (room_a == VIRTUAL_ROOM_INDEX || room_b == VIRTUAL_ROOM_INDEX) {
        return weight::ROOM_CHANGE + weight::BUILDING_CHANGE;
    }
    if (room_a == room_b) return 0.0;

    const auto& rooms = instance_->get_classrooms();
    if (rooms[room_a].building_id == rooms[room_b].building_id) return weight::ROOM_CHANGE;

    double cost = weight::ROOM_CHANGE + weight::BUILDING_CHANGE;
    if (pair.is_student) cost += weight::STUDENT_MOVE;
    if (pair.is_professor) cost += weight::PROFESSOR_MOVE;
    return cost;
}

double Evaluator::compute_cost(const Solution& solution) const {
    double total = 0.0;
    for (int m = 0; m < instance_->num_meetings(); ++m) {
        total += meeting_cost(m, solution.get_room(m));
    }
    for (const auto& pair : instance_->get_consecutive_pairs()) {
        total += pair_cost(pair, solution.get_room(pair.meeting_a), solution.get_room(pair.meeting_b));
    }
    return total;
}

void Evaluator::compute_gene_cost(const Solution& solution, std::vector<float>& gene_cost) const {
    gene_cost.resize(instance_->num_meetings());
    for (int m = 0; m < instance_->num_meetings(); ++m) {
        gene_cost[m] = static_cast<float>(meeting_cost(m, solution.get_room(m)));
    }
    for (const auto& pair : instance_->get_consecutive_pairs()) {
        const double cost =
            pair_cost(pair, solution.get_room(pair.meeting_a), solution.get_room(pair.meeting_b));
        gene_cost[pair.meeting_a] += static_cast<float>(cost / 2.0);
        gene_cost[pair.meeting_b] += static_cast<float>(cost / 2.0);
    }
}

CostBreakdown Evaluator::evaluate(const Solution& solution) const {
    CostBreakdown b;
    const auto& meetings = instance_->get_meetings();
    const auto& rooms = instance_->get_classrooms();

    for (int m = 0; m < instance_->num_meetings(); ++m) {
        const int room = solution.get_room(m);
        if (room == VIRTUAL_ROOM_INDEX) {
            ++b.unallocated;
            continue;
        }
        if (violates_restrictions(m, room)) ++b.hard_violations;
        b.unmet_preferences += count_unmet_preferences(m, room);

        if (meetings[m].demand > rooms[room].capacity) {
            b.excess_students += meetings[m].demand - rooms[room].capacity;
        } else if (const double cost = seat_cost(m, room); cost > 0.0) {
            ++b.low_occupancy;
            b.low_occupancy_cost += cost;
        }
    }

    for (const auto& pair : instance_->get_consecutive_pairs()) {
        const int room_a = solution.get_room(pair.meeting_a);
        const int room_b = solution.get_room(pair.meeting_b);
        b.pairs_cost += pair_cost(pair, room_a, room_b);
        if (room_a == VIRTUAL_ROOM_INDEX || room_b == VIRTUAL_ROOM_INDEX) continue;

        if (room_a == room_b) {
            ++b.same_room;
        } else if (rooms[room_a].building_id == rooms[room_b].building_id) {
            ++b.same_building;
        } else {
            if (pair.is_student) ++b.student_moves;
            if (pair.is_professor) ++b.professor_moves;
        }
    }

    b.total_cost = b.unallocated * weight::UNALLOCATED + b.hard_violations * weight::HARD_VIOLATION +
                   b.excess_students * weight::EXCESS_STUDENT + b.low_occupancy_cost +
                   b.unmet_preferences * weight::PREFERENCE + b.pairs_cost;
    return b;
}

// Os valores desta nota foram escolhidos à mão. O tipo de quadro não entra na nota.
void Evaluator::compute_gene_score(const Solution& solution, std::vector<float>& gene_score) const {
    const auto& meetings = instance_->get_meetings();
    const auto& rooms = instance_->get_classrooms();
    gene_score.assign(meetings.size(), 0.65f);

    for (int m = 0; m < instance_->num_meetings(); ++m) {
        const int room = solution.get_room(m);
        float& score = gene_score[m];
        if (room == VIRTUAL_ROOM_INDEX) {
            score = 0.05f;
            continue;
        }
        if (violates_restrictions(m, room)) {
            score = 0.0f;
            continue;
        }

        const int demand = meetings[m].demand;
        const auto& c = rooms[room];
        score += (demand > c.capacity) ? -0.35f : 0.10f;

        const double min_demand = MIN_OCCUPANCY * c.capacity;
        if (demand > 0 && demand < min_demand) {
            const float missing = static_cast<float>((min_demand - demand) / min_demand);
            score -= 0.15f * missing;
        }

        for (const auto& rule : preferences_[m]) {
            if (rule.building && *rule.building != c.building_id) score -= 0.05f;
            if (rule.floor && *rule.floor != c.floor) score -= 0.03f;
            if (rule.projector && *rule.projector && !c.projector) score -= 0.03f;
        }
    }

    for (const auto& pair : instance_->get_consecutive_pairs()) {
        const int room_a = solution.get_room(pair.meeting_a);
        const int room_b = solution.get_room(pair.meeting_b);
        if (room_a == VIRTUAL_ROOM_INDEX || room_b == VIRTUAL_ROOM_INDEX) continue;

        float change = 0.0f;
        if (room_a == room_b) change = 0.25f;
        else if (rooms[room_a].building_id == rooms[room_b].building_id) change = 0.12f;
        else if (pair.is_student) change = -0.20f;
        else continue;

        for (int m : {pair.meeting_a, pair.meeting_b}) {
            gene_score[m] = change > 0.0f ? std::min(1.0f, gene_score[m] + change)
                                          : std::max(0.0f, gene_score[m] + change);
        }
    }

    for (float& score : gene_score) score = std::clamp(score, 0.0f, 1.0f);
}

}  // namespace pas
