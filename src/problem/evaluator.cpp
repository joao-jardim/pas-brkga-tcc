#include "problem/evaluator.hpp"
#include <iostream>
#include <iomanip>

namespace pas {

// Imprime o relatório detalhado de todas as parcelas de penalidade que compõem o fitness
void CostBreakdown::print() const {
    std::cout << "--------------------------------------------------------\n";
    std::cout << "                 AVALIAÇÃO DA FUNÇÃO OBJETIVO           \n";
    std::cout << "--------------------------------------------------------\n";
    std::cout << "CUSTO TOTAL (FITNESS):   " << std::fixed << std::setprecision(2) << total_cost << "\n";
    std::cout << "--------------------------------------------------------\n";
    std::cout << "  - Aulas Desalocadas:    " << unallocated_count 
              << " (Penalidade: " << unallocated_penalty << ")\n";
    std::cout << "  - Conflitos Duros:      " << hard_violations 
              << " (Penalidade: " << hard_penalty << ")\n";
    std::cout << "  - Alunos Excedentes:    " << capacity_violations 
              << " (Penalidade: " << capacity_penalty << ")\n";
    std::cout << "  - Ociosidade < 60% cap:     " << high_waste_count 
              << " (Penalidade: " << high_waste_penalty << ")\n";
    std::cout << "  - Preferências Não Atendidas: " << preference_violations 
              << " (Penalidade: " << preference_penalty << ")\n";
    std::cout << "--------------------------------------------------------\n";
}

// Construtor: associa à instância e pré-computa quais regras se aplicam a cada aula
Evaluator::Evaluator(const Instance& instance) : instance_(&instance) {
    precompute_meeting_rules();
}

// Pré-computação: filtra previamente quais preferências e restrições dizem respeito a cada aula.
// Isso evita ter que buscar em listas de professores ou turmas a cada avaliação no BRKGA.
void Evaluator::precompute_meeting_rules() {
    int m_count = instance_->num_meetings();
    meeting_preferences_.assign(m_count, {});
    meeting_restrictions_.assign(m_count, {});

    const auto& prefs = instance_->get_preferences();
    const auto& rests = instance_->get_restrictions();
    const auto& meetings = instance_->get_meetings();

    for (int i = 0; i < m_count; ++i) {
        const auto& m = meetings[i];

        // 1. Mapeia preferências aplicáveis a este encontro (por professor ou turma)
        for (const auto& p : prefs) {
            bool applies = false;
            if (p.category == "professor") {
                for (const auto& prof_code : m.professors) {
                    if (prof_code == p.category_code) {
                        applies = true;
                        break;
                    }
                }
            } else if (p.category == "class") {
                if (p.category_code == m.subject_code) {
                    applies = true;
                } else {
                    for (const auto& cls : m.classes) {
                        std::string full_code = m.subject_code + "-" + cls;
                        if (p.category_code == full_code) {
                            applies = true;
                            break;
                        }
                    }
                }
            }

            if (applies) {
                meeting_preferences_[i].push_back(p);
            }
        }

        // 2. Mapeia restrições duras aplicáveis a este encontro (por professor ou turma)
        for (const auto& r : rests) {
            bool applies = false;
            if (r.category == "professor") {
                for (const auto& prof_code : m.professors) {
                    if (prof_code == r.category_code) {
                        applies = true;
                        break;
                    }
                }
            } else if (r.category == "class") {
                if (r.category_code == m.subject_code) {
                    applies = true;
                } else {
                    for (const auto& cls : m.classes) {
                        std::string full_code = m.subject_code + "-" + cls;
                        if (r.category_code == full_code) {
                            applies = true;
                            break;
                        }
                    }
                }
            }

            if (applies) {
                meeting_restrictions_[i].push_back(r);
            }
        }
    }
}

// Verifica se a sala física 'room_index' viola alguma restrição obrigatória da aula 'meeting_id':
// Exemplo: professor com restrição a quadro negro não pode ser alocado em sala com quadro negro.
bool Evaluator::violates_hard_restrictions(int meeting_id, int room_index) const {
    if (room_index == VIRTUAL_ROOM_INDEX) {
        return false; // A Sala Virtual é uma abstração matemática e não viola regras físicas
    }
    if (room_index < 0 || room_index >= instance_->num_classrooms()) {
        return true;
    }

    const auto& c = instance_->get_classrooms()[room_index];
    for (const auto& r : meeting_restrictions_[meeting_id]) {
        // Prédio obrigatório
        if (r.building.has_value() && r.building.value() != c.building_id) {
            return true;
        }
        // Andar obrigatório
        if (r.floor.has_value() && r.floor.value() != c.floor) {
            return true;
        }
        // Projetor obrigatório
        if (r.projector.has_value() && r.projector.value() != c.projector) {
            return true;
        }
        // Tipo de quadro obrigatório ('W' no arquivo representa Whiteboard = Quadro Branco 'B')
        if (r.board.has_value()) {
            char req = r.board.value();
            if (req == 'W') req = 'B';
            if (req != c.board) {
                return true;
            }
        }
    }
    return false; // Nenhuma regra dura foi violada
}

// Versão de alta performance da Função Objetivo:
// Retorna diretamente o valor numérico do custo total (fitness a ser minimizado pelo BRKGA).
double Evaluator::compute_cost(const Solution& solution) const {
    double total = 0.0;
    const auto& meetings = instance_->get_meetings();
    const auto& classrooms = instance_->get_classrooms();
    int m_count = static_cast<int>(meetings.size());

    for (int i = 0; i < m_count; ++i) {
        int r_idx = solution.get_room(i);

        // Parcela 1: Aula na Sala Virtual (desalocada)
        // Recebe a maior penalidade unitária para forçar o BRKGA a colocar na sala física
        if (r_idx == VIRTUAL_ROOM_INDEX) {
            total += weight_unallocated_;
            continue;
        }

        // Parcela 2: Violação de restrição dura física
        if (violates_hard_restrictions(i, r_idx)) {
            total += weight_hard_;
        }

        const auto& m = meetings[i];
        const auto& c = classrooms[r_idx];

        // Parcela 3: Capacidade física da sala excedida (alunos em pé)
        // Penalidade proporcional ao número de alunos sem cadeira
        if (m.demand > c.capacity) {
            total += (m.demand - c.capacity) * weight_capacity_;
        }

        // Parcela 4: Ociosidade proporcional por espaço vazio até completar 60% da capacidade
        double target_min_occupancy = 0.60 * c.capacity;
        if (m.demand > 0 && m.demand < target_min_occupancy) {
            double missing_seats = target_min_occupancy - m.demand;
            total += missing_seats * weight_idle_seat_;
        }

        // Parcela 5: Preferências de professores ou turmas não atendidas
        for (const auto& p : meeting_preferences_[i]) {
            if (p.building.has_value() && p.building.value() != c.building_id) {
                total += weight_preference_;
            }
            if (p.floor.has_value() && p.floor.value() != c.floor) {
                total += weight_preference_;
            }
            if (p.projector.has_value() && p.projector.value() && !c.projector) {
                total += weight_preference_;
            }
            if (p.board.has_value()) {
                char pref_board = p.board.value();
                if (pref_board == 'W') pref_board = 'B';
                if (pref_board != c.board) {
                    total += weight_preference_;
                }
            }
        }
    }

    // Parcela 6: Continuidade e Locação (Apenas Bônus para o BRKGA Inteligente, sem penalidades diretas de troca)
    for (const auto& t : instance_->get_consecutive_transitions()) {
        int ra = solution.get_room(t.meeting_a);
        int rb = solution.get_room(t.meeting_b);
        if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX) continue;

        if (ra == rb) {
            // Mesma sala mantida: bônus máximo
            total -= bonus_same_room_;
        } else {
            int bldg_a = classrooms[ra].building_id;
            int bldg_b = classrooms[rb].building_id;

            if (bldg_a == bldg_b) {
                // Mesmo prédio mantido: bônus de continuidade
                total -= bonus_same_building_;
            } else {
                // Prédios diferentes (ICEB <-> PSA): penalidade balanceada de deslocamento
                if (t.is_student) total += weight_student_displacement_;
                if (t.is_professor) total += weight_professor_displacement_;
            }
        }
    }

