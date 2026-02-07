#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "benchmark/dataset.h"
#include "compress/benchmark.h"
#include "compress/compress.h"
#include "core/crc32.h"
#include "core/format.h"
#include "utils/cli.h"

namespace {

std::vector<std::uint8_t> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Unable to open input file: " + path);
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

void write_file(const std::string& path, const std::vector<std::uint8_t>& data) {
    const std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path());
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Unable to open output file: " + path);
    }
    if (!data.empty()) {
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
}

bool is_valued_flag(const std::string& arg) {
    // Flags that consume the next argument as their value
    return arg == "-o" || arg == "-a" || arg == "-l" || arg == "-d" ||
           arg == "--threads" || arg == "--window-size" ||
           arg == "--warmup" || arg == "--iterations";
}

std::string find_positional(const std::vector<std::string>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (is_valued_flag(arg)) {
            if (i + 1 < args.size()) {
                ++i;
            }
            continue;
        }
        if (!arg.empty() && arg[0] != '-') {
            return arg;
        }
    }
    return {};
}

int parse_int_option(const std::vector<std::string>& args, const std::string& key,
                     const std::string& fallback, int min_val, int max_val) {
    const std::string raw = compress::utils::get_option(args, key, fallback);
    int value = 0;
    try {
        value = std::stoi(raw);
    } catch (const std::exception&) {
        throw std::runtime_error("Invalid integer value for " + key + ": " + raw);
    }
    if (value < min_val || value > max_val) {
        throw std::runtime_error(key + " must be between " + std::to_string(min_val) +
                                 " and " + std::to_string(max_val) + ", got " + std::to_string(value));
    }
    return value;
}

void add_algorithms_from_csv(benchmark::Suite& suite,
                             const std::string& csv,
                             const compress::Options& base_opts) {
    for (const auto& name : compress::utils::split_csv(csv)) {
        compress::Options opts = base_opts;
        opts.algo = compress::algorithm_from_string(name);
        suite.add_algorithm(opts.algo, opts);
    }
}

