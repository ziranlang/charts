# Clicks on a long numeric axis

Run `./ziran run modules/charts/benchmarks/axis-pick.ts` from the SDK root.
Each native ZX sample builds a line scene with a short series on an 8,192-row
numeric timeline. It sends 256 permuted clicks to the SVG handler and checks
each source index against the row used to generate the coordinate. Timing
includes scene and callback construction, axis preparation, lookup and click
payload delivery. It excludes painting, input generation and result checks.
Each run discards one warmup and reports the median of seven samples.

The initial implementation scans every axis value on each click, as in the
MUI 9.20.0 reference. Both images implement the new axis click callback.
The optimized image checks ordering once per draw and uses binary search on
ordered numeric data of at least 16 rows. Short and unordered axes still use
the scan. Repeated queries on a long ordered axis benefit most.

| Native ZX image in run order | Median (ms) | Digest |
| --- | ---: | ---: |
| Scan | 141 | 124868992 |
| Ordered | 2 | 124868992 |
| Ordered | 2 | 124868992 |
| Scan | 84 | 124868992 |
