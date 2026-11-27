// Avalia uma alocação pronta (por exemplo, a alocação manual da UFOP) com a mesma
// função de custo usada pelo BRKGA (pas::Evaluator).
//
// Uso: ./bin/avaliar_alocacao <instancia.json> <alocacao.csv>
//   alocacao.csv: cabeçalho "meeting_index,room_index"; room_index = -1 para sala virtual.
//
// Verifica também se a alocação respeita a disponibilidade das salas (sem duas aulas na
// mesma sala e horário e sem usar sala reservada).
#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/solution.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Uso: " << argv[0] << " <instancia.json> <alocacao.csv>\n";
        return 1;
    }
    pas::Instance instance;
    if (!instance.load_from_json(argv[1])) {
        std::cerr << "Falha ao carregar a instancia.\n";
        return 1;
    }
    pas::Evaluator evaluator(instance);
    pas::Solution solution(instance);
    solution.reset();

    std::ifstream in(argv[2]);
    std::string line;
    std::getline(in, line);  // cabeçalho
    int lidas = 0, indisponiveis = 0;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string a, b;
        std::getline(ss, a, ',');
        std::getline(ss, b, ',');
        int m = std::stoi(a), r = std::stoi(b);
        lidas++;
        if (r < 0) continue;  // sala virtual
        if (!solution.is_room_available(m, r)) {
            indisponiveis++;
            std::cerr << "Aviso: aula " << m << " em sala indisponivel (" << r << ")\n";
        }
        solution.assign(m, r);
    }
    std::cout << "Aulas lidas: " << lidas << " de " << instance.num_meetings()
              << " | alocacoes em sala indisponivel: " << indisponiveis << "\n";
    pas::CostBreakdown b = evaluator.evaluate(solution);
    b.print();
    std::cout << "  - Trocas de predio (alunos):   " << b.student_displacement_count << "\n"
              << "  - Trocas de predio (profs):    " << b.professor_displacement_count << "\n"
              << "  - Mesma sala mantida:          " << b.same_room_count << "\n"
              << "  - Mesmo predio (outra sala):   " << b.same_building_count << "\n"
              << "  - Bonus/penalidade de deslocamento: " << b.displacement_penalty << "\n";
    return 0;
}
