#ifndef PAS_PROBLEM_SOLUTION_HPP
#define PAS_PROBLEM_SOLUTION_HPP

#include "problem/instance.hpp"
#include <vector>
#include <string>
#include <iostream>

namespace pas {

class Solution {
public:
    explicit Solution(const Instance& instance);

    // Reseta a solução para o estado inicial (todos os encontros na Sala Virtual)
    void reset();

    // Consulta e atribuição
    int get_room(int meeting_id) const { return room_of_meeting_[meeting_id]; }
    bool is_virtual(int meeting_id) const { return room_of_meeting_[meeting_id] == VIRTUAL_ROOM_INDEX; }

    // Verifica se uma sala física está livre em todos os horários e dia do encontro
    // e se não viola nenhuma reserva fixa da instituição
    bool is_room_available(int meeting_id, int room_index) const;

    // Aloca o encontro em uma sala física (0 a C-1) ou na Sala Virtual (VIRTUAL_ROOM_INDEX = -1)
    bool assign(int meeting_id, int room_index);

    // Desaloca o encontro (move de volta para a Sala Virtual)
    void unassign(int meeting_id);

    // Getters de estado
    const std::vector<int>& get_room_assignments() const { return room_of_meeting_; }
    int num_meetings() const { return static_cast<int>(room_of_meeting_.size()); }
    int count_unallocated() const; // Quantos encontros estão na Sala Virtual

    // Consulta de ocupação da grade: grid_[dia (1..7)][horario (1..16)][sala_idx (0..C-1)] = meeting_id
    int get_occupant(int day_of_week, int schedule_id, int room_index) const;

    // Impressão limpa e legível no terminal da ocupação por horário
    void print_occupancy_matrix() const;

    // Amostra detalhada de uma sala específica (Grade semanal daquela sala)
    void print_classroom_schedule(int room_index) const;

    // Exporta a Grade Geral completa para um arquivo CSV legível no Excel / Numbers
    bool export_to_csv(const std::string& filename) const;

    // Exportação em formato legível de resumo
    void print_allocation_summary() const;

private:
    const Instance* instance_;
    std::vector<int> room_of_meeting_; // room_of_meeting_[m] = room_index (-1 para Sala Virtual)

    // Grid 3D de ocupação física: [dia 0..7][horario 0..16][sala 0..C-1]
    std::vector<std::vector<std::vector<int>>> grid_;

    void clear_grid();
};

} // namespace pas

#endif // PAS_PROBLEM_SOLUTION_HPP
