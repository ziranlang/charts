# Bar chart scene construction

Run `./ziran run modules/charts/benchmarks/highlight-bars.ts` from the SDK root.
Each native ZX image builds 4,096 bars with hidden axes, first without a
selection and then with one highlighted bar and the others faded. After one
warmup, each run measures nine scene builds. The benchmark checks the count,
position, width, height and selected and faded states outside the timer.
It excludes painting and pointer handling.

Both images support controlled highlighting. The first computes baseline,
spacing and class names per bar. The optimized image shares these across a
series, reads each value once during placement and skips color mapping when
no scale or callback provides colors.

| Native ZX image in run order | Plain median (ms) | Selected median (ms) |
| --- | ---: | ---: |
| Before | 15 | 16 |
| Optimized | 11 | 12 |
| Optimized | 10 | 12 |
| Before | 16 | 16 |
