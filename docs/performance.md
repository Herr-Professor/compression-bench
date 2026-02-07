# Performance Notes

## CPU and Data Path

- SIMD (`AVX2`) used in byte-match extension for LZ77 match length checks
- Hash-chain candidate limits scale with compression level
- Bitstream writer/reader uses compact bit packing to reduce overhead

## Parallelism

- DEFLATE block compression can run with `--threads N`
- Blocks are independent and recombined in order

## Memory

- Huffman tree node allocation uses pooled storage
- Benchmark tracks peak RSS across runs

## Build Tuning

- `-O3` for release performance
- Optional `-march=native`
- Optional PGO flags via `-DENABLE_PGO=ON`
