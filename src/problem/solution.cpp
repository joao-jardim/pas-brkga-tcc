#include "problem/solution.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>

namespace pas {

// Construtor: vincula a solução aos dados da instância e inicializa o estado zerado
Solution::Solution(const Instance& instance) : instance_(&instance) {
    reset();
}

// Reseta a solução para o estado inicial:
// Todas as aulas são enviadas para a Sala Virtual (VIRTUAL_ROOM_INDEX = -1)
// e a matriz física de ocupação é totalmente desocupada (-1).
void Solution::reset() {
    int m_count = instance_->num_meetings();
    room_of_meeting_.assign(m_count, VIRTUAL_ROOM_INDEX);
    clear_grid();
}

// Limpa a grade física: marca todas as posições [dia][horario][sala] como -1 (livre)
void Solution::clear_grid() {
    int n_rooms = instance_->num_classrooms();
    grid_.assign(8, std::vector<std::vector<int>>(17, std::vector<int>(n_rooms, -1)));
}

// Verifica se a sala física 'room_index' pode receber o encontro 'meeting_id':
// Regra 1: A sala não pode possuir reserva fixa prévia naquele dia e horários;
// Regra 2: Nenhum outro encontro pode já estar ocupando essa sala física naqueles horários.
bool Solution::is_room_available(int meeting_id, int room_index) const {
    if (room_index < 0 || room_index >= instance_->num_classrooms()) {
        return false;
    }
    const auto& m = instance_->get_meetings()[meeting_id];
    int day = m.day_of_week;

    for (int s : m.schedules) {
        if (s < 1 || s > 16) continue;

        // 1. Checa bloqueio institucional (reserva fixa)
        if (instance_->is_room_reserved(room_index, day, s)) {
            return false;
        }

        // 2. Checa conflito de horário com outra aula já alocada nesta sala física
        if (grid_[day][s][room_index] != -1 && grid_[day][s][room_index] != meeting_id) {
            return false;
        }
    }
    return true; // A sala está 100% desimpedida em todos os blocos de horário da aula
}

// Aloca o encontro 'meeting_id' na sala 'room_index':
// Se room_index == -1 (VIRTUAL_ROOM_INDEX), aloca na Sala Virtual.
// Se for sala física, preenche a matriz grid_ nos horários correspondentes.
bool Solution::assign(int meeting_id, int room_index) {
    if (meeting_id < 0 || meeting_id >= static_cast<int>(room_of_meeting_.size())) {
        return false;
    }

    // Se a aula já estava alocada em outra sala física, desvincula primeiro
    unassign(meeting_id);

    // Caso de alocação na Sala Virtual (desalocação de espaço físico)
    if (room_index == VIRTUAL_ROOM_INDEX) {
        room_of_meeting_[meeting_id] = VIRTUAL_ROOM_INDEX;
        return true;
    }

    // Caso de alocação em sala física: valida se não há choque
    if (!is_room_available(meeting_id, room_index)) {
        return false;
    }

    room_of_meeting_[meeting_id] = room_index;
    const auto& m = instance_->get_meetings()[meeting_id];
    for (int s : m.schedules) {
        if (s >= 1 && s <= 16) {
            grid_[m.day_of_week][s][room_index] = meeting_id; // Marca ocupação no grid
        }
    }
    return true;
}

// Desaloca o encontro de qualquer sala física, liberando os horários no grid,
// e retornando a aula para a Sala Virtual (-1).
void Solution::unassign(int meeting_id) {
    if (meeting_id < 0 || meeting_id >= static_cast<int>(room_of_meeting_.size())) {
        return;
    }

    int old_room = room_of_meeting_[meeting_id];
    // Se estava alocada em sala física, limpa as posições correspondentes do grid
    if (old_room != VIRTUAL_ROOM_INDEX && old_room >= 0 && old_room < instance_->num_classrooms()) {
        const auto& m = instance_->get_meetings()[meeting_id];
        for (int s : m.schedules) {
            if (s >= 1 && s <= 16 && grid_[m.day_of_week][s][old_room] == meeting_id) {
                grid_[m.day_of_week][s][old_room] = -1; // Desocupa o slot de tempo
            }
        }
    }
    room_of_meeting_[meeting_id] = VIRTUAL_ROOM_INDEX;
}

// Conta o total de encontros que ficaram sem sala física (alocados na Sala Virtual)
int Solution::count_unallocated() const {
    int unalloc = 0;
    for (int r : room_of_meeting_) {
        if (r == VIRTUAL_ROOM_INDEX) {
            unalloc++;
        }
    }
    return unalloc;
}

int Solution::get_occupant(int day_of_week, int schedule_id, int room_index) const {
    if (day_of_week < 1 || day_of_week > 7 || schedule_id < 1 || schedule_id > 16 ||
        room_index < 0 || room_index >= instance_->num_classrooms()) {
        return -1;
    }
    return grid_[day_of_week][schedule_id][room_index];
}

// Exibe um resumo estatístico da alocação (% de salas físicas vs sala virtual)
void Solution::print_allocation_summary() const {
    int total = num_meetings();
    int unalloc = count_unallocated();
    int allocated = total - unalloc;

    std::cout << "--------------------------------------------------------\n";
    std::cout << "               RESUMO DA ALOCAÇÃO                      \n";
    std::cout << "--------------------------------------------------------\n";
    std::cout << "Total de Aulas:      " << total << "\n";
    std::cout << "Alocadas em Salas:   " << allocated << " (" 
              << std::fixed << std::setprecision(1) << (allocated * 100.0 / total) << "%)\n";
    std::cout << "Na Sala Virtual:     " << unalloc << " (" 
              << (unalloc * 100.0 / total) << "%)\n";
    std::cout << "--------------------------------------------------------\n";
}

// Imprime a matriz compacta de ocupação: Horários x Dias da Semana.
// Mostra quantas salas físicas de 36 estão ocupadas em cada horário de cada dia.
void Solution::print_occupancy_matrix() const {
    std::cout << "\n====================================================================================\n";
    std::cout << "        OCUPAÇÃO GERAL DAS SALAS FÍSICAS (Salas Ocupadas / Total de Salas)          \n";
    std::cout << "====================================================================================\n";
    std::cout << std::left << std::setw(14) << "Horário" 
              << " | " << std::setw(9) << "Seg (2)" 
              << " | " << std::setw(9) << "Ter (3)" 
              << " | " << std::setw(9) << "Qua (4)" 
              << " | " << std::setw(9) << "Qui (5)" 
              << " | " << std::setw(9) << "Sex (6)" 
              << " | " << std::setw(9) << "Sáb (7)" << " |\n";
    std::cout << std::string(84, '-') << "\n";

    int total_rooms = instance_->num_classrooms();

    for (int s = 1; s <= 16; ++s) {
        std::string time_label = "Slot " + std::to_string(s);
        if (s - 1 < instance_->num_schedules()) {
            const auto& sch = instance_->get_schedules()[s - 1];
            time_label = sch.start_time + "-" + sch.end_time;
        }

        std::cout << std::left << std::setw(14) << time_label << " | ";
        for (int d = 2; d <= 7; ++d) {
            int occupied = 0;
            for (int r = 0; r < total_rooms; ++r) {
                // Conta como ocupada se houver aula alocada ou reserva institucional fixa
                if (grid_[d][s][r] != -1 || instance_->is_room_reserved(r, d, s)) {
                    occupied++;
                }
            }
            std::string cell = std::to_string(occupied) + "/" + std::to_string(total_rooms);
            std::cout << std::setw(9) << cell << " | ";
        }
        std::cout << "\n";
    }
    std::cout << "====================================================================================\n";
}

// Imprime a grade semanal detalhada de uma sala física específica
void Solution::print_classroom_schedule(int room_index) const {
    if (room_index < 0 || room_index >= instance_->num_classrooms()) return;
    const auto& c = instance_->get_classrooms()[room_index];

    std::cout << "\n>>> Grade Semanal da Sala: " << c.description 
              << " (Capacidade=" << c.capacity << ", Andar=" << c.floor 
              << ", Quadro=" << c.board << ") <<<\n";
    std::cout << std::string(75, '-') << "\n";
    std::cout << std::left << std::setw(14) << "Horário" 
              << " | Seg       | Ter       | Qua       | Qui       | Sex       | Sáb       |\n";
    std::cout << std::string(75, '-') << "\n";

    for (int s = 1; s <= 16; ++s) {
        std::string time_label = "Slot " + std::to_string(s);
        if (s - 1 < instance_->num_schedules()) {
            time_label = instance_->get_schedules()[s - 1].start_time;
        }

        std::cout << std::left << std::setw(14) << time_label << " | ";
        for (int d = 2; d <= 7; ++d) {
            if (instance_->is_room_reserved(room_index, d, s)) {
                std::cout << std::setw(9) << "[RESERV]" << " | ";
            } else {
                int m_id = grid_[d][s][room_index];
                if (m_id != -1) {
                    std::string code = instance_->get_meetings()[m_id].subject_code;
                    if (code.size() > 9) code = code.substr(0, 9);
                    std::cout << std::setw(9) << code << " | ";
                } else {
                    std::cout << std::setw(9) << "." << " | ";
                }
            }
        }
        std::cout << "\n";
    }
    std::cout << std::string(75, '-') << "\n";
}

// Exporta a grade completa para formato CSV (compatível com Excel, Numbers e Google Sheets)
bool Solution::export_to_csv(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out.is_open()) return false;

