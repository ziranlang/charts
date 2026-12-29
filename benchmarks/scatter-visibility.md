# Visible scatter domains

Run `./ziran run modules/charts/benchmarks/scatter-visibility.ts` from the SDK root.
A 360 × 360 scatter plot has 17 visible points and a hidden history of 32,768
points. Both axes use `domainSeries="visible"` and strict limits. The native ZX
benchmark times 24 scene builds per sample, discards one warmup sample and
reports the median of nine. It checks every visible marker's position and the
marker count after each timed batch. Painting and legend interaction are excluded.

Both images implement the same visibility rules. Before optimization, the domain
pass read and validated all coordinates before deciding whether to extend each
axis. The optimized version skips that loop for a series excluded from both axes.
If either axis includes hidden data, its domain still uses those coordinates.

| Native ZX image in run order | Median per 24 builds (ms) |
| --- | ---: |
| Before | 252 |
| Optimized | 2 |
| Optimized | 1 |
| Before | 255 |

The optimized samples are near the timer's millisecond resolution. The gain
depends on the number of hidden points excluded from both domains.
