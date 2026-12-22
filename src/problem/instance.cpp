#include "problem/instance.hpp"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace pas {

using nlohmann::json;

namespace {

json read_json(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file) throw std::runtime_error("não foi possível abrir " + filepath);
    try {
        return json::parse(file);
    } catch (const json::parse_error& e) {
        throw std::runtime_error("JSON inválido em " + filepath + ": " + e.what());
    }
}

// Lista de textos em que alguns arquivos trazem números no lugar de strings.
std::vector<std::string> read_text_list(const json& item, const char* key) {
    std::vector<std::string> values;
    for (const auto& v : item.value(key, json::array())) {
        if (v.is_string()) values.push_back(v.get<std::string>());
        else if (v.is_number()) values.push_back(std::to_string(v.get<long long>()));
    }
    return values;
}

template <typename T>
std::optional<T> read_optional(const json& item, const char* key) {
    if (!item.contains(key) || item[key].is_null()) return std::nullopt;
    return item[key].get<T>();
}

RoomRule read_room_rule(const json& item) {
    RoomRule rule;
    rule.category = item.value("category", "");
    rule.category_code = item.value("categoryCode", "");
    rule.building = read_optional<int>(item, "building");
    rule.floor = read_optional<int>(item, "floor");
    rule.projector = read_optional<bool>(item, "projector");

    const auto board = read_optional<std::string>(item, "board");
    if (board && !board->empty()) {
        // Nas regras, o quadro branco aparece como 'W' ou 'B'; nas salas, só como 'B'.
        rule.board = (board->front() == 'W') ? 'B' : board->front();
    }
    return rule;
}

bool contains(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

bool share_professor(const Meeting& a, const Meeting& b) {
    return std::any_of(a.professors.begin(), a.professors.end(), [&](const std::string& p) {
        return !p.empty() && contains(b.professors, p);
    });
}

}  // namespace

bool RoomRule::applies_to(const Meeting& meeting) const {
    if (category == "professor") return contains(meeting.professors, category_code);
    if (category != "class") return false;
    if (category_code == meeting.subject_code) return true;
    return std::any_of(meeting.classes.begin(), meeting.classes.end(), [&](const std::string& c) {
        return category_code == meeting.subject_code + "-" + c;
    });
}

Instance::Instance(const std::string& filepath) {
    load_instance(filepath);
    load_curriculum(std::filesystem::path(filepath).replace_filename("curriculum.json").string());
    build_reservation_table();
    find_consecutive_pairs();
}

void Instance::load_instance(const std::string& filepath) {
    const json data = read_json(filepath);
    const auto section = [&](const char* key) { return data.value(key, json::array()); };

    for (const auto& item : section("schedules")) {
        schedules_.push_back({item.value("ID", 0), item.value("startTime", ""), item.value("endTime", "")});
    }
    for (const auto& item : section("buildings")) {
        buildings_.push_back({item.value("ID", 0), item.value("name", "")});
    }
    for (const auto& item : section("classrooms")) {
        Classroom room;
        room.id = item.value("ID", 0);
        room.is_lab = item.value("isLab", false);
        room.capacity = item.value("capacity", 0);
        room.building_id = item.value("buildingID", 0);
        room.description = item.value("description", "");
        room.floor = item.value("floor", 0);
        const std::string board = item.value("board", "");
        if (!board.empty()) room.board = board.front();
        room.projector = item.value("projector", false);
        classrooms_.push_back(room);
    }
    for (const auto& item : section("professors")) {
        professors_.push_back({item.value("code", ""), item.value("name", "")});
    }
    for (const auto& item : section("subjects")) {
        subjects_.push_back({item.value("code", ""), item.value("name", "")});
        subject_names_[subjects_.back().code] = subjects_.back().name;
    }
    for (const auto& item : section("meetings")) {
        Meeting meeting;
        meeting.is_practical = item.value("isPractical", false);
        meeting.professors = read_text_list(item, "professors");
        meeting.subject_code = item.value("subjectCode", "");
        meeting.classes = read_text_list(item, "classes");
        meeting.schedules = item.value("schedules", std::vector<int>{});
        meeting.demand = item.value("demand", 0);
        meeting.vacancies = item.value("vacancies", 0);
        meeting.day_of_week = item.value("dayOfWeek", 0);

        const bool valid_slots = std::all_of(meeting.schedules.begin(), meeting.schedules.end(),
                                             [](int s) { return s >= 1 && s <= LAST_SLOT; });
        if (meeting.schedules.empty() || !valid_slots || meeting.day_of_week < 1 ||
            meeting.day_of_week > LAST_DAY) {
            throw std::runtime_error("aula " + std::to_string(meetings_.size()) + " (" +
                                     meeting.subject_code + ") com dia ou horário inválido");
        }
        meetings_.push_back(meeting);
    }
    for (const auto& item : section("preferences")) preferences_.push_back(read_room_rule(item));
    for (const auto& item : section("restrictions")) restrictions_.push_back(read_room_rule(item));
    for (const auto& item : section("reservations")) {
        reservations_.push_back({item.value("classroomID", 0), item.value("dayOfWeek", 0),
                                 item.value("scheduleID", 0)});
    }
}