    return total;
}

// Custo próprio da aula 'meeting_id' na sala 'room_index' (parcelas 1 a 5 de compute_cost)
double Evaluator::meeting_room_cost(int meeting_id, int room_index) const {
    if (room_index == VIRTUAL_ROOM_INDEX) return weight_unallocated_;

    double cost = 0.0;
    if (violates_hard_restrictions(meeting_id, room_index)) cost += weight_hard_;

    const auto& m = instance_->get_meetings()[meeting_id];
    const auto& c = instance_->get_classrooms()[room_index];
    if (m.demand > c.capacity) cost += (m.demand - c.capacity) * weight_capacity_;

    double target_min_occupancy = 0.60 * c.capacity;
    if (m.demand > 0 && m.demand < target_min_occupancy) {
        cost += (target_min_occupancy - m.demand) * weight_idle_seat_;
    }

    for (const auto& p : meeting_preferences_[meeting_id]) {
        if (p.building.has_value() && p.building.value() != c.building_id) cost += weight_preference_;
        if (p.floor.has_value() && p.floor.value() != c.floor) cost += weight_preference_;
        if (p.projector.has_value() && p.projector.value() && !c.projector) cost += weight_preference_;
        if (p.board.has_value()) {
            char pref_board = p.board.value();
            if (pref_board == 'W') pref_board = 'B';
            if (pref_board != c.board) cost += weight_preference_;
        }
    }
    return cost;
}

