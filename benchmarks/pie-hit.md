# Pie scene and slice selection

Run `./ziran run modules/charts/benchmarks/pie-hit.ts` from the SDK root.
Each sample builds a native ZX scene for a 1,024-slice ring and sends 256
clicks through the SVG handler. The points lie midway through known sectors
at radius 100, in a permuted order. The timer includes geometry, SVG node
creation, hit data and callbacks. It excludes painting, event generation and
checking every returned source row. Each run discards one warmup and reports
the median of seven samples.

The baseline uses the reverse scan from charts `68f776b`. Both images use a
zero origin when the headless runner has no window bounds. The indexed image
orders hit records by sector angle and checks the candidate and its neighbors
with the original ring, padding and corner tests.

| Native ZX image in run order | Median (ms) | Digest |
| --- | ---: | ---: |
| Reverse scan | 57 | -1037194112 |
| Angular index | 15 | -1037194112 |
| Angular index | 15 | -1037194112 |
| Reverse scan | 55 | -1037194112 |
