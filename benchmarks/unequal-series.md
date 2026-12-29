# Line series of unequal lengths

Run `./ziran run modules/charts/benchmarks/unequal-series.ts` from the SDK root.
The native ZX benchmark builds a scene with a 4,096-point history and 128
comparison lines of eight points each. All lines are visible on one point axis
with fixed y limits. Axis drawing, marks, and painting are excluded.

Each run discards one warmup and reports the median of nine scene builds.
Outside the timer, the benchmark checks the number of paths and the point count
of each path and computes a digest over all path commands.

The original image used charts `f6de870` with the same benchmark. The updated
renderer sizes stack arrays to each group's longest series and draws ordinary
line segments directly from the source coordinates.

| Native ZX image in run order | Median (ms) | Path digest |
| --- | ---: | ---: |
| Original | 99 | 1567871047 |
| Updated | 18 | 1567871047 |
| Updated | 19 | 1567871047 |
| Original | 99 | 1567871047 |
