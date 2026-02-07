# Performance Analysis

## Observed Hotspots

1. LZ77 match search candidate traversal
2. Huffman tree/code generation for many small blocks
3. Bit-level decode loops (symbol-by-symbol reconstruction)

## Optimizations Applied

- Hash-chain indexing for candidate discovery (LZ77)
- Lazy matching to avoid suboptimal immediate matches
- AVX2-assisted match-length extension
- Threaded block compression in DEFLATE mode
- Pooled memory allocation for Huffman tree nodes

## Bottlenecks Remaining

- Dynamic Huffman headers have overhead on very small files
- Dictionary-heavy LZW paths can be hash-map bound
- Single-thread decode currently dominates for some workloads

## Future Work

- Add canonical-code decode lookup tables for faster symbol decode
- Add faster memory allocators for large benchmark batches
- Parallel decompression where block dependencies allow
- Integrate profile-guided training run in CI release workflow
