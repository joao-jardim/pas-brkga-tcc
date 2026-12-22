#include "app/report.hpp"

#include "nlohmann/json.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace pas {

namespace {

constexpr int LABEL_WIDTH = 34;

// Completa o texto com espaços até a largura indicada. O std::setw conta bytes, o que desalinha
// as colunas com letras acentuadas em UTF-8.
std::string pad(const std::string& text, int width) {
    int length = 0;
    for (unsigned char c : text) length += (c & 0xC0) != 0x80;
    return text + std::string(std::max(0, width - length), ' ');
}

std::string format(double value, int decimals) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
}

struct Metric {
    const char* key;
    const char* label;
    std::function<double(const CostBreakdown&)> value;
};

const std::vector<Metric>& metrics() {
    static const std::vector<Metric> list = {
        {"sem_sala", "Aulas sem sala", [](const auto& c) { return c.unallocated; }},
        {"alunos_excedentes", "Alunos acima da capacidade", [](const auto& c) { return c.excess_students; }},
        {"baixa_ocupacao", "Aulas com ocupação < 60%", [](const auto& c) { return c.low_occupancy; }},
        {"preferencias", "Preferências não atendidas", [](const auto& c) { return c.unmet_preferences; }},
        {"trocas_alunos", "Trocas de prédio (alunos)", [](const auto& c) { return c.student_moves; }},
        {"trocas_professores", "Trocas de prédio (professores)", [](const auto& c) { return c.professor_moves; }},
        {"mesma_sala", "Pares na mesma sala", [](const auto& c) { return c.same_room; }},
        {"mesmo_predio", "Pares no mesmo prédio", [](const auto& c) { return c.same_building; }},
    };
    return list;
}

std::string schedule_label(const Instance& instance, int slot) {
    const auto& schedule = instance.get_schedules()[slot - 1];
    return schedule.start_time + "-" + schedule.end_time;
}

}  // namespace

void print_instance(const Instance& instance) {
    int slots = 0, demand = 0;
    for (const auto& m : instance.get_meetings()) {
        slots += static_cast<int>(m.schedules.size());
        demand += m.demand;
    }
    int capacity = 0;
    for (const auto& c : instance.get_classrooms()) capacity += c.capacity;

    std::cout << "Instância\n"
              << "  Aulas:                  " << instance.num_meetings() << " (" << slots
              << " horários-aula, demanda total " << demand << ")\n"
              << "  Salas:                  " << instance.num_classrooms() << " em "
              << instance.get_buildings().size() << " prédios (" << capacity << " lugares)\n"
              << "  Disciplinas:            " << instance.get_subjects().size() << "\n"
              << "  Professores:            " << instance.get_professors().size() << "\n"
              << "  Preferências:           " << instance.get_preferences().size() << "\n"
              << "  Restrições:             " << instance.get_restrictions().size() << "\n"
              << "  Reservas:               " << instance.get_reservations().size() << "\n"
              << "  Pares consecutivos:     " << instance.get_consecutive_pairs().size() << "\n";
}

void print_analysis(const InstanceAnalysis& a) {
    std::cout << "    com alunos em comum:    " << a.student_pairs << "\n"
              << "    com professor em comum: " << a.professor_pairs << "\n"
              << "    com os dois em comum:   " << a.common_pairs << "\n"
              << "  Aulas em blocos:          " << a.meetings_in_blocks << "\n"
              << "  Aulas não obrigatórias:   " << a.non_mandatory << "\n"
              << "  Horários sobrecarregados: " << a.overloaded_slots << "\n"
              << "  Mínimo de aulas sem sala: " << a.min_unallocated << "\n"
              << "  Limite inferior do custo: " << format(a.lower_bound, 1) << "\n";
}

