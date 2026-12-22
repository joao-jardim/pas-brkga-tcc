#ifndef PAS_DECODER_PAS_DECODER_HPP
#define PAS_DECODER_PAS_DECODER_HPP

#include "brkga/population.hpp"
#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/solution.hpp"

#include <vector>

namespace pas {

// Constrói soluções alocando uma aula por vez. Reúne os métodos construtivos de referência e o
// decodificador do BRKGA, que difere do best-fit apenas na ordem em que as aulas são alocadas.
class PASDecoder {
public:
    PASDecoder(const Instance& instance, const Evaluator& evaluator);

    int chromosome_size() const { return instance_->num_meetings(); }
    const std::vector<ConsecutivePair>& get_consecutive_pairs() const {
        return instance_->get_consecutive_pairs();
    }

    // Percorre as aulas na ordem da instância e usa a primeira sala viável de cada uma.
    Solution first_fit() const;

    // Percorre as aulas na ordem da instância e usa a sala viável de menor custo marginal.
    Solution best_fit() const;

    // Aloca as aulas por ordem decrescente de chave, cada uma na sala de menor custo marginal.
    Solution build_solution(const Chromosome& chromosome) const;

    // Decodificam o cromossomo e devolvem o custo; as duas últimas também preenchem o custo ou a
    // nota de cada gene.
    double decode(const Chromosome& chromosome) const;
    double decode_with_gene_cost(const Chromosome& chromosome, std::vector<float>& gene_cost) const;
    double decode_with_gene_score(const Chromosome& chromosome, std::vector<float>& gene_score) const;

private:
    const Instance* instance_;
    const Evaluator* evaluator_;

    bool is_viable(const Solution& solution, int meeting, int room) const;
    int find_best_room(const Solution& solution, int meeting) const;
    double marginal_cost(const Solution& solution, int meeting, int room) const;
};

}  // namespace pas

#endif  // PAS_DECODER_PAS_DECODER_HPP
