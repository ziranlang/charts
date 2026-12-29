# Sharing a generated palette across pie slices

Run `./ziran run modules/charts/benchmarks/palette.ts` from the SDK root.
A native ZX sample constructs a 1,024-slice pie scene with a callback that
generates a 64-color RGB ramp in the default light mode. Timing includes
palette generation, layout and SVG node construction. It excludes painting,
input setup and validation. The benchmark checks every arc fill and hashes
the ordered colors. Each run discards one warmup and reports the median of
seven samples.

The first implementation called the palette function in `x_color` for each
slice. The optimized implementation calls it once in `x_palette` before
drawing. The plot and legend can share the result until the next render.
Both images ran the same benchmark with identical inputs.

| Native ZX image in run order | Median (ms) | Fill digest |
| --- | ---: | ---: |
| Per slice | 19 | 1523979488 |
| Per draw | 6 | 1523979488 |
| Per draw | 6 | 1523979488 |
| Per slice | 19 | 1523979488 |

This workload sped up about 3.2×. Static color arrays already avoid callback
work. Smaller charts and inexpensive callbacks will see less benefit.
