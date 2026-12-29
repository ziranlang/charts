# Announcing focused data rows

Run `./ziran run modules/charts/benchmarks/focus.ts` from the SDK root.
Each sample formats 128 permuted rows from a 4,096-row line chart dataset.
The timer includes the category and series formatters and collection of the
messages. After timing, the benchmark checks every message and hashes the text.
Each run discards one warmup and reports the median of seven samples.

The first implementation used `chart_at(x_dataset(dataset, config), row)`
for each field. That built both complete columns for each announcement.
The optimized implementation reads the category and series value directly
from the focused row. Both native ZX images used the same inputs and callbacks.

| Image in run order | Median (ms) | Digest |
| --- | ---: | ---: |
| Full columns | 157 | 1960614570 |
| Direct row | 1 | 1960614570 |
| Direct row | 1 | 1960614570 |
| Full columns | 175 | 1960614570 |

The direct run is near the clock's millisecond resolution. This measures
message generation only. It excludes key dispatch, chart redraw and speech.
