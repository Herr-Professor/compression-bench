#include "compress/benchmark.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "algorithms/lz77.h"
#include "benchmark/metrics.h"
#include "benchmark/visualizer.h"
#include "compress/compress.h"
#include "utils/memory.h"
#include "utils/timer.h"

namespace benchmark {

namespace {

std::vector<std::uint8_t> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Unable to open file: " + path);
    }

    in.seekg(0, std::ios::end);
    const auto size = static_cast<std::size_t>(in.tellg());
    in.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> data(size);
    if (size > 0) {
        in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size));
    }
    return data;
}

double median(std::vector<double>& v) {
    if (v.empty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    const std::size_t mid = v.size() / 2;
    if (v.size() % 2 == 0) {
        return (v[mid - 1] + v[mid]) / 2.0;
    }
    return v[mid];
}

}  // namespace

void Suite::add_file(const std::string& path, const std::string& category) {
    files_.push_back(FileEntry{path, category});
}

void Suite::add_algorithm(const compress::Algorithm algo, const compress::Options& opts) {
    auto copy = opts;
    copy.algo = algo;
    algorithms_.push_back(AlgoEntry{algo, copy});
}

void Suite::set_config(const RunConfig& config) { config_ = config; }

std::vector<Result> Suite::run() {
    results_.clear();

    const int warmup = std::max(0, config_.warmup_iterations);
    const int measure = std::max(1, config_.measure_iterations);

    for (const auto& file : files_) {
        const auto input = read_file(file.path);

        for (const auto& algo : algorithms_) {
            // Warmup: run compress/decompress without measuring
            for (int w = 0; w < warmup; ++w) {
                const auto warm_compressed = compress::compress(input, algo.opts);
                volatile auto warm_restored = compress::decompress(warm_compressed, algo.algo);
                (void)warm_restored;
            }

            std::vector<double> comp_times;
            std::vector<double> decomp_times;
            std::vector<double> cpu_usages;
            std::size_t compressed_size = 0;
            std::size_t peak_mem = 0;

            for (int m = 0; m < measure; ++m) {
                const std::size_t mem_before = compress::utils::current_rss_bytes();

                compress::utils::Timer comp_timer;
                const double comp_cpu_start = compress::utils::process_cpu_seconds();
                comp_timer.start();
                const auto compressed = compress::compress(input, algo.opts);
                comp_timer.stop();
                const double comp_cpu_end = compress::utils::process_cpu_seconds();

                const std::size_t mem_after = compress::utils::current_rss_bytes();

                compress::utils::Timer decomp_timer;
                const double decomp_cpu_start = compress::utils::process_cpu_seconds();
                decomp_timer.start();
                const auto restored = compress::decompress(compressed, algo.algo);
                decomp_timer.stop();
                const double decomp_cpu_end = compress::utils::process_cpu_seconds();

                if (restored != input) {
                    throw std::runtime_error("Roundtrip mismatch during benchmark for file: " + file.path +
                                             " algo: " + compress::to_string(algo.algo));
                }

                comp_times.push_back(comp_timer.elapsed_seconds());
                decomp_times.push_back(decomp_timer.elapsed_seconds());
                compressed_size = compressed.size();

                const double total_cpu = (comp_cpu_end - comp_cpu_start) + (decomp_cpu_end - decomp_cpu_start);
                const double total_wall = comp_timer.elapsed_seconds() + decomp_timer.elapsed_seconds();
                cpu_usages.push_back(metrics::cpu_usage_percent(total_cpu, total_wall));

                const std::size_t mem_delta = (mem_after > mem_before) ? (mem_after - mem_before) : 0;
                peak_mem = std::max(peak_mem, mem_delta);
            }

            Result result;
            result.algorithm = compress::to_string(algo.algo);
            result.file = std::filesystem::path(file.path).filename().string();
            result.file_type = file.category;
            result.original_size = input.size();
            result.compressed_size = compressed_size;
            result.compression_ratio = metrics::compression_ratio(input.size(), compressed_size);
            result.compress_speed_mbps = metrics::throughput_mbps(input.size(), median(comp_times));
            result.decompress_speed_mbps = metrics::throughput_mbps(input.size(), median(decomp_times));
            result.peak_memory_bytes = peak_mem;
            result.cpu_usage_percent = median(cpu_usages);

            if (algo.algo == compress::Algorithm::LZ77 || algo.algo == compress::Algorithm::DEFLATE) {
                const auto tokens = compress::algorithms::lz77_tokenize(
                    input, compress::algorithms::LZ77Options{algo.opts.window_size, algo.opts.lookahead_size,
                                                             algo.opts.compression_level, true});
                result.token_count = tokens.size();
                for (const auto& t : tokens) {
                    if (t.is_match) {
                        ++result.match_count;
                    } else {
                        ++result.literal_count;
                    }
                }
            }

            results_.push_back(std::move(result));
        }
    }

    return results_;
}

void Suite::generate_report(const std::string& format) const {
    if (format == "terminal") {
        visualizer::print_terminal_report(results_);
        return;
    }

    std::filesystem::create_directories("benchmarks/results");

    if (format == "html") {
        visualizer::write_html_report(results_, "benchmarks/results/report.html");
    } else if (format == "csv") {
        visualizer::write_csv_report(results_, "benchmarks/results/report.csv");
    } else if (format == "all") {
        visualizer::write_csv_report(results_, "benchmarks/results/report.csv");
        visualizer::write_html_report(results_, "benchmarks/results/report.html");
        visualizer::print_terminal_report(results_);
    } else {
        throw std::invalid_argument("Unknown report format: " + format);
    }
}

void Suite::generate_report(const std::string& format, const std::string& output_path) const {
    if (format == "terminal") {
        visualizer::print_terminal_report(results_);
        return;
    }

    std::filesystem::path path(output_path);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }

    if (format == "html") {
        visualizer::write_html_report(results_, output_path);
    } else if (format == "csv") {
        visualizer::write_csv_report(results_, output_path);
    } else {
        throw std::invalid_argument("Unknown report format: " + format);
    }
}

const std::vector<Result>& Suite::results() const noexcept { return results_; }

}  // namespace benchmark