// Valor de uma transição consecutiva (parcela 6 de compute_cost)
double Evaluator::transition_cost(const ConsecutiveTransition& t, int ra, int rb) const {
    if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX) return 0.0;
    if (ra == rb) return -bonus_same_room_;
    const auto& classrooms = instance_->get_classrooms();
    if (classrooms[ra].building_id == classrooms[rb].building_id) return -bonus_same_building_;
    double cost = 0.0;
    if (t.is_student) cost += weight_student_displacement_;
    if (t.is_professor) cost += weight_professor_displacement_;
    return cost;
}

// Custo de cada gene: decomposição exata do fitness por aula (ver evaluator.hpp)
void Evaluator::compute_gene_cost(const Solution& solution, std::vector<float>& gene_cost) const {
    const auto& meetings = instance_->get_meetings();
    const auto& classrooms = instance_->get_classrooms();
    int m_count = static_cast<int>(meetings.size());
    gene_cost.assign(m_count, 0.0f);

    for (int i = 0; i < m_count; ++i) {
        int r_idx = solution.get_room(i);
        if (r_idx == VIRTUAL_ROOM_INDEX) {
            gene_cost[i] = static_cast<float>(weight_unallocated_);
            continue;
        }

        double cost = 0.0;
        if (violates_hard_restrictions(i, r_idx)) cost += weight_hard_;

        const auto& m = meetings[i];
        const auto& c = classrooms[r_idx];
        if (m.demand > c.capacity) cost += (m.demand - c.capacity) * weight_capacity_;

        double target_min_occupancy = 0.60 * c.capacity;
        if (m.demand > 0 && m.demand < target_min_occupancy) {
            cost += (target_min_occupancy - m.demand) * weight_idle_seat_;
        }

        for (const auto& p : meeting_preferences_[i]) {
            if (p.building.has_value() && p.building.value() != c.building_id) cost += weight_preference_;
            if (p.floor.has_value() && p.floor.value() != c.floor) cost += weight_preference_;
            if (p.projector.has_value() && p.projector.value() && !c.projector) cost += weight_preference_;
            if (p.board.has_value()) {
                char pref_board = p.board.value();
                if (pref_board == 'W') pref_board = 'B';
                if (pref_board != c.board) cost += weight_preference_;
            }
        }
        gene_cost[i] = static_cast<float>(cost);
    }

    // Transições consecutivas: o valor do par é dividido igualmente entre as duas aulas
    for (const auto& t : instance_->get_consecutive_transitions()) {
        int ra = solution.get_room(t.meeting_a);
        int rb = solution.get_room(t.meeting_b);
        if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX) continue;

        double pair_cost = 0.0;
        if (ra == rb) {
            pair_cost = -bonus_same_room_;
        } else if (classrooms[ra].building_id == classrooms[rb].building_id) {
            pair_cost = -bonus_same_building_;
        } else {
            if (t.is_student) pair_cost += weight_student_displacement_;
            if (t.is_professor) pair_cost += weight_professor_displacement_;
        }
        gene_cost[t.meeting_a] += static_cast<float>(pair_cost / 2.0);
        gene_cost[t.meeting_b] += static_cast<float>(pair_cost / 2.0);
    }
}

