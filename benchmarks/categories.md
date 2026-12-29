# Category scale construction and placement

Run `./ziran run modules/charts/benchmarks/categories.ts` from the SDK root.
The benchmark constructs a reversed category scale and places four series of
16,384 rows on it. A weighted sum checks the positions against an independent
formula after each trial. Timings exclude data generation and validation.

The baseline was charts `a068583` with the same harness calling the original
row placement expression `x_band_place(scale, u_at(data, i))` in place of
`x_category_row(&scale, data, i)`. The measured ZX images ran in the order
below on the same host. Each entry is the median of seven trials after warmup.

| Image | Band (ms) | Point (ms) |
| --- | ---: | ---: |
| Original | 27 | 28 |
| Direct row placement | 9 | 9 |
| Direct row placement | 8 | 9 |
| Original | 27 | 27 |

This measures the shared axis work. SVG construction and painting are excluded.
