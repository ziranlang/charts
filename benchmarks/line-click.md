# Picking rows on a symmetric log axis

Run `./ziran run modules/charts/benchmarks/line-click.ts` from the SDK root.
One native ZX sample builds an 8,193-row line scene and dispatches 256 clicks
to its path. Nine observations are connected across nulls so the test spends
little time checking the stroke. The timer includes scene construction,
hit testing, inversion, nearest-row lookup and callback collection. The test
checks every returned source index after timing and reports the median of
seven samples following a warmup.

The baseline scanned all rows on every click. The updated handler shares the
axis picker, which checks ordering on first use and searches ordered rows by
binary search. Unordered rows still use the scan. Both images used the same
symlog projection and input events.

| Native image in run order | Median (ms) | Index digest |
| --- | ---: | ---: |
| Scan | 104 | -582138834 |
| Indexed | 10 | -582138834 |
| Indexed | 10 | -582138834 |
| Scan | 108 | -582138834 |

The speedup applies to repeated selections on this sparse line. A dense stroke
can spend more time in geometric hit testing. These timings exclude painting.