    // Cabeçalho das colunas do CSV
    out << "MeetingID,CodigoDisciplina,NomeDisciplina,Turma,DiaSemana,NomeDia,HorarioID,Inicio,Fim,SalaID,NomeSala,Demanda,Capacidade,SalaVirtual\n";

    for (int m_id = 0; m_id < num_meetings(); ++m_id) {
        const auto& m = instance_->get_meetings()[m_id];
        int r_idx = room_of_meeting_[m_id];
        bool is_virt = (r_idx == VIRTUAL_ROOM_INDEX);

        std::string room_name = is_virt ? "SALA_VIRTUAL" : instance_->get_classrooms()[r_idx].description;
        int room_id = is_virt ? -1 : instance_->get_classrooms()[r_idx].id;
        int capacity = is_virt ? 9999 : instance_->get_classrooms()[r_idx].capacity;

        std::string classes_str = "";
        for (size_t c = 0; c < m.classes.size(); ++c) {
            classes_str += m.classes[c] + (c + 1 < m.classes.size() ? "/" : "");
        }

        for (int s : m.schedules) {
            std::string st = "", et = "";
            if (s >= 1 && s <= instance_->num_schedules()) {
                st = instance_->get_schedules()[s - 1].start_time;
                et = instance_->get_schedules()[s - 1].end_time;
            }

            std::string sub_name = instance_->get_subject_name(m.subject_code);

            out << m_id << ","
                << "\"" << m.subject_code << "\","
                << "\"" << sub_name << "\","
                << "\"" << classes_str << "\","
                << m.day_of_week << ","
                << "\"" << Instance::day_name(m.day_of_week) << "\","
                << s << ","
                << "\"" << st << "\","
                << "\"" << et << "\","
                << room_id << ","
                << "\"" << room_name << "\","
                << m.demand << ","
                << capacity << ","
                << (is_virt ? "\"SIM\"" : "\"NAO\"") << "\n";
        }
    }
    return true;
}

} // namespace pas
