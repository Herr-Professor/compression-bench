#include "benchmark/metrics.h"

namespace benchmark::metrics {

double compression_ratio(const std::size_t original_size, const std::size_t compressed_size) {
    if (compressed_size == 0) {
        return 0.0;
    }
    return static_cast<double>(original_size) / static_cast<double>(compressed_size);
}

double throughput_mbps(const std::size_t bytes, const double seconds) {
    if (seconds <= 0.0) {
        return 0.0;
    }
    return (static_cast<double>(bytes) / (1024.0 * 1024.0)) / seconds;
}

double cpu_usage_percent(const double cpu_seconds, const double wall_seconds) {
    if (wall_seconds <= 0.0) {
        return 0.0;
    }
    return (cpu_seconds / wall_seconds) * 100.0;
}

}  // namespace benchmark::metrics
