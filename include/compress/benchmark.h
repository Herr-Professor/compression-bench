#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "compress/compress.h"

namespace benchmark {

struct Result {
    std::string algorithm;
    std::string file;
    std::string file_type;
    std::size_t original_size = 0;
    std::size_t compressed_size = 0;
    double compression_ratio = 0.0;
    double compress_speed_mbps = 0.0;
    double decompress_speed_mbps = 0.0;
    std::size_t peak_memory_bytes = 0;
    double cpu_usage_percent = 0.0;
    std::size_t token_count = 0;
    std::size_t literal_count = 0;
    std::size_t match_count = 0;
};

struct RunConfig {
    int warmup_iterations = 2;
    int measure_iterations = 5;
};

class Suite {
public:
    void add_file(const std::string& path, const std::string& category);
    void add_algorithm(compress::Algorithm algo, const compress::Options& opts = {});
    void set_config(const RunConfig& config);

    std::vector<Result> run();

    void generate_report(const std::string& format) const;
    void generate_report(const std::string& format, const std::string& output_path) const;

    const std::vector<Result>& results() const noexcept;

private:
    struct FileEntry {
        std::string path;
        std::string category;
    };

    struct AlgoEntry {
        compress::Algorithm algo;
        compress::Options opts;
    };

    RunConfig config_;
    std::vector<FileEntry> files_;
    std::vector<AlgoEntry> algorithms_;
    std::vector<Result> results_;
};

}  // namespace benchmark
