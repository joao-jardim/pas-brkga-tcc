#ifndef PAS_DECODER_PAS_DECODER_HPP
#define PAS_DECODER_PAS_DECODER_HPP

#include "problem/instance.hpp"
#include "problem/solution.hpp"
#include "problem/evaluator.hpp"
#include <vector>
#include <utility>

namespace pas {

// Tipo canônico para o cromossomo no BRKGA: vetor de números reais em [0, 1)
using Chromosome = std::vector<double>;

class PASDecoder {
public:
    PASDecoder(const Instance& instance, const Evaluator& evaluator);

    // Tamanho necessário do cromossomo (exatamente o número de encontros M)
    int chromosome_size() const { return instance_->num_meetings(); }

    // Retorna a lista de transições consecutivas da instância (para linkage / blocos do BRKGA)
    const std::vector<ConsecutiveTransition>& get_consecutive_transitions() const {
        return instance_->get_consecutive_transitions();
    }

    // Gera a solução construtiva pura Best-Fit (ordem sequencial original, sem meta-heurística)
    Solution generate_best_fit_baseline() const;

    // Decodifica o cromossomo construindo a solução e retornando o fitness (custo)
    double decode(const Chromosome& chromosome, Solution& solution) const;
    double decode(const Chromosome& chromosome, Solution& solution, std::vector<float>& gene_quality) const;

    // Versão rápida que retorna apenas o fitness (usada internamente na evolução)
    double decode(const Chromosome& chromosome) const;
    double decode(const Chromosome& chromosome, std::vector<float>& gene_quality) const;

    // Decodifica e devolve o custo de cada gene (decomposição exata do fitness)
    double decode_gene_cost(const Chromosome& chromosome, std::vector<float>& gene_cost) const;

private:
    const Instance* instance_;
    const Evaluator* evaluator_;

    // Pré-computação de preferências por encontro para cálculo rápido de custo marginal
    std::vector<std::vector<Preference>> meeting_preferences_;

    // Avalia o custo marginal de alocar o encontro 'm_id' na sala física 'r_idx'
    double evaluate_marginal_cost(int m_id, int r_idx, const Solution& solution) const;
};

} // namespace pas

#endif // PAS_DECODER_PAS_DECODER_HPP
