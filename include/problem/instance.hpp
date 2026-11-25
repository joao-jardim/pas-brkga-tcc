#ifndef PAS_PROBLEM_INSTANCE_HPP
#define PAS_PROBLEM_INSTANCE_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include <optional>
#include <iostream>

namespace pas {

// Constante para representar a Sala Virtual (dummy room / desalocação)
inline constexpr int VIRTUAL_ROOM_INDEX = -1;

// Estrutura para os blocos de horários (schedules)
struct Schedule {
    int id;                 // ID original no JSON (1 a 16)
    int index;              // Índice contíguo (0 a 15)
    std::string start_time; // ex: "07:30"
    std::string end_time;   // ex: "08:20"
};

// Prédio (building)
struct Building {
    int id;                 // ID original no JSON
    std::string name;       // "ICEB", "PSA", etc.
};

// Sala de aula (classroom)
struct Classroom {
    int id;                 // ID original no JSON
    int index;              // Índice contíguo (0 a C-1)
    bool is_lab;            // Se é laboratório
    int capacity;           // Capacidade física de alunos
    int building_id;        // ID do prédio
    std::string description;// Nome da sala, ex: "ICEB-SL001"
    int floor;              // Andar (0, 1)
    char board;             // Tipo de quadro: 'B' (Branco), 'N' (Negro), 'W', etc.
    bool projector;         // Disponibilidade de projetor
};

// Professor
struct Professor {
    std::string code;       // Código identificador único (ex: "2.119.263")
    std::string name;       // Nome completo
};

// Disciplina (subject)
struct Subject {
    std::string code;       // Código da disciplina (ex: "BCC101")
    std::string name;       // Nome da disciplina
};


// Informações de curso e período de uma disciplina (lido do curriculum.json)
struct CoursePeriodInfo {
    std::string course;     // Ex: "COM", "BIA", "EST", etc.
    int period = 0;         // Período curricular ideal (1 a 9, ou 0 para optativas)
};

// Transição de aulas consecutivas no mesmo dia para mesma turma ou professor
struct ConsecutiveTransition {
    int meeting_a = -1;     // Reunião que termina
    int meeting_b = -1;     // Reunião que começa logo em seguida
    bool is_student = false;// Verdadeiro se compartilhada pela mesma turma/curso/período
    bool is_professor = false;// Verdadeiro se compartilhada pelo mesmo professor
};

// Encontro / Aula (meeting) a ser alocada
struct Meeting {
    int id;                         // Índice único do encontro (0 a M-1)
    bool is_practical;              // Aula prática (laboratório) ou teórica
    std::vector<std::string> professors; // Códigos dos professores
    std::string subject_code;       // Código da disciplina
    std::vector<std::string> classes;// Turmas atendidas (ex: ["1"], ["11"])
    std::vector<int> schedules;     // IDs dos blocos de horário ocupados (ex: [13, 14])
    int demand;                     // Demanda de alunos prevista
    int vacancies;                  // Vagas totais
    int day_of_week;                // Dia da semana (2: Seg, 3: Ter, ..., 7: Sáb)
};

// Preferência (restrição fraca)
struct Preference {
    std::string category;           // "professor" ou "class"
    std::string category_code;      // Código do professor ou turma (ex: "MED011-11")
    std::optional<int> building;    // Preferência de prédio
    std::optional<int> floor;       // Preferência de andar
    std::optional<char> board;      // Preferência de tipo de quadro
    std::optional<bool> projector;  // Preferência de projetor
};

// Restrição específica (restrição forte / dura)
struct Restriction {
    std::string category;           // "professor" ou "class"
    std::string category_code;      // Código do professor ou turma
    std::optional<int> building;    // Prédio obrigatório/proibido
    std::optional<int> floor;       // Andar obrigatório/proibido
    std::optional<char> board;      // Restrição de quadro (ex: não pode quadro negro)
    std::optional<bool> projector;  // Restrição de projetor
};

// Reserva de sala (restrição forte: horário pré-bloqueado)
struct Reservation {
    int classroom_id;               // ID da sala reservada
    int day_of_week;                // Dia da semana (2 a 7)
    int schedule_id;                // Bloco de horário bloqueado (1 a 16)
};

// Classe principal que encapsula todos os dados da instância
class Instance {
public:
    Instance() = default;

    // Carrega uma instância a partir de um arquivo JSON
    bool load_from_json(const std::string& filepath);

    // Getters de dados
    const std::vector<Schedule>& get_schedules() const { return schedules_; }
    const std::vector<Building>& get_buildings() const { return buildings_; }
    const std::vector<Classroom>& get_classrooms() const { return classrooms_; }
    const std::vector<Professor>& get_professors() const { return professors_; }
    const std::vector<Subject>& get_subjects() const { return subjects_; }
    const std::vector<Meeting>& get_meetings() const { return meetings_; }
    const std::vector<Preference>& get_preferences() const { return preferences_; }
    const std::vector<Restriction>& get_restrictions() const { return restrictions_; }
    const std::vector<Reservation>& get_reservations() const { return reservations_; }
    const std::vector<ConsecutiveTransition>& get_consecutive_transitions() const { return consecutive_transitions_; }
    const std::unordered_map<std::string, std::vector<CoursePeriodInfo>>& get_curriculum_map() const { return curriculum_map_; }


    // Dimensões do problema
    int num_meetings() const { return static_cast<int>(meetings_.size()); }
    int num_classrooms() const { return static_cast<int>(classrooms_.size()); }
    int num_schedules() const { return static_cast<int>(schedules_.size()); }

    // Consultas rápidas O(1)
    int classroom_id_to_index(int id) const;
    const Classroom* get_classroom_by_id(int id) const;
    bool is_room_reserved(int room_index, int day_of_week, int schedule_id) const;
    std::string get_subject_name(const std::string& code) const;

    // Utilitários de exibição
    static std::string day_name(int day_of_week);
    void print_summary() const;
    void load_curriculum(const std::string& filepath);
    void compute_consecutive_transitions();


private:
    std::string filepath_;
    std::vector<Schedule> schedules_;
    std::vector<Building> buildings_;
    std::vector<Classroom> classrooms_;
    std::vector<Professor> professors_;
    std::vector<Subject> subjects_;
    std::vector<Meeting> meetings_;
    std::vector<Preference> preferences_;
    std::vector<Restriction> restrictions_;
    std::vector<Reservation> reservations_;
    std::unordered_map<std::string, std::vector<CoursePeriodInfo>> curriculum_map_;
    std::vector<ConsecutiveTransition> consecutive_transitions_;

    // Índices de busca rápida O(1)
    std::unordered_map<int, int> classroom_id_to_idx_;
    std::unordered_map<std::string, int> subject_code_to_idx_;
    std::unordered_map<std::string, int> professor_code_to_idx_;

    // Matriz de reserva pré-computada para checagem rápida em O(1):
    // reservations_matrix_[room_idx][day_of_week][schedule_id] = true/false
    std::vector<std::vector<std::vector<bool>>> reservations_matrix_;

    void build_fast_lookup_indices();
};

} // namespace pas

#endif // PAS_PROBLEM_INSTANCE_HPP
