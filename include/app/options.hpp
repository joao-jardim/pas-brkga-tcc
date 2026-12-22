#ifndef PAS_APP_OPTIONS_HPP
#define PAS_APP_OPTIONS_HPP

#include "brkga/brkga.hpp"

#include <string>

namespace pas {

enum class Mode {
    Solve,     // roda todos os métodos e compara os resultados
    Irace,     // roda um BRKGA e imprime só o custo
    Summary,   // descreve a instância e calcula o limite inferior
    Evaluate   // avalia uma alocação pronta
};

struct Options {
    Mode mode = Mode::Solve;
    std::string instance_file = "Instancias/input-seed-9-size-1000.json";
    std::string csv_out = "saida/grade_horarios.csv";
    std::string json_out;
    std::string allocation_file;  // modo Evaluate
    bool irace_standard = false;  // no modo Irace, roda o BRKGA padrão em vez do inteligente
    bool local_search = true;
    bool quiet = false;
    bool help = false;

    BRKGAParams standard;
    BRKGAParams smart;

    // Preenche os parâmetros dos BRKGAs com os valores calibrados pelo irace.
    Options();
};

// Lança std::invalid_argument se houver opção desconhecida ou valor inválido.
Options parse_options(int argc, char** argv);

void print_usage();

}  // namespace pas

#endif  // PAS_APP_OPTIONS_HPP
