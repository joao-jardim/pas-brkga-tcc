#include "app/options.hpp"
#include "app/report.hpp"
#include "brkga/brkga.hpp"
#include "decoder/pas_decoder.hpp"
#include "localsearch/local_search.hpp"
#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/instance_analysis.hpp"
#include "problem/solution.hpp"
#include "utils/timer.hpp"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {

// Roda um BRKGA e guarda a evolução do custo. Se pedido, imprime as gerações com melhora, uma a
// cada cinco e a do limite de gerações.
pas::Individual run_brkga(const pas::PASDecoder& decoder, const pas::BRKGAParams& params, bool verbose,
                          pas::MethodResult& result) {
    if (verbose) pas::print_brkga_header(result.label, params);
    const pas::Timer timer;
    pas::BRKGA<pas::PASDecoder> brkga(decoder, params);
    const pas::Individual best = brkga.run([&](const pas::GenerationStats& stats) {
        const bool improved = result.history.empty() || stats.best < result.history.back().best;
        result.history.push_back(stats);
        if (verbose && (improved || stats.generation % 5 == 0 || stats.generation == params.max_generations)) {
            pas::print_generation(stats);
        }
    });
    result.time = timer.seconds();
    return best;
}

void solve(const pas::Options& options, const pas::Instance& instance, const pas::Evaluator& evaluator) {
    const pas::PASDecoder decoder(instance, evaluator);
    const bool verbose = !options.quiet;
    if (verbose) pas::print_instance(instance);

    std::vector<pas::MethodResult> results;
    const auto add_constructive = [&](const std::string& key, const std::string& label, auto build) {
        const pas::Timer timer;
        const pas::Solution solution = build();
        const double time = timer.seconds();
        results.push_back({key, label, evaluator.evaluate(solution), time, {}});
    };
    const auto add_brkga = [&](const std::string& key, const std::string& label,
                               const pas::BRKGAParams& params) {
        pas::MethodResult result{key, label, {}, 0.0, {}};
        const pas::Individual best = run_brkga(decoder, params, verbose, result);
        pas::Solution solution = decoder.build_solution(best.chromosome);
        result.cost = evaluator.evaluate(solution);
        results.push_back(result);
        return solution;
    };

    add_constructive("first_fit", "First-fit", [&] { return decoder.first_fit(); });
    add_constructive("best_fit", "Best-fit", [&] { return decoder.best_fit(); });
    add_brkga("brkga_padrao", "BRKGA padrão", options.standard);
    pas::Solution solution = add_brkga("brkga_inteligente", "BRKGA intel.", options.smart);

    if (options.local_search) {
        const double brkga_time = results.back().time;
        const pas::LocalSearchStats stats = pas::local_search(solution, instance, evaluator);
        results.push_back({"brkga_inteligente_bl", "Intel. + BL", evaluator.evaluate(solution),
                           brkga_time + stats.time, {}});
        if (verbose) {
            std::cout << "\nBusca local: " << stats.moves << " movimentos e " << stats.swaps
                      << " trocas em " << stats.time * 1000.0 << " ms\n";
        }
    }

    if (verbose) {
        pas::print_comparison(results, instance.num_meetings());
        pas::print_occupancy(solution, instance);
    }

    const std::filesystem::path csv(options.csv_out);
    if (csv.has_parent_path()) std::filesystem::create_directories(csv.parent_path());
    if (!solution.export_to_csv(options.csv_out)) {
        throw std::runtime_error("não foi possível gravar " + options.csv_out);
    }
    if (verbose) std::cout << "\nGrade gravada em " << options.csv_out << "\n";
    if (!options.json_out.empty() && !pas::export_results(options.json_out, options, results)) {
        throw std::runtime_error("não foi possível gravar " + options.json_out);
    }
}

// O irace lê o custo na última linha da saída padrão.
void solve_for_irace(const pas::Options& options, const pas::Instance& instance,
                     const pas::Evaluator& evaluator) {
    const pas::PASDecoder decoder(instance, evaluator);
    const auto& params = options.irace_standard ? options.standard : options.smart;
    const pas::Individual best = pas::BRKGA<pas::PASDecoder>(decoder, params).run();
    double cost = best.fitness;
    if (options.local_search) {
        pas::Solution solution = decoder.build_solution(best.chromosome);
        pas::local_search(solution, instance, evaluator);
        cost = evaluator.compute_cost(solution);
    }
    std::cout << std::setprecision(10) << cost << "\n";
}

// O CSV tem o cabeçalho meeting_index,room_index e uma linha por aula, com os índices na ordem da
// instância e -1 para a sala virtual.
void evaluate_allocation(const pas::Options& options, const pas::Instance& instance,
                         const pas::Evaluator& evaluator) {
    std::ifstream in(options.allocation_file);
    if (!in) throw std::runtime_error("não foi possível abrir " + options.allocation_file);

    pas::Solution solution(instance);
    std::string line;
    std::getline(in, line);
    int read = 0;
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        int meeting, room;
        char comma;
        if (!(fields >> meeting >> comma >> room)) continue;
        if (meeting < 0 || meeting >= instance.num_meetings() || room < pas::VIRTUAL_ROOM_INDEX ||
            room >= instance.num_classrooms()) {
            throw std::runtime_error("índice inválido na linha \"" + line + "\"");
        }
        ++read;
        if (!solution.assign(meeting, room)) {
            std::cerr << "Aviso: a sala " << room << " não está livre para a aula " << meeting
                      << ", que ficou sem sala\n";
        }
    }
    std::cout << "Aulas lidas: " << read << " de " << instance.num_meetings() << "\n";
    pas::print_cost(evaluator.evaluate(solution));
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const pas::Options options = pas::parse_options(argc, argv);
        if (options.help) {
            pas::print_usage();
            return 0;
        }
        const pas::Instance instance(options.instance_file);
        const pas::Evaluator evaluator(instance);

        switch (options.mode) {
            case pas::Mode::Solve:
                solve(options, instance, evaluator);
                break;
            case pas::Mode::Irace:
                solve_for_irace(options, instance, evaluator);
                break;
            case pas::Mode::Summary:
                pas::print_instance(instance);
                pas::print_analysis(
                    pas::analyze_instance(instance, evaluator, options.smart.max_block_size));
                break;
            case pas::Mode::Evaluate:
                evaluate_allocation(options, instance, evaluator);
                break;
        }
    } catch (const std::exception& e) {
        std::cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
