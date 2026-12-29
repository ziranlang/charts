# Charts

Charts implemented in portable C and compiled to ZX, backed by CSS and the SVG renderer. Import `BarChart`
from `ziran/charts/bars`, `ValueChart` from `ziran/charts/values`, or `LineChart`
from `ziran/charts/lines`. Geometry and series helpers have no UI dependency.

Chart surfaces, borders and axis labels use the host theme's `--mui-surface`,
`--mui-divider` and `--mui-text-secondary` tokens, so charts follow light and
dark themes.

`ValueChart.slots` accepts a number or a function returning the current slot
count. Use a function when a control changes the chart's date range so point
positions and daily averages follow the selected range.

All three chart types show point labels on hover. Value charts choose the nearest
point, weighting horizontal distance more strongly for scatter plots and using
individual bar centers for grouped bars. Line charts inspect points and line
segments within 14 pixels. Distributions include zero-valued slots.

Tapping a point selects the nearest mark by its plot coordinates. Activating a
point with the keyboard or a screen reader selects that exact point. Both pin
its label. Escape or an outside press dismisses it. Leaving a chart clears
transient hover labels while preserving pinned labels. Hover does not change
the app's selected point or write preferences. Line-chart arrow keys, Home/End
and accessible activation retain their existing selection behavior.

Labels use the shared `ui/tooltip` component: noninteractive manual HTML popovers
with `role="tooltip"`, sized and positioned through measured bounds. They stay
inside the chart and viewport without intercepting pointer input or taking
keyboard focus. Content remains ordinary wrapping text, including Unicode.
Repeated movement over the same point skips an unchanged view refresh. None of
this adds a service or instructions to headless programs.

## Candlestick charts

`CandleChart` from `ziran/charts/candles` renders OHLC series: one candle per
row with a body from `open` to `close` and a wick across `low`/`high`, ordered
along a time axis labelled by the first and last `time` values. An optional
`volume` bar renders under each candle, and `up`/`down` override the default
rising and falling colours. Rows keep the shared `Candle` shape (`time`,
`open`, `high`, `low`, `close`, optional `volume`).

Interaction mirrors the other charts: hover inspects the nearest candle and
shows its OHLC values through the shared tooltip, tapping selects the nearest
candle by its plot coordinates, keyboard activation selects that exact candle,
and Escape or an outside press dismisses the label. Selection uses the same
`SeriesSelection` values as the line charts, so one `selected`/`onSelect` pair
can drive a candlestick chart and its table views together.

## Imperative time-series charts

`ziran/charts/lightweight-charts` provides `createChart` and `createSeriesMarkers`
for line, baseline, candlestick and histogram series. Pass ascending, unique
ISO date strings or UTC seconds to `setData`. The panes share a timeline,
including whitespace rows, with independent price ranges. An empty
`priceScaleId` creates an overlay scale within a pane.

The chart owns an SVG inside the supplied element. Set the container dimensions
for `autoSize` or pass `width` and `height`. Time coordinates are relative to the
plot, and price coordinates are relative to the series' pane. Pointer movement,
clicks, wheel zoom and drag panning use the same scales. Call `chart.remove()`
when the view unmounts to detach the input and resize listeners and the SVG.

## MUI X Charts

`ziran/charts/x-charts` exports `BarChart`, `LineChart`, `PieChart`,
`ScatterChart` and `RadarChart`. Use `ChartsContainer` with `BarPlot`,
`LinePlot` and `AreaPlot` to combine series. Set `xAxisId` or `yAxisId` on a
series to select a named axis and `label` on the axis to give it a title.

Set `scaleType: "log"` on either numeric axis for a positive base-10 scale.
Use original values for `min`, `max`, `tickInterval` arrays and `valueFormatter`.
Automatic bounds round outward to powers of ten. `domainLimit: "strict"` keeps
exact bounds. Nonpositive coordinates leave gaps, and nonpositive bounds make
the axis invalid. Bars and areas default to the lower bound. Automatic bar axes
leave a decade below a minimum that is itself a power of ten.

Use an axis `colorMap` to color bars and marks. A continuous map accepts
`min`, `max` and `color` as two CSS colors or a function of the normalized
value. The portable chart code follows the sequential scales in MUI X Charts
9.20.0 and D3. It uses the SDK's CSS keyword values and interpolates RGB and
alpha before rounding, so the same chart works without a host CSS parser.
Use hex, named colors, `transparent`, `rgb()` or `rgba()` endpoints. Set a chart
`id` to identify its SVG layer. Numeric line and area plots share SVG gradients.
Piecewise maps make a sharp transition at each threshold.

```tsx
<LineChart id="temperature" width={500} height={300}
  yAxis={[{ min: 0, max: 40, colorMap: {
    type: "continuous", min: 0, max: 40, color: ["#2356ab", "#ef4223"]
  } }]}
  series={[{ data: [8, 14, 32, 27], area: true }]} />
```

Scatter `colorAxisId` and `sizeAxisId` select independent `zAxis` entries.
A continuous `sizeMap` accepts a pair of sizes and a `sqrt` (default), `linear`
or `log` interpolator, or a custom `size` function. The selected axis column
has priority over the point's `sizeValue` or `colorValue`.

Set `innerRadius` on a pie series for a ring. For bubbles, set `radius` on each
scatter point in SVG units. Omit it to use the series `markerSize` (default 4).
`z` stays independent. Nonpositive or nonfinite radii hide only the mark.
`line: true` connects adjacent finite points in input order, breaking at invalid
coordinates. Supply a separate series with computed endpoints for a trend.
Both series contribute to the axis ranges.

```tsx
<ScatterChart series={[
  { data: [{ x: 1, y: 3, radius: 6 }, { x: 2, y: 5, radius: 10 }] },
  { line: true, markerSize: 0, data: [{ x: 1, y: 3 }, { x: 2, y: 5 }] }
]} />
```

A radar
names its `radar` metrics and fills every second band of its grid, which
`divisions` counts, `shape` rounds and `stripeColor` recolors or clears. The
SDK compares supported behavior against `@mui/x-charts` 9.20.0.
