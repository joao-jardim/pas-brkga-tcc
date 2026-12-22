#ifndef PAS_PROBLEM_SOLUTION_HPP
#define PAS_PROBLEM_SOLUTION_HPP

#include "problem/instance.hpp"

#include <string>
#include <vector>

namespace pas {

// Alocação das aulas nas salas. Mantém a sala de cada aula e a ocupação de cada sala por dia e
// horário, para que a disponibilidade seja consultada sem percorrer as outras aulas.
class Solution {
public:
    explicit Solution(const Instance& instance);

    // Volta todas as aulas para a sala virtual.
    void reset();

    int get_room(int meeting) const { return room_of_meeting_[meeting]; }

    // Indica se a sala está livre (sem reserva e sem outra aula) em todos os horários da aula.
    bool is_room_available(int meeting, int room) const;

    // Aloca a aula na sala, liberando a anterior. Devolve false, com a aula na sala virtual, se
    // a sala não estiver disponível.
    bool assign(int meeting, int room);
    void unassign(int meeting) { assign(meeting, VIRTUAL_ROOM_INDEX); }

    // Número de salas com aula ou reserva no dia e horário.
    int count_occupied_rooms(int day, int slot) const;

    // Grava uma linha por aula e horário.
    bool export_to_csv(const std::string& filename) const;

private:
    static constexpr int FREE = -1;

    const Instance* instance_;
    std::vector<int> room_of_meeting_;
    std::vector<std::vector<std::vector<int>>> grid_;  // [dia][horário][sala] = aula ou FREE

    void fill_grid(int meeting, int room, int value);
};

}  // namespace pas

#endif  // PAS_PROBLEM_SOLUTION_HPP