void print_brkga_header(const std::string& label, const BRKGAParams& p) {
    std::cout << "\n" << label << "\n"
              << "  população " << p.population_size << ", elite " << p.elite_fraction << ", mutantes "
              << p.mutant_fraction << ", até " << p.max_generations << " gerações ou "
              << p.max_stagnation << " sem melhora\n";
    if (p.crossover == Crossover::Uniform) {
        std::cout << "  cruzamento uniforme, rho_e " << p.rho_e << "\n";
    } else if (p.crossover == Crossover::ParentComparison) {
        std::cout << "  comparação de pais em blocos de até " << p.max_block_size
                  << " aulas, elite melhor " << p.rho_max << ", igual " << p.rho_e << ", pior "
                  << p.rho_min << "\n";
    } else {
        std::cout << "  nota heurística em blocos de até " << p.max_block_size << " aulas, chance de "
                  << p.rho_min << " a " << p.rho_max << "\n";
        if (p.guided_mutation) {
            std::cout << "  mutação guiada com taxa " << p.guided_mutation_rate << " e limiar "
                      << p.guided_mutation_threshold << "\n";
        }
    }
    std::cout << "  " << pad("Geração", 9) << pad("Melhor", 14) << pad("Pior da elite", 15)
              << pad("Média", 14) << "Tempo (s)\n";
}

void print_generation(const GenerationStats& s) {
    std::cout << "  " << pad(std::to_string(s.generation), 9) << pad(format(s.best, 2), 14)
              << pad(format(s.worst_elite, 2), 15) << pad(format(s.mean, 2), 14)
              << format(s.elapsed, 1) << std::endl;
}

void print_comparison(const std::vector<MethodResult>& results, int num_meetings) {
        constexpr int column_width = 16;
    const auto print_row = [&](const std::string& label, const auto& cell) {
        std::cout << pad(label, LABEL_WIDTH);
        for (const auto& result : results) std::cout << pad(cell(result), column_width);
        std::cout << "\n";
    };

    std::cout << "\n";
    print_row("Comparação dos métodos", [](const auto& r) { return r.label; });
    std::cout << std::string(LABEL_WIDTH + column_width * results.size(), '-') << "\n";
    print_row("Aulas alocadas",
              [&](const auto& r) { return std::to_string(num_meetings - r.cost.unallocated); });
    for (const auto& metric : metrics()) {
        print_row(metric.label, [&](const auto& r) { return format(metric.value(r.cost), 0); });
    }
    print_row("Custo total", [](const auto& r) { return format(r.cost.total_cost, 2); });
    print_row("Tempo", [](const auto& r) {
        return r.time < 0.1 ? format(r.time * 1000.0, 2) + " ms" : format(r.time, 2) + " s";
    });
}

void print_cost(const CostBreakdown& cost) {
    for (const auto& metric : metrics()) {
        std::cout << pad(metric.label, LABEL_WIDTH) << format(metric.value(cost), 0) << "\n";
    }
    std::cout << pad("Restrições obrigatórias violadas", LABEL_WIDTH) << cost.hard_violations << "\n"
              << pad("Custo dos pares consecutivos", LABEL_WIDTH) << format(cost.pairs_cost, 2) << "\n"
              << pad("Custo total", LABEL_WIDTH) << format(cost.total_cost, 2) << "\n";
}

void print_occupancy(const Solution& solution, const Instance& instance) {
    std::cout << "\nSalas ocupadas por horário (de " << instance.num_classrooms() << ")\n" << pad("", 14);
    for (int day = 2; day <= LAST_DAY; ++day) std::cout << pad(Instance::day_name(day), 15);
    std::cout << "\n";
    for (int slot = 1; slot <= LAST_SLOT; ++slot) {
        std::cout << pad(schedule_label(instance, slot), 14);
        for (int day = 2; day <= LAST_DAY; ++day) {
            std::cout << pad(std::to_string(solution.count_occupied_rooms(day, slot)), 15);
        }
        std::cout << "\n";
    }
}

bool export_results(const std::string& filename, const Options& options,
                    const std::vector<MethodResult>& results) {
    nlohmann::ordered_json root;
    root["instancia"] = std::filesystem::path(options.instance_file).stem().string();
    root["semente"] = options.smart.seed;
    for (const auto& result : results) {
        nlohmann::ordered_json method;
        method["custo"] = result.cost.total_cost;
        for (const auto& metric : metrics()) {
            method[metric.key] = static_cast<int>(metric.value(result.cost));
        }
        method["tempo_s"] = result.time;
        for (const auto& s : result.history) {
            method["historico"].push_back({{"geracao", s.generation},
                                           {"melhor", s.best},
                                           {"pior_elite", s.worst_elite},
                                           {"media", s.mean}});
        }
        root["metodos"][result.key] = method;
    }

    std::ofstream out(filename);
    out << root.dump(1) << "\n";
    return static_cast<bool>(out);
}

}  // namespace pas
