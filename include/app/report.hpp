#ifndef PAS_APP_REPORT_HPP
#define PAS_APP_REPORT_HPP

#include "app/options.hpp"
#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/instance_analysis.hpp"
#include "problem/solution.hpp"

#include <string>
#include <vector>

namespace pas {

// Resultado de um método em uma execução.
struct MethodResult {
    std::string key;    // identificador usado nos arquivos de resultados
    std::string label;  // nome mostrado na tabela
    CostBreakdown cost;
    double time = 0.0;  // segundos
    std::vector<GenerationStats> history;  // vazio nos métodos que não são evolutivos
};

void print_instance(const Instance& instance);
void print_analysis(const InstanceAnalysis& analysis);
void print_brkga_header(const std::string& label, const BRKGAParams& params);
void print_generation(const GenerationStats& stats);
void print_comparison(const std::vector<MethodResult>& results, int num_meetings);
void print_cost(const CostBreakdown& cost);
void print_occupancy(const Solution& solution, const Instance& instance);

bool export_results(const std::string& filename, const Options& options,
                    const std::vector<MethodResult>& results);

}  // namespace pas

#endif  // PAS_APP_REPORT_HPP
