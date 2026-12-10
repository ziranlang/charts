# Charts

Native C charts backed by CSS and the optional SVG renderer. Import `BarChart`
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
this adds a service or instructions to headless ZX programs.
