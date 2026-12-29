# Filled line scene construction

Run `./ziran run modules/charts/benchmarks/line-paths.ts` from the SDK root.
The benchmark builds both paths of a 4,096-row linear area chart with marks
and axes hidden. The gapped input omits every fourth value. Each run warms up
once, times seven scene builds and checks both path strings outside the timer.
Painting and pointer handling are excluded.

The original image uses charts `2dc3d30` with the same benchmark. The updated
renderer reuses each filled run's upper edge for the line when no line or area
click handler needs separate geometry and the baseline is valid.

| Native ZX image in run order | Continuous median (ms) | Gapped median (ms) |
| --- | ---: | ---: |
| Original | 31 | 25 |
| Updated | 20 | 18 |
| Updated | 21 | 18 |
| Original | 31 | 25 |

The combined path digests matched in all four runs, `1087865778` for continuous
and `-1363336164` for gapped data.
