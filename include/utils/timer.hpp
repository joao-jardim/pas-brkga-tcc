#ifndef PAS_UTILS_TIMER_HPP
#define PAS_UTILS_TIMER_HPP

#include <chrono>

namespace pas {

// Conta o tempo, em segundos, a partir da criação do objeto.
class Timer {
public:
    double seconds() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
    }

private:
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};

}  // namespace pas

#endif  // PAS_UTILS_TIMER_HPP
