#pragma once

#include <chrono>

namespace compress::utils {

class Timer {
public:
    using clock = std::chrono::steady_clock;

    void start();
    void stop();
    double elapsed_seconds() const;

private:
    clock::time_point start_{};
    clock::time_point end_{};
};

double process_cpu_seconds();

}  // namespace compress::utils
