# Benchmark Methodology

## Metrics

- Compression ratio: `original_size / compressed_size`
- Compression speed: MB/s
- Decompression speed: MB/s
- Peak memory usage (RSS)
- CPU usage estimate
- Token/literal/match counts for LZ77-derived encoders

## Dataset Categories

- text
- structured
- synthetic
- binary

## Reports

- Terminal table + ASCII bar chart
- HTML interactive charts (Chart.js)
- CSV export for external analysis

## Reproducibility

1. Build in release mode.
2. Run benchmark command against `benchmarks/datasets`.
3. Compare `benchmarks/results/report.csv` across commits.