void print_usage() {
    std::cout << "Usage:\n"
              << "  compressor compress <input> -o <output> -a <algo> -l <1-9> [--threads N] [--window-size N]\n"
              << "  compressor decompress <input> -o <output> [-a <algo>]\n"
              << "  compressor benchmark -d <dataset_dir> -o <output.{html|csv|dir}> [--all-algorithms]\n"
              << "                       [--warmup N] [--iterations N]\n"
              << "  compressor compare <input> -a huffman,lz77,deflate,rle,lzw [--visual] [-o report.html]\n"
              << "\n"
              << "Algorithms: huffman, lz77, deflate, rle, lzw\n"
              << "\n"
              << "Options:\n"
              << "  -a <algo>            Algorithm name or comma-separated list\n"
              << "  -l <1-9>             Compression level (default: 6)\n"
              << "  -o <path>            Output file path\n"
              << "  -d <dir>             Dataset directory for benchmarks\n"
              << "  --threads N          Thread count (default: 1)\n"
              << "  --window-size N      LZ77/DEFLATE window size (default: 32768)\n"
              << "  --warmup N           Benchmark warmup iterations (default: 2)\n"
              << "  --iterations N       Benchmark measurement iterations (default: 5)\n"
              << "  --all-algorithms     Benchmark all algorithms\n"
              << "  --visual             Generate HTML report for compare\n"
              << "  --verbose            Verbose output\n"
              << "  --help, -h           Show this help message\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const auto parsed_opt = compress::utils::parse_command(argc, argv);
        if (!parsed_opt.has_value()) {
            print_usage();
            return 1;
        }

        const auto& parsed = parsed_opt.value();

        if (parsed.command == "--help" || parsed.command == "-h" || parsed.command == "help") {
            print_usage();
            return 0;
        }

        if (compress::utils::has_flag(parsed.args, "--help") || compress::utils::has_flag(parsed.args, "-h")) {
            print_usage();
            return 0;
        }

        if (parsed.command == "compress") {
            const std::string input_path = find_positional(parsed.args);
            const std::string output_path = compress::utils::get_option(parsed.args, "-o", input_path + ".cmp");
            const std::string algo_name = compress::utils::get_option(parsed.args, "-a", "deflate");

            if (input_path.empty()) {
                throw std::runtime_error("compress: missing input path");
            }

            compress::Options opts;
            opts.algo = compress::algorithm_from_string(algo_name);
            opts.compression_level = parse_int_option(parsed.args, "-l", "6", 1, 9);
            opts.window_size = parse_int_option(parsed.args, "--window-size", "32768", 256, 65536);
            opts.threads = parse_int_option(parsed.args, "--threads", "1", 1, 256);
            opts.verbose = compress::utils::has_flag(parsed.args, "--verbose");

            const auto input = read_file(input_path);
            const auto compressed = compress::compress(input, opts);
            const auto container = compress::core::pack_container(input, compressed, opts.algo, opts);

            write_file(output_path, container);

            std::cout << "Compressed " << input_path << " -> " << output_path << "\n"
                      << "Algorithm: " << compress::to_string(opts.algo) << "\n"
                      << "Original: " << input.size() << " bytes\n"
                      << "Compressed: " << compressed.size() << " bytes\n"
                      << "Container: " << container.size() << " bytes\n";
            return 0;
        }

        if (parsed.command == "decompress") {
            const std::string input_path = find_positional(parsed.args);
            const std::string output_path = compress::utils::get_option(parsed.args, "-o", input_path + ".out");
            const std::string algo_name = compress::utils::get_option(parsed.args, "-a", "");

            if (input_path.empty()) {
                throw std::runtime_error("decompress: missing input path");
            }

            const auto input = read_file(input_path);

            compress::core::FileHeader header;
            std::vector<std::uint8_t> payload;
            std::vector<std::uint8_t> restored;

            if (compress::core::unpack_container(input, header, payload)) {
                const auto algo = static_cast<compress::Algorithm>(header.algorithm);
                restored = compress::decompress(payload, algo);

                if (restored.size() != header.original_size) {
                    throw std::runtime_error("Output size mismatch against container metadata");
                }

                const auto crc = compress::core::crc32(restored);
                if (crc != header.crc) {
                    throw std::runtime_error("CRC32 mismatch: compressed file may be corrupted");
                }
            } else {
                if (algo_name.empty()) {
                    throw std::runtime_error("Input is not a container. Pass -a <algorithm> for raw streams.");
                }
                const auto algo = compress::algorithm_from_string(algo_name);
                restored = compress::decompress(input, algo);
            }

            write_file(output_path, restored);
            std::cout << "Decompressed " << input_path << " -> " << output_path << "\n"
                      << "Output size: " << restored.size() << " bytes\n";
            return 0;
        }

        if (parsed.command == "benchmark") {
            const std::string dataset_root = compress::utils::get_option(parsed.args, "-d", "benchmarks/datasets");
            const std::string output = compress::utils::get_option(parsed.args, "-o", "benchmarks/results/report.html");
            const bool all_algorithms = compress::utils::has_flag(parsed.args, "--all-algorithms");

            const bool use_text = compress::utils::has_flag(parsed.args, "--text");
            const bool use_binary = compress::utils::has_flag(parsed.args, "--binary");
            const bool use_structured = compress::utils::has_flag(parsed.args, "--structured");
            const bool use_synthetic = compress::utils::has_flag(parsed.args, "--synthetic");
            const bool filter_categories = use_text || use_binary || use_structured || use_synthetic;

            benchmark::Suite suite;
            for (const auto& path : benchmark::dataset::collect_files(dataset_root)) {
                const std::string category = benchmark::dataset::infer_category(path);
                if (filter_categories) {
                    if (category == "text" && !use_text) {
                        continue;
                    }
                    if (category == "binary" && !use_binary) {
                        continue;
                    }
                    if (category == "structured" && !use_structured) {
                        continue;
                    }
                    if (category == "synthetic" && !use_synthetic) {
                        continue;
                    }
                }
                suite.add_file(path, category);
            }

            compress::Options base;
            base.compression_level = parse_int_option(parsed.args, "-l", "6", 1, 9);
            base.window_size = parse_int_option(parsed.args, "--window-size", "32768", 256, 65536);
            base.threads = parse_int_option(parsed.args, "--threads", "1", 1, 256);

            benchmark::RunConfig config;
            config.warmup_iterations = parse_int_option(parsed.args, "--warmup", "2", 0, 100);
            config.measure_iterations = parse_int_option(parsed.args, "--iterations", "5", 1, 100);
            suite.set_config(config);

            if (all_algorithms) {
                suite.add_algorithm(compress::Algorithm::Huffman, base);
                suite.add_algorithm(compress::Algorithm::LZ77, base);
                suite.add_algorithm(compress::Algorithm::DEFLATE, base);
                suite.add_algorithm(compress::Algorithm::RLE, base);
                suite.add_algorithm(compress::Algorithm::LZW, base);
            } else {
                const std::string algos = compress::utils::get_option(parsed.args, "-a", "deflate");
                add_algorithms_from_csv(suite, algos, base);
            }

            suite.run();
            suite.generate_report("terminal");

            std::filesystem::path out_path(output);
            if (out_path.extension() == ".html") {
                suite.generate_report("html", output);
                const auto csv_path = out_path.parent_path() / (out_path.stem().string() + ".csv");
                suite.generate_report("csv", csv_path.string());
            } else if (out_path.extension() == ".csv") {
                suite.generate_report("csv", output);
            } else {
                std::filesystem::create_directories(out_path);
                suite.generate_report("html", (out_path / "report.html").string());
                suite.generate_report("csv", (out_path / "report.csv").string());
            }

            std::cout << "Benchmark complete. Output: " << output << "\n";
            return 0;
        }

        if (parsed.command == "compare") {
            const std::string input_path = find_positional(parsed.args);
            if (input_path.empty()) {
                throw std::runtime_error("compare: missing input path");
            }

            const std::string output = compress::utils::get_option(parsed.args, "-o", "benchmarks/results/compare.html");
            const std::string algos = compress::utils::get_option(parsed.args, "-a", "huffman,lz77,deflate,rle,lzw");

            benchmark::Suite suite;
            suite.add_file(input_path, benchmark::dataset::infer_category(input_path));

            compress::Options base;
            base.compression_level = parse_int_option(parsed.args, "-l", "6", 1, 9);
            base.window_size = parse_int_option(parsed.args, "--window-size", "32768", 256, 65536);
            base.threads = parse_int_option(parsed.args, "--threads", "1", 1, 256);
            add_algorithms_from_csv(suite, algos, base);

            suite.run();
            suite.generate_report("terminal");

            if (compress::utils::has_flag(parsed.args, "--visual")) {
                suite.generate_report("html", output);
            }

            return 0;
        }

        print_usage();
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
