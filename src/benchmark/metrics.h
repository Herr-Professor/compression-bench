#pragma once

#include <cstddef>

namespace benchmark::metrics {

double compression_ratio(std::size_t original_size, std::size_t compressed_size);
double throughput_mbps(std::size_t bytes, double seconds);
double cpu_usage_percent(double cpu_seconds, double wall_seconds);

}  // namespace benchmark::metrics