// Versão diagnóstica da Função Objetivo:
// Calcula e detalha separadamente cada penalidade para exibição em tabelas e relatórios.
CostBreakdown Evaluator::evaluate(const Solution& solution) const {
    CostBreakdown b;
    const auto& meetings = instance_->get_meetings();
    const auto& classrooms = instance_->get_classrooms();
    int m_count = static_cast<int>(meetings.size());

    for (int i = 0; i < m_count; ++i) {
        int r_idx = solution.get_room(i);

        if (r_idx == VIRTUAL_ROOM_INDEX) {
            b.unallocated_count++;
            b.unallocated_penalty += weight_unallocated_;
            continue;
        }

        if (violates_hard_restrictions(i, r_idx)) {
            b.hard_violations++;
            b.hard_penalty += weight_hard_;
        }

        const auto& m = meetings[i];
        const auto& c = classrooms[r_idx];

        if (m.demand > c.capacity) {
            int extra = m.demand - c.capacity;
            b.capacity_violations += extra;
            b.capacity_penalty += extra * weight_capacity_;
        }

        double target_min_occupancy = 0.60 * c.capacity;
        if (m.demand > 0 && m.demand < target_min_occupancy) {
            double missing_seats = target_min_occupancy - m.demand;
            b.high_waste_count++;
            b.high_waste_penalty += missing_seats * weight_idle_seat_;
        }

        for (const auto& p : meeting_preferences_[i]) {
            bool viol = false;
            if (p.building.has_value() && p.building.value() != c.building_id) viol = true;
            if (p.floor.has_value() && p.floor.value() != c.floor) viol = true;
            if (p.projector.has_value() && p.projector.value() && !c.projector) viol = true;
            if (p.board.has_value()) {
                char pb = p.board.value();
                if (pb == 'W') pb = 'B';
                if (pb != c.board) viol = true;
            }

            if (viol) {
                b.preference_violations++;
                b.preference_penalty += weight_preference_;
            }
        }
    }

    for (const auto& t : instance_->get_consecutive_transitions()) {
        int ra = solution.get_room(t.meeting_a);
        int rb = solution.get_room(t.meeting_b);
        if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX) continue;

        if (ra == rb) {
            b.same_room_count++;
            b.displacement_penalty -= bonus_same_room_; // Bônus reduz o custo total
        } else {
            int bldg_a = classrooms[ra].building_id;
            int bldg_b = classrooms[rb].building_id;

            if (bldg_a == bldg_b) {
                b.same_building_count++;
                b.displacement_penalty -= bonus_same_building_; // Bônus reduz o custo total
            } else {
                if (t.is_student) {
                    b.student_displacement_count++;
                    b.displacement_penalty += weight_student_displacement_;
                }
                if (t.is_professor) {
                    b.professor_displacement_count++;
                    b.displacement_penalty += weight_professor_displacement_;
                }
            }
        }
    }

    b.total_cost = b.unallocated_penalty + b.hard_penalty + 
                   b.capacity_penalty + b.high_waste_penalty + 
                   b.preference_penalty + b.displacement_penalty;
    return b;
}




