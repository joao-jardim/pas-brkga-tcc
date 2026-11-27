#include "localsearch/local_search.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace pas {

namespace {
constexpr double EPS = 1e-9;
}

LocalSearchStats local_search(Solution& solution, const Instance& instance,
                              const Evaluator& evaluator) {
    auto start = std::chrono::high_resolution_clock::now();
    LocalSearchStats st;
    st.cost_before = evaluator.compute_cost(solution);

    const auto& meetings = instance.get_meetings();
    const auto& transitions = instance.get_consecutive_transitions();
    const int m_count = instance.num_meetings();
    const int n_rooms = instance.num_classrooms();

    // Transições de que cada aula participa
    std::vector<std::vector<int>> trans_of(m_count);
    for (int t = 0; t < static_cast<int>(transitions.size()); ++t) {
        trans_of[transitions[t].meeting_a].push_back(t);
        trans_of[transitions[t].meeting_b].push_back(t);
    }

    // Grupos de aulas com o mesmo dia e exatamente os mesmos horários (candidatas à troca)
    std::map<std::pair<int, std::vector<int>>, std::vector<int>> groups;
    for (int m = 0; m < m_count; ++m) {
        std::vector<int> sch = meetings[m].schedules;
        std::sort(sch.begin(), sch.end());
        groups[{meetings[m].day_of_week, sch}].push_back(m);
    }

    // Valor das transições 'ts' com as salas atuais, exceto as aulas a/b que recebem ra/rb
    auto trans_value = [&](const std::vector<int>& ts, int a, int ra, int b, int rb) {
        double v = 0.0;
        for (int t : ts) {
            const auto& tr = transitions[t];
            auto room = [&](int x) {
                if (x == a) return ra;
                if (x == b) return rb;
                return solution.get_room(x);
            };
            v += evaluator.transition_cost(tr, room(tr.meeting_a), room(tr.meeting_b));
        }
        return v;
    };

    double delta_sum = 0.0;
    bool improved = true;
    while (improved) {
        improved = false;
        st.passes++;

        // Vizinhança 1: mover uma aula para outra sala física livre
        for (int m = 0; m < m_count; ++m) {
            for (int r = 0; r < n_rooms; ++r) {
                int cur = solution.get_room(m);
                if (r == cur) continue;
                if (!solution.is_room_available(m, r) || evaluator.violates_hard_restrictions(m, r)) continue;

                double delta = evaluator.meeting_room_cost(m, r) - evaluator.meeting_room_cost(m, cur)
                             + trans_value(trans_of[m], m, r, -1, -1)
                             - trans_value(trans_of[m], m, cur, -1, -1);
                if (delta < -EPS) {
                    solution.assign(m, r);
                    delta_sum += delta;
                    st.moves++;
                    if (cur == VIRTUAL_ROOM_INDEX) st.moves_from_virtual++;
                    improved = true;
                }
            }
        }

        // Vizinhança 2: trocar as salas de duas aulas com os mesmos horários
        for (const auto& g : groups) {
            const auto& ms = g.second;
            for (size_t i = 0; i < ms.size(); ++i) {
                for (size_t j = i + 1; j < ms.size(); ++j) {
                    int a = ms[i], b = ms[j];
                    int ra = solution.get_room(a), rb = solution.get_room(b);
                    if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX || ra == rb) continue;
                    if (evaluator.violates_hard_restrictions(a, rb) ||
                        evaluator.violates_hard_restrictions(b, ra)) continue;

                    // União das transições das duas aulas (sem contar duas vezes)
                    std::vector<int> ts = trans_of[a];
                    ts.insert(ts.end(), trans_of[b].begin(), trans_of[b].end());
                    std::sort(ts.begin(), ts.end());
                    ts.erase(std::unique(ts.begin(), ts.end()), ts.end());

                    double delta = evaluator.meeting_room_cost(a, rb) + evaluator.meeting_room_cost(b, ra)
                                 - evaluator.meeting_room_cost(a, ra) - evaluator.meeting_room_cost(b, rb)
                                 + trans_value(ts, a, rb, b, ra)
                                 - trans_value(ts, a, ra, b, rb);
                    if (delta < -EPS) {
                        solution.unassign(a);
                        solution.unassign(b);
                        solution.assign(a, rb);
                        solution.assign(b, ra);
                        delta_sum += delta;
                        st.swaps++;
                        improved = true;
                    }
                }
            }
        }
    }

    st.cost_after = evaluator.compute_cost(solution);
    st.delta_ok = std::fabs(st.cost_after - (st.cost_before + delta_sum)) < 1e-6;
    st.time_sec = std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - start).count();
    return st;
}

} // namespace pas
