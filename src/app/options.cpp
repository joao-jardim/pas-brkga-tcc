#include "app/options.hpp"

#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>

namespace pas {

Options::Options() {
    standard.crossover = Crossover::Uniform;
    standard.population_size = 194;
    standard.elite_fraction = 0.1573;
    standard.mutant_fraction = 0.0601;
    standard.max_stagnation = 36;
    standard.rho_e = 0.6703;

    smart.crossover = Crossover::ParentComparison;
    smart.population_size = 198;
    smart.elite_fraction = 0.2096;
    smart.mutant_fraction = 0.0808;
    smart.max_stagnation = 15;
    smart.rho_min = 0.518;
    smart.rho_e = 0.6028;
    smart.rho_max = 0.7306;
    smart.max_block_size = 4;
}

namespace {

void check_params(const BRKGAParams& p) {
    if (p.population_size < 3) throw std::invalid_argument("a população deve ter ao menos 3 indivíduos");
    if (p.elite_fraction <= 0.0 || p.mutant_fraction <= 0.0 || p.elite_fraction + p.mutant_fraction >= 1.0) {
        throw std::invalid_argument("as frações de elite e de mutantes devem ser positivas e somar menos de 1");
    }
}

}  // namespace

Options parse_options(int argc, char** argv) {
    Options o;
    bool local_search_given = false;

    // Aplica a mesma mudança aos parâmetros dos dois BRKGAs.
    const auto both = [&](const std::function<void(BRKGAParams&)>& change) {
        change(o.standard);
        change(o.smart);
    };
    const auto set_local_search = [&](bool enabled) {
        o.local_search = enabled;
        local_search_given = true;
    };

    const std::map<std::string, std::function<void()>> flags = {
        {"--help", [&] { o.help = true; }},
        {"--quiet", [&] { o.quiet = true; }},
        {"--irace", [&] { o.mode = Mode::Irace; }},
        {"--resumo", [&] { o.mode = Mode::Summary; }},
        {"--busca-local", [&] { set_local_search(true); }},
        {"--sem-busca-local", [&] { set_local_search(false); }},
        {"--compare-parents", [&] { o.smart.crossover = Crossover::ParentComparison; }},
        {"--no-compare-parents", [&] { o.smart.crossover = Crossover::HeuristicScore; }},
        {"--guided-mut", [&] { o.smart.guided_mutation = true; }},
        {"--no-guided-mut", [&] { o.smart.guided_mutation = false; }},
    };

    using Setter = std::function<void(const std::string&)>;
    const std::map<std::string, Setter> values = {
        {"--csv-out", [&](const std::string& v) { o.csv_out = v; }},
        {"--json-out", [&](const std::string& v) { o.json_out = v; }},
        {"--avaliar", [&](const std::string& v) { o.mode = Mode::Evaluate; o.allocation_file = v; }},
        {"--algo", [&](const std::string& v) {
             if (v != "std" && v != "smart") throw std::invalid_argument("use std ou smart");
             o.irace_standard = v == "std";
         }},
        {"--seed", [&](const std::string& v) { both([s = std::stoull(v)](auto& p) { p.seed = s; }); }},
        {"--gen", [&](const std::string& v) { both([n = std::stoi(v)](auto& p) { p.max_generations = n; }); }},
        {"--pop", [&](const std::string& v) { both([n = std::stoi(v)](auto& p) { p.population_size = n; }); }},
        {"--elite", [&](const std::string& v) { both([x = std::stod(v)](auto& p) { p.elite_fraction = x; }); }},
        {"--mutant", [&](const std::string& v) { both([x = std::stod(v)](auto& p) { p.mutant_fraction = x; }); }},
        {"--stagnation", [&](const std::string& v) { both([n = std::stoi(v)](auto& p) { p.max_stagnation = n; }); }},
        {"--rho-e", [&](const std::string& v) { both([x = std::stod(v)](auto& p) { p.rho_e = x; }); }},
        {"--rho-min", [&](const std::string& v) { o.smart.rho_min = std::stod(v); }},
        {"--rho-max", [&](const std::string& v) { o.smart.rho_max = std::stod(v); }},
        {"--max-block", [&](const std::string& v) { o.smart.max_block_size = std::stoi(v); }},
        {"--gm-rate", [&](const std::string& v) { o.smart.guided_mutation_rate = std::stod(v); }},
        {"--gm-threshold", [&](const std::string& v) { o.smart.guided_mutation_threshold = std::stod(v); }},
    };

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (const auto flag = flags.find(arg); flag != flags.end()) {
            flag->second();
        } else if (const auto option = values.find(arg); option != values.end()) {
            if (i + 1 >= argc) throw std::invalid_argument("falta o valor de " + arg);
            const std::string value = argv[++i];
            try {
                option->second(value);
            } catch (const std::exception&) {
                throw std::invalid_argument("valor inválido para " + arg + ": " + value);
            }
        } else if (arg.rfind("-", 0) == 0) {
            throw std::invalid_argument("opção desconhecida: " + arg);
        } else {
            o.instance_file = arg;
        }
    }

    // A calibração mede só o BRKGA, a menos que a busca local seja pedida.
    if (o.mode == Mode::Irace && !local_search_given) o.local_search = false;
    check_params(o.standard);
    check_params(o.smart);
    return o;
}

void print_usage() {
    std::cout <<
        "Uso: pas_solver [instancia.json] [opções]\n"
        "\n"
        "Sem opção de modo, roda o first-fit, o best-fit e os dois BRKGAs, aplica a busca local à\n"
        "melhor solução do BRKGA inteligente e compara os resultados.\n"
        "\n"
        "Outros modos:\n"
        "  --resumo                 descreve a instância e calcula o limite inferior do custo\n"
        "  --avaliar ARQ            avalia uma alocação pronta (CSV meeting_index,room_index)\n"
        "  --irace --algo std|smart roda um só BRKGA e imprime o custo final\n"
        "\n"
        "Execução e saída:\n"
        "  --seed N                 semente (padrão 42)\n"
        "  --gen N                  limite de gerações (padrão 100)\n"
        "  --busca-local, --sem-busca-local\n"
        "  --csv-out ARQ            grade final (padrão saida/grade_horarios.csv)\n"
        "  --json-out ARQ           métricas e evolução do custo por geração\n"
        "  --quiet                  não imprime o relatório\n"
        "\n"
        "Parâmetros dos dois BRKGAs:\n"
        "  --pop N  --elite X  --mutant X  --stagnation N  --rho-e X\n"
        "\n"
        "Parâmetros do BRKGA inteligente:\n"
        "  --rho-min X  --rho-max X  --max-block N\n"
        "  --compare-parents        compara o custo dos blocos nos dois pais (padrão)\n"
        "  --no-compare-parents     usa a nota heurística dos blocos\n"
        "  --guided-mut, --no-guided-mut, --gm-rate X, --gm-threshold X\n"
        "                           mutação guiada, só com a nota heurística\n";
}

}  // namespace pas
