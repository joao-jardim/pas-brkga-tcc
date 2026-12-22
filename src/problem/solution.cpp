#include "problem/solution.hpp"

#include <fstream>

namespace pas {

Solution::Solution(const Instance& instance) : instance_(&instance) {
    reset();
}

void Solution::reset() {
    room_of_meeting_.assign(instance_->num_meetings(), VIRTUAL_ROOM_INDEX);
    grid_.assign(LAST_DAY + 1, std::vector<std::vector<int>>(
                                   LAST_SLOT + 1, std::vector<int>(instance_->num_classrooms(), FREE)));
}

bool Solution::is_room_available(int meeting, int room) const {
    const auto& m = instance_->get_meetings()[meeting];
    for (int slot : m.schedules) {
        if (instance_->is_room_reserved(room, m.day_of_week, slot)) return false;
        const int occupant = grid_[m.day_of_week][slot][room];
        if (occupant != FREE && occupant != meeting) return false;
    }
    return true;
}

bool Solution::assign(int meeting, int room) {
    const int old_room = room_of_meeting_[meeting];
    if (old_room != VIRTUAL_ROOM_INDEX) fill_grid(meeting, old_room, FREE);
    room_of_meeting_[meeting] = VIRTUAL_ROOM_INDEX;

    if (room == VIRTUAL_ROOM_INDEX) return true;
    if (!is_room_available(meeting, room)) return false;

    room_of_meeting_[meeting] = room;
    fill_grid(meeting, room, meeting);
    return true;
}

void Solution::fill_grid(int meeting, int room, int value) {
    const auto& m = instance_->get_meetings()[meeting];
    for (int slot : m.schedules) grid_[m.day_of_week][slot][room] = value;
}

int Solution::count_occupied_rooms(int day, int slot) const {
    int occupied = 0;
    for (int r = 0; r < instance_->num_classrooms(); ++r) {
        if (grid_[day][slot][r] != FREE || instance_->is_room_reserved(r, day, slot)) ++occupied;
    }
    return occupied;
}

bool Solution::export_to_csv(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out) return false;

    out << "MeetingID,CodigoDisciplina,NomeDisciplina,Turma,DiaSemana,NomeDia,HorarioID,Inicio,Fim,"
           "SalaID,NomeSala,Demanda,Capacidade,SalaVirtual\n";

    for (int i = 0; i < instance_->num_meetings(); ++i) {
        const auto& m = instance_->get_meetings()[i];
        const int room = room_of_meeting_[i];
        const bool is_virtual = room == VIRTUAL_ROOM_INDEX;
        const Classroom* c = is_virtual ? nullptr : &instance_->get_classrooms()[room];

        std::string classes;
        for (const auto& name : m.classes) classes += (classes.empty() ? "" : "/") + name;

        for (int slot : m.schedules) {
            const auto& schedule = instance_->get_schedules()[slot - 1];
            out << i << ",\"" << m.subject_code << "\",\"" << instance_->get_subject_name(m.subject_code)
                << "\",\"" << classes << "\"," << m.day_of_week << ",\""
                << Instance::day_name(m.day_of_week) << "\"," << slot << ",\"" << schedule.start_time
                << "\",\"" << schedule.end_time << "\"," << (is_virtual ? -1 : c->id) << ",\""
                << (is_virtual ? "SALA_VIRTUAL" : c->description) << "\"," << m.demand << ","
                << (is_virtual ? 9999 : c->capacity) << ",\"" << (is_virtual ? "SIM" : "NAO") << "\"\n";
        }
    }
    return true;
}

}  // namespace pas
