# Formatted pie labels

Run `./ziran run modules/charts/benchmarks/pie-labels.ts` from the SDK root.
The native ZX benchmark builds a 1,024-slice pie with default number formatting.
Each run discards one warmup and times nine scene builds. It checks all 1,024
labels and their order outside the timer. Painting and pointer events are excluded.

The original image uses charts `36dfe88` with the same benchmark and test entry.
The updated renderer formats values directly when no callback needs a processed
slice record. Both images use the default input order with all slices visible.

| Native ZX image in run order | Median (ms) |
| --- | ---: |
| Original | 16 |
| Updated | 12 |
| Updated | 13 |
| Original | 14 |
