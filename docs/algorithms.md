# Algorithms

## Huffman Coding

- Frequency table over byte alphabet
- Min-heap tree construction
- Variable-length prefix codes
- Bit-packed output stream
- Rebuild tree from serialized frequency metadata

## LZ77

- Sliding window (`4KB` to `32KB`)
- Hash-chain candidate index for fast matching
- Lazy match optimization
- Tuple representation: `(offset, length, literal)` semantics

## DEFLATE-style Hybrid

- Block pipeline: tokenize via LZ77, entropy-code via Huffman
- Block types:
  - stored (raw)
  - fixed Huffman
  - dynamic Huffman
- Per-block type selection by encoded-size heuristic

## RLE

- PackBits-like control bytes
- Literal spans + run spans
- Useful baseline for repetitive input

## LZW

- Dynamic dictionary
- Variable code width
- CLEAR/END control codes
- Adaptive dictionary reset when max size reached
