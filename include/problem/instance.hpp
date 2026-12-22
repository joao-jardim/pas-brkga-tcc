#ifndef PAS_PROBLEM_INSTANCE_HPP
#define PAS_PROBLEM_INSTANCE_HPP

#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pas {

// Índice da sala virtual, que recebe as aulas sem sala física.
inline constexpr int VIRTUAL_ROOM_INDEX = -1;

// Dias de 1 (domingo) a 7 (sábado) e horários de 1 a 16. As tabelas são indexadas diretamente
// por esses valores, por isso têm uma posição a mais.
inline constexpr int LAST_DAY = 7;
inline constexpr int LAST_SLOT = 16;

struct Schedule {
    int id = 0;
    std::string start_time;
    std::string end_time;
};

struct Building {
    int id = 0;
    std::string name;
};

struct Classroom {
    int id = 0;
    bool is_lab = false;
    int capacity = 0;
    int building_id = 0;
    std::string description;  // ex.: "ICEB-SL001"
    int floor = 0;
    char board = '?';         // 'B' (branco) ou 'N' (negro)
    bool projector = false;
};

struct Professor {
    std::string code;
    std::string name;
};

struct Subject {
    std::string code;
    std::string name;
};

// Curso e período em que uma disciplina aparece na matriz curricular (período 0 = optativa).
struct CoursePeriod {
    std::string course;
    int period = 0;
};

// Aula a ser alocada. O dia e os horários são fixos.
struct Meeting {
    bool is_practical = false;
    std::vector<std::string> professors;
    std::string subject_code;
    std::vector<std::string> classes;
    std::vector<int> schedules;
    int demand = 0;
    int vacancies = 0;
    int day_of_week = 0;
};

// Condição sobre a sala pedida por um professor ou por uma turma. A mesma estrutura serve às
// preferências (restrições fracas) e às restrições obrigatórias (fortes).
struct RoomRule {
    std::string category;       // "professor" ou "class"
    std::string category_code;  // código do professor, da disciplina ou "disciplina-turma"
    std::optional<int> building;
    std::optional<int> floor;
    std::optional<char> board;
    std::optional<bool> projector;

    bool applies_to(const Meeting& meeting) const;
};

// Sala bloqueada em um dia e horário (ocupada por outros cursos).
struct Reservation {
    int classroom_id = 0;
    int day_of_week = 0;
    int schedule_id = 0;
};

// Par de aulas consecutivas no mesmo dia com alunos ou professor em comum.
struct ConsecutivePair {
    int meeting_a = -1;  // aula que termina
    int meeting_b = -1;  // aula que começa em seguida
    bool is_student = false;
    bool is_professor = false;
};

class Instance {
public:
    // Lê a instância e a matriz curricular (curriculum.json, na mesma pasta). Lança
    // std::runtime_error se algum dos arquivos não puder ser lido.
    explicit Instance(const std::string& filepath);

    const std::vector<Schedule>& get_schedules() const { return schedules_; }
    const std::vector<Building>& get_buildings() const { return buildings_; }
    const std::vector<Classroom>& get_classrooms() const { return classrooms_; }
    const std::vector<Professor>& get_professors() const { return professors_; }
    const std::vector<Subject>& get_subjects() const { return subjects_; }
    const std::vector<Meeting>& get_meetings() const { return meetings_; }
    const std::vector<RoomRule>& get_preferences() const { return preferences_; }
    const std::vector<RoomRule>& get_restrictions() const { return restrictions_; }
    const std::vector<Reservation>& get_reservations() const { return reservations_; }
    const std::vector<ConsecutivePair>& get_consecutive_pairs() const { return consecutive_pairs_; }

    int num_meetings() const { return static_cast<int>(meetings_.size()); }
    int num_classrooms() const { return static_cast<int>(classrooms_.size()); }

    bool is_room_reserved(int room, int day, int slot) const { return reserved_[room][day][slot]; }

    // Nome da disciplina, ou o próprio código se ela não estiver cadastrada.
    std::string get_subject_name(const std::string& code) const;

    // Indica se a disciplina é obrigatória em algum período de algum curso.
    bool is_mandatory(const std::string& code) const;

    static std::string day_name(int day_of_week);

private:
    std::vector<Schedule> schedules_;
    std::vector<Building> buildings_;
    std::vector<Classroom> classrooms_;
    std::vector<Professor> professors_;
    std::vector<Subject> subjects_;
    std::vector<Meeting> meetings_;
    std::vector<RoomRule> preferences_;
    std::vector<RoomRule> restrictions_;
    std::vector<Reservation> reservations_;
    std::unordered_map<std::string, std::vector<CoursePeriod>> curriculum_;
    std::vector<ConsecutivePair> consecutive_pairs_;

    std::unordered_map<std::string, std::string> subject_names_;
    std::vector<std::vector<std::vector<bool>>> reserved_;  // [sala][dia][horário]

    void load_instance(const std::string& filepath);
    void load_curriculum(const std::string& filepath);
    void build_reservation_table();
    void find_consecutive_pairs();
    bool share_students(const Meeting& a, const Meeting& b) const;
};

}  // namespace pas

#endif  // PAS_PROBLEM_INSTANCE_HPP
