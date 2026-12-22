#include "localsearch/local_search.hpp"

#include "utils/timer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace pas {

namespace {

constexpr double MIN_IMPROVEMENT = 1e-9;

class LocalSearch {
public:
    LocalSearch(Solution& solution, const Instance& instance, const Evaluator& evaluator)
        : solution_(solution), instance_(instance), evaluator_(evaluator),
          pairs_(instance.get_consecutive_pairs()), pairs_of_(instance.num_meetings()) {
        for (int p = 0; p < static_cast<int>(pairs_.size()); ++p) {
            pairs_of_[pairs_[p].meeting_a].push_back(p);
            pairs_of_[pairs_[p].meeting_b].push_back(p);
        }
        for (int m = 0; m < instance.num_meetings(); ++m) {
            std::vector<int> slots = instance.get_meetings()[m].schedules;
            std::sort(slots.begin(), slots.end());
            same_time_[{instance.get_meetings()[m].day_of_week, slots}].push_back(m);
        }
    }

    LocalSearchStats run() {
        const Timer timer;
        const double initial_cost = evaluator_.compute_cost(solution_);
        bool improved = true;
        while (improved) {
            improved = move_meetings();
            improved = swap_meetings() || improved;
        }
        assert(std::fabs(evaluator_.compute_cost(solution_) - (initial_cost + total_delta_)) < 1e-6);
        (void)initial_cost;
        stats_.time = timer.seconds();
        return stats_;
    }

private:
    Solution& solution_;
    const Instance& instance_;
    const Evaluator& evaluator_;
    const std::vector<ConsecutivePair>& pairs_;
    std::vector<std::vector<int>> pairs_of_;  // índices dos pares de cada aula
    std::map<std::pair<int, std::vector<int>>, std::vector<int>> same_time_;  // (dia, horários) -> aulas
    LocalSearchStats stats_;
    double total_delta_ = 0.0;

    bool move_meetings() {
        bool improved = false;
        for (int m = 0; m < instance_.num_meetings(); ++m) {
            for (int room = 0; room < instance_.num_classrooms(); ++room) {
                const int current = solution_.get_room(m);
                if (room == current || !solution_.is_room_available(m, room) ||
                    evaluator_.violates_restrictions(m, room)) {
                    continue;
                }
                const double delta = evaluator_.meeting_cost(m, room) - evaluator_.meeting_cost(m, current) +
                                     pairs_cost(pairs_of_[m], m, room) - pairs_cost(pairs_of_[m], m, current);
                if (delta < -MIN_IMPROVEMENT) {
                    solution_.assign(m, room);
                    total_delta_ += delta;
                    ++stats_.moves;
                    improved = true;
                }
            }
        }
        return improved;
    }

    bool swap_meetings() {
        bool improved = false;
        for (const auto& [time, meetings] : same_time_) {
            for (size_t i = 0; i < meetings.size(); ++i) {
                for (size_t j = i + 1; j < meetings.size(); ++j) {
                    improved = try_swap(meetings[i], meetings[j]) || improved;
                }
            }
        }
        return improved;
    }

    bool try_swap(int a, int b) {
        const int room_a = solution_.get_room(a);
        const int room_b = solution_.get_room(b);
        if (room_a == VIRTUAL_ROOM_INDEX || room_b == VIRTUAL_ROOM_INDEX || room_a == room_b ||
            evaluator_.violates_restrictions(a, room_b) || evaluator_.violates_restrictions(b, room_a)) {
            return false;
        }

        // Aulas com os mesmos horários não formam par entre si, então nenhum par se repete.
        std::vector<int> pairs = pairs_of_[a];
        pairs.insert(pairs.end(), pairs_of_[b].begin(), pairs_of_[b].end());
        std::sort(pairs.begin(), pairs.end());

        const double delta = evaluator_.meeting_cost(a, room_b) + evaluator_.meeting_cost(b, room_a) -
                             evaluator_.meeting_cost(a, room_a) - evaluator_.meeting_cost(b, room_b) +
                             pairs_cost(pairs, a, room_b, b, room_a) - pairs_cost(pairs, a, room_a, b, room_b);
        if (delta >= -MIN_IMPROVEMENT) return false;

        solution_.unassign(a);
        solution_.unassign(b);
        solution_.assign(a, room_b);
        solution_.assign(b, room_a);
        total_delta_ += delta;
        ++stats_.swaps;
        return true;
    }

    // Custo dos pares supondo a aula a na sala room_a e a aula b na sala room_b.
    double pairs_cost(const std::vector<int>& pairs, int a, int room_a, int b = -1,
                      int room_b = VIRTUAL_ROOM_INDEX) const {
        const auto room_of = [&](int meeting) {
            if (meeting == a) return room_a;
            if (meeting == b) return room_b;
            return solution_.get_room(meeting);
        };
        double cost = 0.0;
        for (int p : pairs) {
            cost += evaluator_.pair_cost(pairs_[p], room_of(pairs_[p].meeting_a), room_of(pairs_[p].meeting_b));
        }
        return cost;
    }
};

}  // namespace

LocalSearchStats local_search(Solution& solution, const Instance& instance, const Evaluator& evaluator) {
    return LocalSearch(solution, instance, evaluator).run();
}

}  // namespace pas
