# Axis tick rendering

Run `./ziran run modules/charts/benchmarks/axis-ticks.ts` from the SDK root.
The native ZX benchmark builds a line chart scene with 1,024 evenly spaced
categories and no data marks. Each run checks tick positions and label counts
outside the timer. Each entry is the median of seven trials after one warmup.
The same harness ran against the original renderer and the renderer that shares
label CSS within one axis and formats translations along a single dimension.

| ZX image in run order | Ticks only (ms) | Ticks with styled labels (ms) |
| --- | ---: | ---: |
| Original | 4 | 13 |
| Updated | 3 | 5 |
| Updated | 3 | 5 |
| Original | 4 | 12 |

These timings include scene construction and exclude painting.