// Avalia a qualidade de cada gene [0.0 a 1.0] para o Crossover Inteligente Adaptativo
void Evaluator::compute_gene_quality(const Solution& solution, std::vector<float>& quality) const {
    int m_count = instance_->num_meetings();
    quality.assign(m_count, 0.65f); // Base neutra para aulas fisicamente alocadas
    const auto& meetings = instance_->get_meetings();
    const auto& classrooms = instance_->get_classrooms();

    for (int i = 0; i < m_count; ++i) {
        int r_idx = solution.get_room(i);
        if (r_idx == VIRTUAL_ROOM_INDEX) {
            quality[i] = 0.05f; // Sala virtual: gene falho severo
            continue;
        }

        if (violates_hard_restrictions(i, r_idx)) {
            quality[i] = 0.0f; // Regra dura: gene inadmissível
            continue;
        }

        const auto& m = meetings[i];
        const auto& c = classrooms[r_idx];

        if (m.demand > c.capacity) {
            quality[i] -= 0.35f;
        } else {
            quality[i] += 0.10f; // Encaixe de capacidade adequado
        }

        double target_min_occupancy = 0.60 * c.capacity;
        if (m.demand > 0 && m.demand < target_min_occupancy) {
            float missing_ratio = static_cast<float>((target_min_occupancy - m.demand) / target_min_occupancy);
            quality[i] -= 0.15f * missing_ratio;
        }

        for (const auto& p : meeting_preferences_[i]) {
            if (p.building.has_value() && p.building.value() != c.building_id) quality[i] -= 0.05f;
            if (p.floor.has_value() && p.floor.value() != c.floor) quality[i] -= 0.03f;
            if (p.projector.has_value() && p.projector.value() && !c.projector) quality[i] -= 0.03f;
        }
    }

    // Bônus do BRKGA Inteligente na qualidade do gene (sem penalidades negativas de troca)
    for (const auto& t : instance_->get_consecutive_transitions()) {
        int ra = solution.get_room(t.meeting_a);
        int rb = solution.get_room(t.meeting_b);
        if (ra == VIRTUAL_ROOM_INDEX || rb == VIRTUAL_ROOM_INDEX) continue;

        if (ra == rb) {
            // Mesma sala: grande bônus na nota do gene
            quality[t.meeting_a] = std::min(1.0f, quality[t.meeting_a] + 0.25f);
            quality[t.meeting_b] = std::min(1.0f, quality[t.meeting_b] + 0.25f);
        } else if (classrooms[ra].building_id == classrooms[rb].building_id) {
            // Mesmo prédio: bônus de continuidade
            quality[t.meeting_a] = std::min(1.0f, quality[t.meeting_a] + 0.12f);
            quality[t.meeting_b] = std::min(1.0f, quality[t.meeting_b] + 0.12f);
        } else {
            // Prédios diferentes: penalidade seletiva para forçar o BRKGA a recombinar e reparar
            if (t.is_student) {
                quality[t.meeting_a] = std::max(0.0f, quality[t.meeting_a] - 0.20f);
                quality[t.meeting_b] = std::max(0.0f, quality[t.meeting_b] - 0.20f);
            }
        }
    }

    for (int i = 0; i < m_count; ++i) {
        if (quality[i] < 0.0f) quality[i] = 0.0f;
        if (quality[i] > 1.0f) quality[i] = 1.0f;
    }
}

} // namespace pas
