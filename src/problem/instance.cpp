// O arquivo abre uma instancia e organiza em estrutura de dados, criando funções de consulta
// E de verificação rápida. Faz analise e resumo dos dados.

#include "problem/instance.hpp"
#include "nlohmann/json.hpp"

#include <fstream>
#include <iostream>
#include <iomanip>

namespace pas {

// Alias para a biblioteca JSON moderna nlohmann
using json = nlohmann::json;

bool Instance::load_from_json(const std::string& filepath) {
    filepath_ = filepath;
    std::ifstream file(filepath);
    
    // Verifica se o arquivo físico existe e pode ser lido
    if (!file.is_open()) {
        std::cerr << "[Erro] Não foi possível abrir o arquivo de instância: " << filepath << "\n";
        return false;
    }

    // Faz o parse do texto para a estrutura de dados JSON em memória
    // Transforma todo o JSON em devidas Estruturas de Dados.
    json j;
    try {
        file >> j;
    } catch (const json::parse_error& e) {
        std::cerr << "[Erro] Falha ao realizar o parse do JSON (" << filepath << "): " << e.what() << "\n";
        return false;
    }

    // -------------------------------------------------------------
    // 1. Carregamento dos Blocos de Horários (schedules)
    // Cada schedule representa um intervalo de aula (ex: 07:30 - 08:20)
    // -------------------------------------------------------------
    schedules_.clear();
    if (j.contains("schedules") && j["schedules"].is_array()) {
        int idx = 0;
        for (const auto& item : j["schedules"]) {
            Schedule s;
                           // tem id? se nao, valor fallback 0. 
            s.id = item.value("ID", 0);           // ID original no arquivo (1 a 16)
            s.index = idx++;                      // Índice contíguo interno (0 a 15)
            s.start_time = item.value("startTime", "");
            s.end_time = item.value("endTime", "");
            schedules_.push_back(s);
        }
    }

    // -------------------------------------------------------------
    // 2. Carregamento dos Prédios (buildings)
    // Prédios onde as salas estão instaladas (ex: 1: ICEB, 2: PSA)
    // -------------------------------------------------------------
    buildings_.clear();
    if (j.contains("buildings") && j["buildings"].is_array()) {
        for (const auto& item : j["buildings"]) {
            Building b;
            b.id = item.value("ID", 0);
            b.name = item.value("name", "");
            buildings_.push_back(b);
        }
    }

    // -------------------------------------------------------------
    // 3. Carregamento das Salas Físicas (classrooms)
    // Atributos físicos de cada sala usados para checar capacidade e preferências
    // -------------------------------------------------------------
    classrooms_.clear();
    classroom_id_to_idx_.clear();
    if (j.contains("classrooms") && j["classrooms"].is_array()) {
        int idx = 0;
        for (const auto& item : j["classrooms"]) {
            Classroom c;
            c.id = item.value("ID", 0);                   // ID original no JSON (ex: 1 a 36)
            c.index = idx;                                // Índice contíguo interno (0 a C-1)
            c.is_lab = item.value("isLab", false);        // Se é laboratório prático
            c.capacity = item.value("capacity", 0);       // Lotação máxima permitida
            c.building_id = item.value("buildingID", 0);  // Prédio em que se localiza
            c.description = item.value("description", "");// Nome textual, ex: "ICEB-SL001"
            c.floor = item.value("floor", 0);             // Andar (0 = térreo, 1 = 1º andar)
            
            // Quadro: 'B' (Quadro Branco/Pincel) ou 'N' (Quadro Negro/Giz)
            std::string board_str = item.value("board", "");
            c.board = board_str.empty() ? '?' : board_str[0];
            c.projector = item.value("projector", false); // Possui projetor multimídia

            // Mapeamento rápido do ID da sala para seu índice contíguo
            classroom_id_to_idx_[c.id] = idx;
            classrooms_.push_back(c);
            idx++;
        }
    }

    // -------------------------------------------------------------
    // 4. Carregamento dos Professores (professors)
    // Lista de docentes para checagem de preferências de alocação
    // -------------------------------------------------------------
    professors_.clear();
    professor_code_to_idx_.clear();
    if (j.contains("professors") && j["professors"].is_array()) {
        int idx = 0;
        for (const auto& item : j["professors"]) {
            Professor p;
            p.code = item.value("code", "");              // Código institucional (ex: "2.119.263")
            p.name = item.value("name", "");
            professor_code_to_idx_[p.code] = idx++;
            professors_.push_back(p);
        }
    }

    // -------------------------------------------------------------
    // 5. Carregamento das Disciplinas (subjects)
    // Disciplinas curriculares ofertadas no período
    // -------------------------------------------------------------
    subjects_.clear();
    subject_code_to_idx_.clear();
    if (j.contains("subjects") && j["subjects"].is_array()) {
        int idx = 0;
        for (const auto& item : j["subjects"]) {
            Subject s;
            s.code = item.value("code", "");              // Código da disciplina (ex: "BCC101")
            s.name = item.value("name", "");
            subject_code_to_idx_[s.code] = idx++;
            subjects_.push_back(s);
        }
    }

    // -------------------------------------------------------------
    // 6. Carregamento dos Encontros / Aulas (meetings)
    // É a unidade fundamental que o BRKGA deve alocar em uma sala
    // -------------------------------------------------------------
    meetings_.clear();
    if (j.contains("meetings") && j["meetings"].is_array()) {
        int idx = 0;
        for (const auto& item : j["meetings"]) {
            Meeting m;
            m.id = idx++;                                         // ID único sequencial (0 a M-1)
            m.is_practical = item.value("isPractical", false);    // Demanda laboratório?
            m.subject_code = item.value("subjectCode", "");       // Disciplina que ministra
            m.demand = item.value("demand", 0);                   // Quantidade esperada de alunos
            m.vacancies = item.value("vacancies", 0);             // Vagas abertas na matrícula
            m.day_of_week = item.value("dayOfWeek", 0);           // Dia fixo (2=Seg, ..., 7=Sáb)

            // Lista de professores responsáveis pelo encontro
            if (item.contains("professors") && item["professors"].is_array()) {
                for (const auto& prof : item["professors"]) {
                    if (prof.is_string()) {
                        m.professors.push_back(prof.get<std::string>());
                    } else if (prof.is_number()) {
                        m.professors.push_back(std::to_string(prof.get<long long>()));
                    }
                }
            }

            // Lista de turmas atendidas por este encontro (ex: ["1"], ["11"])
            if (item.contains("classes") && item["classes"].is_array()) {
                for (const auto& cls : item["classes"]) {
                    if (cls.is_string()) {
                        m.classes.push_back(cls.get<std::string>());
                    } else if (cls.is_number()) {
                        m.classes.push_back(std::to_string(cls.get<long long>()));
                    }
                }
            }

            // Blocos de horário ocupados pelo encontro naquele dia (ex: [13, 14])
            if (item.contains("schedules") && item["schedules"].is_array()) {
                for (const auto& sch : item["schedules"]) {
                    if (sch.is_number_integer()) {
                        m.schedules.push_back(sch.get<int>());
                    }
                }
            }

            meetings_.push_back(m);
        }
    }

    // -------------------------------------------------------------
    // 7. Carregamento de Preferências (preferences - restrições fracas)
    // Desejos não obrigatórios: se violados, geram penalidade suave
    // -------------------------------------------------------------
    preferences_.clear();
    if (j.contains("preferences") && j["preferences"].is_array()) {
        for (const auto& item : j["preferences"]) {
            Preference p;
            p.category = item.value("category", "");          // "professor" ou "class"
            p.category_code = item.value("categoryCode", "");  // Código do alvo

            // Atributos opcionais (campos nulos indicam ausência de preferência)
            if (item.contains("building") && !item["building"].is_null()) {
                p.building = item["building"].get<int>();
            }
            if (item.contains("floor") && !item["floor"].is_null()) {
                p.floor = item["floor"].get<int>();
            }
            if (item.contains("board") && !item["board"].is_null()) {
                std::string b_str = item["board"].get<std::string>();
                if (!b_str.empty()) p.board = b_str[0];
            }
            if (item.contains("projector") && !item["projector"].is_null()) {
                p.projector = item["projector"].get<bool>();
            }
            preferences_.push_back(p);
        }
    }

    // -------------------------------------------------------------
    // 8. Carregamento de Restrições Duras (restrictions - fortes)
    // Regras obrigatórias: uma solução física que viole torna-se inválida
    // -------------------------------------------------------------
    restrictions_.clear();
    if (j.contains("restrictions") && j["restrictions"].is_array()) {
        for (const auto& item : j["restrictions"]) {
            Restriction r;
            r.category = item.value("category", "");
            r.category_code = item.value("categoryCode", "");

            if (item.contains("building") && !item["building"].is_null()) {
                r.building = item["building"].get<int>();
            }
            if (item.contains("floor") && !item["floor"].is_null()) {
                r.floor = item["floor"].get<int>();
            }
            if (item.contains("board") && !item["board"].is_null()) {
                std::string b_str = item["board"].get<std::string>();
                if (!b_str.empty()) r.board = b_str[0];
            }
            if (item.contains("projector") && !item["projector"].is_null()) {
                r.projector = item["projector"].get<bool>();
            }
            restrictions_.push_back(r);
        }
    }

    // -------------------------------------------------------------
    // 9. Carregamento de Reservas Institucionais (reservations)
    // Horários em que salas foram pré-bloqueadas pela instituição
    // -------------------------------------------------------------
    reservations_.clear();
    if (j.contains("reservations") && j["reservations"].is_array()) {
        for (const auto& item : j["reservations"]) {
            Reservation res;
            res.classroom_id = item.value("classroomID", 0);
            res.day_of_week = item.value("dayOfWeek", 0);
            res.schedule_id = item.value("scheduleID", 0);
            reservations_.push_back(res);
        }
    }

    // Pré-computa matrizes booleanas para checagens ultra rápidas em O(1)
    build_fast_lookup_indices();

    // Carrega a matriz curricular e pré-computa transições consecutivas (alunos e professores)
    std::string curr_path = "Instancias/curriculum.json";
    std::ifstream test_f(curr_path);
    if (!test_f.good()) {
        size_t last_slash = filepath.find_last_of("/\\");
        if (last_slash != std::string::npos) {
            curr_path = filepath.substr(0, last_slash) + "/curriculum.json";
        }
    }
    load_curriculum(curr_path);
    compute_consecutive_transitions();
    return true;
}

// Matriz pra saber quais salas sao reservadas.
void Instance::build_fast_lookup_indices() {
    // Matriz 3D booleana: [sala_index][dia (0..7)][horario (0..16)]
    // Permite que qualquer verificação de "a sala X está reservada no dia D e horário H?"
    // seja respondida em 1 único acesso à memória (O(1)), sem laços ou buscas.
    int n_rooms = num_classrooms();
    reservations_matrix_.assign(n_rooms, std::vector<std::vector<bool>>(8, std::vector<bool>(17, false)));

    for (const auto& res : reservations_) {
        int r_idx = classroom_id_to_index(res.classroom_id);
        if (r_idx >= 0 && r_idx < n_rooms &&
            res.day_of_week >= 1 && res.day_of_week <= 7 &&
            res.schedule_id >= 1 && res.schedule_id <= 16) {
            reservations_matrix_[r_idx][res.day_of_week][res.schedule_id] = true;
        }
    }
}

//retorna o indice da sala
int Instance::classroom_id_to_index(int id) const {
    auto it = classroom_id_to_idx_.find(id);
    if (it != classroom_id_to_idx_.end()) {
        return it->second;
    }
    return -1;
}

//retorna a sala com todos os seus atributos
const Classroom* Instance::get_classroom_by_id(int id) const {
    int idx = classroom_id_to_index(id);
    if (idx >= 0 && idx < static_cast<int>(classrooms_.size())) {
        return &classrooms_[idx];
    }
    return nullptr;
}



std::string Instance::get_subject_name(const std::string& code) const {
    auto it = subject_code_to_idx_.find(code);
    if (it != subject_code_to_idx_.end() && it->second >= 0 && it->second < static_cast<int>(subjects_.size())) {
        return subjects_[it->second].name;
    }
    return code;
}

bool Instance::is_room_reserved(int room_index, int day_of_week, int schedule_id) const {
    if (room_index < 0 || room_index >= static_cast<int>(reservations_matrix_.size())) {
        return false;
    }
    if (day_of_week < 0 || day_of_week >= 8 || schedule_id < 0 || schedule_id >= 17) {
        return false;
    }
    return reservations_matrix_[room_index][day_of_week][schedule_id];
}

std::string Instance::day_name(int day_of_week) {
    switch (day_of_week) {
        case 1: return "Domingo";
        case 2: return "Segunda-feira";
        case 3: return "Terça-feira";
        case 4: return "Quarta-feira";
        case 5: return "Quinta-feira";
        case 6: return "Sexta-feira";
        case 7: return "Sábado";
        default: return "Dia Desconhecido";
    }
}

void Instance::print_summary() const {
    std::cout << "========================================================\n";
    std::cout << "                 RESUMO DA INSTÂNCIA                   \n";
    std::cout << "========================================================\n";
    std::cout << "Arquivo:       " << filepath_ << "\n";
    std::cout << "Blocos Horário:" << schedules_.size() << " blocos\n";
    std::cout << "Prédios:       " << buildings_.size() << " prédios\n";
    std::cout << "Salas Físicas: " << classrooms_.size() << " salas\n";
    std::cout << "Professores:   " << professors_.size() << " docentes\n";
    std::cout << "Disciplinas:   " << subjects_.size() << " disciplinas\n";
    std::cout << "Encontros:     " << meetings_.size() << " aulas para alocar\n";
    std::cout << "Preferências:  " << preferences_.size() << " registradas\n";
    std::cout << "Restrições:    " << restrictions_.size() << " regras duras\n";
    std::cout << "Reservas fixas:" << reservations_.size() << " bloqueios de sala\n";
    std::cout << "--------------------------------------------------------\n";
    
    // Contagem da distribuição de aulas por dia da semana
    std::vector<int> meetings_per_day(8, 0);
    for (const auto& m : meetings_) {
        if (m.day_of_week >= 1 && m.day_of_week <= 7) {
            meetings_per_day[m.day_of_week]++;
        }
    }
    std::cout << "Distribuição de encontros por dia da semana:\n";
    for (int d = 2; d <= 7; ++d) {
        std::cout << "  - " << std::left << std::setw(15) << day_name(d) 
                  << ": " << meetings_per_day[d] << " encontros\n";
    }
    std::cout << "========================================================\n";
}




// Carrega o currículo com curso e período de cada disciplina
void Instance::load_curriculum(const std::string& filepath) {
    curriculum_map_.clear();
    std::ifstream file(filepath);
    if (!file.is_open()) return;

    try {
        nlohmann::json j;
        file >> j;
        for (auto it = j.begin(); it != j.end(); ++it) {
            std::string code = it.key();
            for (const auto& item : it.value()) {
                CoursePeriodInfo cpi;
                cpi.course = item.value("course", "");
                cpi.period = item.value("period", 0);
                curriculum_map_[code].push_back(cpi);
            }
        }
    } catch (...) {}
}

// Pré-computa pares de aulas consecutivas no mesmo dia para mesma turma ou mesmo professor
void Instance::compute_consecutive_transitions() {
    consecutive_transitions_.clear();
    int m_count = static_cast<int>(meetings_.size());
    if (m_count == 0) return;

    std::vector<std::vector<int>> by_day(8);
    for (int i = 0; i < m_count; ++i) {
        int d = meetings_[i].day_of_week;
        if (d >= 1 && d <= 7 && !meetings_[i].schedules.empty()) {
            by_day[d].push_back(i);
        }
    }

    for (int d = 1; d <= 7; ++d) {
        const auto& day_list = by_day[d];
        int count = static_cast<int>(day_list.size());

        for (int i = 0; i < count; ++i) {
            int ma_idx = day_list[i];
            const auto& ma = meetings_[ma_idx];
            if (ma.schedules.empty()) continue;

            int max_a = *std::max_element(ma.schedules.begin(), ma.schedules.end());

            std::vector<std::pair<std::string, int>> cohorts_a;
            auto it_curr_a = curriculum_map_.find(ma.subject_code);
            if (it_curr_a != curriculum_map_.end()) {
                for (const auto& cpi : it_curr_a->second) {
                    if (cpi.period > 0) cohorts_a.emplace_back(cpi.course, cpi.period);
                }
            }

            for (int j = 0; j < count; ++j) {
                if (i == j) continue;
                int mb_idx = day_list[j];
                const auto& mb = meetings_[mb_idx];
                if (mb.schedules.empty()) continue;

                int min_b = *std::min_element(mb.schedules.begin(), mb.schedules.end());

                if (min_b == max_a + 1) {
                    bool is_student = false;
                    bool is_prof = false;

                    // Alunos em comum (mesmo curso e período)
                    if (!cohorts_a.empty()) {
                        auto it_curr_b = curriculum_map_.find(mb.subject_code);
                        if (it_curr_b != curriculum_map_.end()) {
                            for (const auto& cpi_b : it_curr_b->second) {
                                if (cpi_b.period > 0) {
                                    for (const auto& ca : cohorts_a) {
                                        if (ca.first == cpi_b.course && ca.second == cpi_b.period) {
                                            is_student = true;
                                            break;
                                        }
                                    }
                                }
                                if (is_student) break;
                            }
                        }
                    }

                    // Professor em comum
                    for (const auto& pa : ma.professors) {
                        for (const auto& pb : mb.professors) {
                            if (!pa.empty() && pa == pb) {
                                is_prof = true;
                                break;
                            }
                        }
                        if (is_prof) break;
                    }

                    if (is_student || is_prof) {
                        ConsecutiveTransition t;
                        t.meeting_a = ma_idx;
                        t.meeting_b = mb_idx;
                        t.is_student = is_student;
                        t.is_professor = is_prof;
                        consecutive_transitions_.push_back(t);
                    }
                }
            }
        }
    }
}

} // namespace pas