void Instance::load_curriculum(const std::string& filepath) {
    const json data = read_json(filepath);
    for (const auto& [code, entries] : data.items()) {
        for (const auto& item : entries) {
            curriculum_[code].push_back({item.value("course", ""), item.value("period", 0)});
        }
    }
}

void Instance::build_reservation_table() {
    reserved_.assign(num_classrooms(), std::vector<std::vector<bool>>(
                                           LAST_DAY + 1, std::vector<bool>(LAST_SLOT + 1, false)));

    std::unordered_map<int, int> room_index;
    for (int r = 0; r < num_classrooms(); ++r) room_index[classrooms_[r].id] = r;

    for (const auto& res : reservations_) {
        const auto room = room_index.find(res.classroom_id);
        if (room == room_index.end() || res.day_of_week < 1 || res.day_of_week > LAST_DAY ||
            res.schedule_id < 1 || res.schedule_id > LAST_SLOT) {
            throw std::runtime_error("reserva inválida para a sala de ID " +
                                     std::to_string(res.classroom_id));
        }
        reserved_[room->second][res.day_of_week][res.schedule_id] = true;
    }
}

// Duas aulas têm alunos em comum quando as disciplinas são do mesmo período do mesmo curso.
bool Instance::share_students(const Meeting& a, const Meeting& b) const {
    const auto periods_a = curriculum_.find(a.subject_code);
    const auto periods_b = curriculum_.find(b.subject_code);
    if (periods_a == curriculum_.end() || periods_b == curriculum_.end()) return false;

    for (const auto& pa : periods_a->second) {
        for (const auto& pb : periods_b->second) {
            if (pa.period > 0 && pa.period == pb.period && pa.course == pb.course) return true;
        }
    }
    return false;
}

// A ordem dos pares (por dia e, em cada dia, pela ordem das aulas) determina a formação dos
// blocos do BRKGA; mudá-la altera os resultados.
void Instance::find_consecutive_pairs() {
    std::vector<std::vector<int>> meetings_by_day(LAST_DAY + 1);
    for (int m = 0; m < num_meetings(); ++m) meetings_by_day[meetings_[m].day_of_week].push_back(m);

    for (const auto& day_meetings : meetings_by_day) {
        for (int a : day_meetings) {
            const auto& slots_a = meetings_[a].schedules;
            const int end_a = *std::max_element(slots_a.begin(), slots_a.end());

            for (int b : day_meetings) {
                const auto& slots_b = meetings_[b].schedules;
                if (a == b || *std::min_element(slots_b.begin(), slots_b.end()) != end_a + 1) continue;

                ConsecutivePair pair;
                pair.meeting_a = a;
                pair.meeting_b = b;
                pair.is_student = share_students(meetings_[a], meetings_[b]);
                pair.is_professor = share_professor(meetings_[a], meetings_[b]);
                if (pair.is_student || pair.is_professor) consecutive_pairs_.push_back(pair);
            }
        }
    }
}

bool Instance::is_mandatory(const std::string& code) const {
    const auto it = curriculum_.find(code);
    return it != curriculum_.end() && std::any_of(it->second.begin(), it->second.end(),
                                                  [](const CoursePeriod& c) { return c.period > 0; });
}

std::string Instance::get_subject_name(const std::string& code) const {
    const auto it = subject_names_.find(code);
    return it != subject_names_.end() ? it->second : code;
}

std::string Instance::day_name(int day_of_week) {
    static const char* const names[] = {"Domingo", "Segunda-feira", "Terça-feira", "Quarta-feira",
                                        "Quinta-feira", "Sexta-feira", "Sábado"};
    return names[day_of_week - 1];
}

}  // namespace pas
