#include "decoder/pas_decoder.hpp"
#include <algorithm>

namespace pas {

// Construtor: armazena ponteiros e pré-filtra preferências aplicáveis para cada encontro
PASDecoder::PASDecoder(const Instance& instance, const Evaluator& evaluator)
    : instance_(&instance), evaluator_(&evaluator) {
    
    int m_count = instance_->num_meetings();
    meeting_preferences_.assign(m_count, {});

    const auto& prefs = instance_->get_preferences();
    const auto& meetings = instance_->get_meetings();

    for (int i = 0; i < m_count; ++i) {
        const auto& m = meetings[i];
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
    }
}

// Avalia o custo marginal (impacto na qualidade) de colocar o encontro 'm_id' na sala 'r_idx'.
// É usada pela heurística construtiva para escolher a melhor sala disponível para aquela aula.
double PASDecoder::evaluate_marginal_cost(int m_id, int r_idx, const Solution& solution) const {
    const auto& m = instance_->get_meetings()[m_id];
    const auto& c = instance_->get_classrooms()[r_idx];
    double cost = 0.0;

    // 1. Heurística de Melhor Encaixe de Capacidade (Best-Fit):
    if (m.demand > c.capacity) {
        // Se a sala for menor que a turma, gera custo proporcional ao excesso de alunos
        cost += (m.demand - c.capacity) * 20.0;
    } else {
        // Ociosidade proporcional por espaço vazio até completar 60% da capacidade
        double target_min_occupancy = 0.60 * c.capacity;
        if (m.demand > 0 && m.demand < target_min_occupancy) {
            cost += (target_min_occupancy - m.demand) * 1.0;
        }
        // Desempate fino: prefere a menor sala viável que comporte a turma sem desperdiçar espaço
        cost += (c.capacity - m.demand) * 0.001;
    }

    // 2. Continuidade e Locação (Bônus de proximidade e penalidade balanceada de deslocamento):
    for (const auto& t : instance_->get_consecutive_transitions()) {
        int other_m = -1;
        if (t.meeting_a == m_id) other_m = t.meeting_b;
        else if (t.meeting_b == m_id) other_m = t.meeting_a;

        if (other_m != -1) {
            int other_r = solution.get_room(other_m);
            if (other_r != VIRTUAL_ROOM_INDEX) {
                if (other_r == r_idx) {
                    cost -= 60.0; // Bônus de mesma sala mantida!
                } else {
                    const auto& other_c = instance_->get_classrooms()[other_r];
                    if (other_c.building_id == c.building_id) {
                        cost -= 25.0; // Bônus de continuidade no mesmo prédio!
                    } else {
                        cost += (t.is_student ? 50.0 : 20.0); // Penalidade por troca de campus ICEB <-> PSA
                    }
                }
            }
        }
    }

    // 3. Respeito às preferências do professor ou turma:
    for (const auto& p : meeting_preferences_[m_id]) {
        if (p.building.has_value() && p.building.value() != c.building_id) cost += 10.0;
        if (p.floor.has_value() && p.floor.value() != c.floor) cost += 10.0;
        if (p.projector.has_value() && p.projector.value() && !c.projector) cost += 10.0;
        if (p.board.has_value()) {
            char pb = p.board.value();
            if (pb == 'W') pb = 'B';
            if (pb != c.board) cost += 10.0;
        }
    }

    return cost;
}

// DECODIFICAÇÃO DO BRKGA:
// Transforma o vetor de chaves aleatórias [0, 1)^M em uma solução física completa do PAS.
// Complexidade: O(M * log M + M * C), executando em menos de 1 milissegundo.
double PASDecoder::decode(const Chromosome& chromosome, Solution& solution) const {
    // 1. Zera a solução: todas as aulas começam desalocadas
    solution.reset();
    int num_m = instance_->num_meetings();

    // 2. ORDENAÇÃO POR CHAVES:
    // Cada encontro 'i' possui uma chave aleatória 'chromosome[i]'.
    // Encontros com chaves maiores ganham prioridade mais alta para escolher sala primeiro.
    std::vector<std::pair<double, int>> ranked_meetings(num_m);
    for (int i = 0; i < num_m; ++i) {
        ranked_meetings[i] = {chromosome[i], i};
    }

    // Ordena decrescente: chave maior vem primeiro
    std::sort(ranked_meetings.begin(), ranked_meetings.end(),
              [](const std::pair<double, int>& a, const std::pair<double, int>& b) {
                  return a.first > b.first;
              });

    // 3. CONSTRUÇÃO GULOSA (BEST-FIT):
    // Percorre as aulas na ordem de prioridade definida pelas chaves
    int num_rooms = instance_->num_classrooms();

    for (int i = 0; i < num_m; ++i) {
        int m_id = ranked_meetings[i].second;

        int best_room = VIRTUAL_ROOM_INDEX;
        double best_marginal_cost = 1e9;

        // Varre todas as salas físicas do ICEB buscando a melhor opção
        for (int r = 0; r < num_rooms; ++r) {
            // Verifica se a sala está livre naquele horário e não viola regras duras
            if (solution.is_room_available(m_id, r) && !evaluator_->violates_hard_restrictions(m_id, r)) {
                double marginal = evaluate_marginal_cost(m_id, r, solution);
                // Guarda a sala que apresentar o menor custo marginal (melhor encaixe)
                if (marginal < best_marginal_cost) {
                    best_marginal_cost = marginal;
                    best_room = r;
                }
            }
        }

        // Aloca na melhor sala física encontrada;
        // Se nenhuma sala física estava livre/compatível, best_room permanece VIRTUAL_ROOM_INDEX (-1)
        solution.assign(m_id, best_room);
    }

    // 4. Retorna a nota de qualidade (fitness) calculada pelo Avaliador
    return evaluator_->compute_cost(solution);
}

// Sobrecarga rápida: cria uma solução temporária interna e retorna apenas o fitness
double PASDecoder::decode(const Chromosome& chromosome) const {
    Solution temp_sol(*instance_);
    return decode(chromosome, temp_sol);
}




double PASDecoder::decode(const Chromosome& chromosome, Solution& solution, std::vector<float>& gene_quality) const {
    double cost = decode(chromosome, solution);
    evaluator_->compute_gene_quality(solution, gene_quality);
    return cost;
}

double PASDecoder::decode(const Chromosome& chromosome, std::vector<float>& gene_quality) const {
    Solution temp_sol(*instance_);
    double cost = decode(chromosome, temp_sol);
    evaluator_->compute_gene_quality(temp_sol, gene_quality);
    return cost;
}

double PASDecoder::decode_gene_cost(const Chromosome& chromosome, std::vector<float>& gene_cost) const {
    Solution temp_sol(*instance_);
    double cost = decode(chromosome, temp_sol);
    evaluator_->compute_gene_cost(temp_sol, gene_cost);
    return cost;
}

// Construtor guloso puro Best-Fit: percorre as aulas na ordem original (0 a M-1)
// e aloca cada uma na melhor sala física disponível minimizando o custo marginal.
Solution PASDecoder::generate_best_fit_baseline() const {
    Solution sol(*instance_);
    int num_m = instance_->num_meetings();
    int num_rooms = instance_->num_classrooms();

    for (int m_id = 0; m_id < num_m; ++m_id) {
        int best_room = VIRTUAL_ROOM_INDEX;
        double best_marginal_cost = 1e9;

        for (int r = 0; r < num_rooms; ++r) {
            if (sol.is_room_available(m_id, r) && !evaluator_->violates_hard_restrictions(m_id, r)) {
                double marginal = evaluate_marginal_cost(m_id, r, sol);
                if (marginal < best_marginal_cost) {
                    best_marginal_cost = marginal;
                    best_room = r;
                }
            }
        }
        sol.assign(m_id, best_room);
    }
    return sol;
}

} // namespace pas
