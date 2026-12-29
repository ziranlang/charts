# Choosing a chart series on click

Run `./ziran run modules/charts/benchmarks/focus-select.ts` from the SDK root.
Each native ZX sample resolves 1,024 selections among 128 series. The input
alternates explicit item IDs and axis clicks across four rows, switching series
every 16 selections. Each sample checks every result outside the timed section.
Each run discards one warmup and reports the median of seven samples.

| Implementation in run order | Median (ms) | Digest |
| --- | ---: | ---: |
| Scan in display order | 37 | -980082688 |
| Check the active series first | 2 | -980082688 |
| Check the active series first | 2 | -980082688 |
| Scan in display order | 36 | -980082688 |

The active series still has to match the requested ID, contain the row and be
visible. If it fails those checks, the search resumes in display order. The
roughly 18× gain applies to series selection with this degree of reuse. It
excludes pointer hit testing, browser focus and chart redraw. The optimized
sample is close to the clock's millisecond resolution.
