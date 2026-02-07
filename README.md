# compression-bench

A lossless compression algorithm benchmark suite written from scratch in C++20. Implements five algorithms, measures them against real data, and produces terminal/HTML/CSV reports.

## Quick Start

```bash
# Build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# Run tests
ctest --test-dir build --output-on-failure

# Benchmark all algorithms against the included dataset
./build/compressor benchmark -d benchmarks/datasets --all-algorithms

# Compress a file
./build/compressor compress myfile.txt -o myfile.cmp -a deflate

# Decompress
./build/compressor decompress myfile.cmp -o myfile.txt
```

## Requirements

- C++20 compiler (Clang 14+, GCC 12+, Apple Clang 15+)
- CMake 3.20+

No external libraries required. Everything is implemented from scratch.

## Algorithms

| Algorithm | Type | Time Complexity | Best For |
|-----------|------|-----------------|----------|
| **Huffman** | Entropy coding | O(n + k log k) | General text |
| **LZ77** | Sliding window | Near-linear (bounded hash chain) | Repetitive patterns |
| **DEFLATE** | LZ77 + Huffman | LZ77 tokenization + block Huffman | General purpose (ZIP/PNG-style) |
| **RLE** | Run-length | O(n) | Highly repetitive data (e.g. zeros) |
| **LZW** | Dictionary | O(n) average | GIF/TIFF-style streams |

## CLI Reference

```
compressor <command> [options]

Commands:
  compress    Compress a file
  decompress  Decompress a file
  benchmark   Run benchmark suite across a dataset directory
  compare     Compare algorithms on a single file

Options:
  -a <algo>            Algorithm: huffman, lz77, deflate, rle, lzw
  -l <1-9>             Compression level (default: 6)
  -o <path>            Output file path
  -d <dir>             Dataset directory for benchmarks
  --threads N          Thread count for DEFLATE blocks (default: 1)
  --window-size N      LZ77/DEFLATE window size in bytes (default: 32768)
  --warmup N           Benchmark warmup iterations (default: 2)
  --iterations N       Benchmark measurement iterations (default: 5)
  --all-algorithms     Benchmark all 5 algorithms
  --visual             Generate HTML report (compare command)
  --verbose            Verbose output
  --help, -h           Show help
```

### Examples

```bash
# Compress with Huffman at level 9
./build/compressor compress data.bin -o data.huf -a huffman -l 9

# Multi-threaded DEFLATE
./build/compressor compress bigfile.dat -o bigfile.cmp -a deflate --threads 4

# Benchmark only text files with 10 measurement iterations
./build/compressor benchmark -d benchmarks/datasets --text --all-algorithms --iterations 10

# Compare algorithms on a single file with HTML output
./build/compressor compare myfile.txt -a huffman,lz77,deflate --visual -o report.html
```

## Benchmark Methodology

Each file/algorithm combination runs through:

1. **Warmup** (default 2 iterations) -- primes CPU caches and frequency scaling
2. **Measurement** (default 5 iterations) -- timed compress + decompress
3. **Reporting** -- median of measurements (resistant to outliers)

Metrics collected per run:

| Metric | How |
|--------|-----|
| Compression ratio | original_size / compressed_size |
| Compress speed (MB/s) | original_size / compress_time |
| Decompress speed (MB/s) | original_size / decompress_time |
| Peak memory delta | current RSS before vs after operation |
| CPU utilization % | (user + system CPU time) / wall time |
| Token stats | LZ77/DEFLATE: match count, literal count |

## Included Dataset

14 files across 4 categories in `benchmarks/datasets/`:

```
text/         book_excerpt.txt, lorem.txt, logs.log, source_sample.cpp
binary/       zeros_64k.bin, random_32k.bin, repeated_payload.bin
structured/   data.csv, data.json, data.xml, dump.sql
synthetic/    repeated.txt, patterns.txt, worst_case.bin
```

## Library API

### One-shot

```cpp
#include "compress/compress.h"

compress::Options opts;
opts.algo = compress::Algorithm::DEFLATE;
opts.compression_level = 6;

auto compressed = compress::compress(data, opts);
auto restored   = compress::decompress(compressed, compress::Algorithm::DEFLATE);
```

### Streaming

```cpp
compress::Compressor comp(opts);
comp.write(chunk1.data(), chunk1.size());
comp.write(chunk2.data(), chunk2.size());
auto result = comp.finish();
```

### Benchmark API

```cpp
#include "compress/benchmark.h"

benchmark::Suite suite;
suite.add_file("mydata.bin", "binary");
suite.add_algorithm(compress::Algorithm::DEFLATE);
suite.add_algorithm(compress::Algorithm::LZ77);

benchmark::RunConfig config;
config.warmup_iterations = 3;
config.measure_iterations = 10;
suite.set_config(config);

suite.run();
suite.generate_report("html", "report.html");
```

## Build Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_TESTING` | ON | Build test executables |
| `ENABLE_PGO` | OFF | Profile-guided optimization (requires prior training run) |
| `ENABLE_NATIVE_OPT` | OFF | `-march=native` for host-specific SIMD |
| `USE_CATCH2` | OFF | Use Catch2 test framework if installed |
| `USE_MATPLOTLIB_CPP` | OFF | Enable matplotlib-cpp visualization |

## Container Format

Compressed files use a self-describing container:

```
[magic: 4B "CMP1"] [version: 1B] [algorithm: 1B] [flags: 2B]
[window_size: 4B] [compression_level: 4B] [original_size: 8B]
[crc32: 4B] [payload_size: 8B] [payload...]
```

CRC32 is computed over the original data and verified on decompression.

## Project Layout

```
compression-bench/
  include/compress/       Public API headers
  src/
    algorithms/           Huffman, LZ77, DEFLATE, RLE, LZW
    core/                 BitStream, Buffer, CRC32, Format, Hash, SIMD
    benchmark/            Suite, Metrics, Visualizer, Dataset
    utils/                CLI parser, Timer, Memory
    main.cpp              CLI entry point
    compress.cpp          Algorithm dispatch
  tests/                  Correctness + edge case tests
  benchmarks/datasets/    Benchmark input corpus
  docs/                   Algorithm & performance notes
  .github/workflows/      CI (build + test + benchmark smoke)
```

## Notes

- DEFLATE is a custom block-framed implementation inspired by the DEFLATE concept (stored / fixed Huffman / dynamic Huffman blocks), not RFC 1951 wire-compatible.
- AVX2 SIMD acceleration is used for LZ77 byte match extension when compiled with `-march=native` or on AVX2-capable targets.
- Benchmark results are only as stable as the system they run on. For publication-quality numbers, pin CPU frequency and isolate cores.
