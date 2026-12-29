# Scatter point lookup

Run `./ziran run modules/charts/benchmarks/scatter-hit.ts` from the SDK root.
Each native ZX sample collects 4,096 projected points with radii from 3 to 5
on a regular 1,024 × 1,024 plot and makes 128 pointer queries. Half fall
outside the bounded hit areas. Timing includes index construction and lookup.
It excludes layout, painting, event dispatch and validation. Each run discards
one warmup per mode and reports the median of seven samples. Every selected
row and miss is checked after timing.

The baseline is the initial exhaustive implementation of the same nearest-point
behavior. Charts `955fc12` only handled direct mark clicks. The grid searches
outward from the pointer and stops once unseen cells cannot improve the pick.
The speedup depends on point distribution, bubble sizes and query count.

| Native ZX image in run order | Unbounded (ms) | Item radius (ms) | 5 px (ms) |
| --- | ---: | ---: | ---: |
| Exhaustive | 119 | 107 | 41 |
| Grid | 3 | 3 | 3 |
| Grid | 3 | 3 | 3 |
| Exhaustive | 84 | 89 | 41 |

All runs produced digest `780537024` for unbounded selection and `-1963081664`
for both bounded modes. `modules/charts/tests/scatter-hit.ts` independently
checks irregularly spaced bubbles against an exhaustive reference.
