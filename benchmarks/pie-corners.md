# Rounded pie slices

Run `./ziran run modules/charts/benchmarks/pie-corners.ts` from the SDK root.
The native ZX benchmark builds 32 concentric rings of 32 padded slices each,
with four-pixel corners. It discards one warmup and reports the median of nine
scene builds. Counting segments and hashing every path are outside the timer.
The benchmark excludes painting and pointer events.

Both images implement rounded corners. The first uses the existing `ChartText`
array and join for each SVG path. The optimized version writes the same commands
and coordinates directly to one bounded buffer per slice. Charts `a0a1895`
lacked rounded corners, so it could not supply an equivalent baseline.

| Native ZX image in run order | Median (ms) | Path digest |
| --- | ---: | ---: |
| Initial rounded implementation | 25 | 1700751990 |
| Direct writer | 18 | 1700751990 |
| Direct writer | 18 | 1700751990 |
| Initial rounded implementation | 27 | 1700751990 |
