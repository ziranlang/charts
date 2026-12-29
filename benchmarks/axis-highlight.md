# Highlighted lines on a shared timeline

Run `./ziran run modules/charts/benchmarks/axis-highlight.ts` from the SDK root.
The native ZX scene contains 192 short traces of 16 points each on a shared
8,192-value numeric timeline. The ninth sample is selected. The timer excludes
painting, input construction and validation. Each run discards one warmup and
reports the median of nine scene builds. The benchmark checks for one guide,
192 paths and 192 highlight markers and hashes path commands and transforms.

Both images implement controlled highlights. The initial implementation uses
the per-series numeric domain scan from charts `8284751`. The optimized version
scans each referenced numeric x-axis once per frame. This workload emphasizes
that repeated work by using many short lines on one long axis.

| Native ZX image in run order | Median (ms) | Digest |
| --- | ---: | ---: |
| Per series | 248 | -208845029 |
| Per axis | 14 | -208845029 |
| Per axis | 14 | -208845029 |
| Per series | 189 | -208845029 |
