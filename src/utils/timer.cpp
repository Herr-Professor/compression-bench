#include "utils/timer.h"

#if defined(__APPLE__)
#include <mach/mach_time.h>
#include <sys/resource.h>
#elif defined(__linux__)
#include <sys/resource.h>
#include <time.h>
#else
#include <ctime>
#endif

namespace compress::utils {

void Timer::start() { start_ = clock::now(); }
void Timer::stop() { end_ = clock::now(); }

double Timer::elapsed_seconds() const {
    return std::chrono::duration<double>(end_ - start_).count();
}

double process_cpu_seconds() {
#if defined(__APPLE__) || defined(__linux__)
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        return static_cast<double>(usage.ru_utime.tv_sec) + static_cast<double>(usage.ru_utime.tv_usec) * 1e-6 +
               static_cast<double>(usage.ru_stime.tv_sec) + static_cast<double>(usage.ru_stime.tv_usec) * 1e-6;
    }
#endif
    return static_cast<double>(std::clock()) / static_cast<double>(CLOCKS_PER_SEC);
}

}  // namespace compress::utils
