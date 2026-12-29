# Sorted axis tooltips

Run `./ziran run modules/charts/benchmarks/tooltips.ts` from the SDK root.
Each sample builds 48 tables at permuted indices in a 4,096-row dataset,
including the category, two series, formatting, marks and descending sort.
After timing, the benchmark checks every caption, label and sorted value.
Each run discards a warmup and reports the median of seven samples.

The baseline used `chart_at(x_dataset(dataset, config), row)` for each of
three fields. The direct version shares the keyboard reader `focus_value`
to fetch just the selected row. Both native ZX images used the same inputs.

| Image in run order | Median (ms) | Text digest |
| --- | ---: | ---: |
| Full columns | 77 | 455453926 |
| Direct row | 1 | 455453926 |
| Direct row | 2 | 455453926 |
| Full columns | 80 | 455453926 |

The direct timings approach the clock's millisecond resolution. This measures
building tooltip nodes only. Pointer handling, geometry, layout and painting
are outside the timer.
