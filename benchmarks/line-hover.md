# Finding line marks on pointer movement

Run `./ziran run modules/charts/benchmarks/line-hover.ts` from the SDK root.
Each native ZX sample builds a 2,048-mark line scene and sends 512 permuted
pointer moves to its SVG handler. The coordinates come from the explicit axis
limits and input rows. Each move lands on a mark. The benchmark records the
row sent to the hover state setter and checks every result after timing.
It includes scene construction and dispatch, excluding painting, component
rerenders and input preparation. Each run discards one warmup and reports
the median of seven samples.

The initial implementation checked marks in reverse paint order for every
move. The optimized version checks horizontal ordering while collecting
visible marks. On ascending or descending series, binary search skips marks
beyond the maximum symbol extent. A reverse scan inside that window still
resolves overlaps in paint order. Unordered series retain the full scan.

| Native ZX image in run order | Median (ms) | Row digest |
| --- | ---: | ---: |
| Scan | 40 | 348801280 |
| Ordered | 12 | 348801280 |
| Ordered | 13 | 348801280 |
| Scan | 40 | 348801280 |

The measured speedup was 3.1–3.3×. A miss may also test strokes and areas,
which this mark lookup optimization does not accelerate.
