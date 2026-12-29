# Changelog

## Unreleased

- Position tooltips from the pointer or bar edge and honor custom root tags and attributes.
- Respect brush settings for tooltips and axis highlights during drags.
- Batch bars and scatter points into SVG paths while retaining individual hit targets.
- Group adjacent categories on either axis and center ordinal date ticks on year changes.
- Apply custom series processors to charts and initialize radar API refs.
- Plot signed values on symmetric log axes and pick points faster on ordered lines and areas.
- Show item and axis tooltips with formatted values, sorting, custom classes and controlled selections.
- Highlight line and radar series on hover, report line tooltip changes and select radar axes by click or keyboard.
- Style charts, axes and legends with sx and share a generated color palette across each draw.
- Click to focus a chart item, show its outline with focusItemOnClick and continue by keyboard. Hear formatted values and opt into Enter and Space activation.
- Update bar, pie and scatter highlights and tooltips on hover. Pick pie slices faster and limit scatter hit areas.
- Follow bar, line and scatter axes on hover, report clicked values and find rows faster on ordered axes.
- Show minor log ticks and SI labels. Use `baseline: "min"` for bars on a logarithmic axis.
- Round pie and ring corners, preserve padding across rings and select slices in either direction.
- Toggle bar and line series, keep strict steps within their data points and build unequal series faster.
- Toggle scatter, radar and pie legend entries and skip hidden points on visible-only scatter axes.
- Sort pie slices, hide individual rows and draw formatted pie labels faster.
- Highlight selected chart items or series, customize faded pie slices and build large bar charts faster.
- Handle line and area clicks, select radar metrics inside overlapping polygons and reuse filled line outlines.
- Customize axis classes, lines, ticks and labels, offset composed axes and draw dense tick labels faster.
- Skip bars outside the plot and compute rounded stack bounds once per category.
- Map chart colors and bubble sizes by category, threshold or continuous value, with gradient lines and areas.
- Build dense scatter plots and row-number axes faster.
- Map scatter datasets to points, color individual chart marks and adjust gaps between axes.
- Show loading and empty overlays on pie and radar charts, localize supported overlays and hide labels on narrow pie slices.
- Customize X Charts toolbars, legends and SVG children. Handle clicks on line and radar marks, scatter points and pie slices.
- Order large stacks faster while keeping tied series in input order.
- Plot positive values on logarithmic X Charts axes with matching ticks and grid lines.
- Set individual bubble radii, connect scatter points and overlay trend lines.
- Show pie, ring, scatter and bubble charts, and plot series against separate labeled axes.
- Show radar charts, whose grid, stripes and series areas follow the metrics of the `radar` prop.
- A line chart with a single value shows it in the middle instead of at the left edge.
- Pin `time 7639f7bc`, `ui b7a9c34d`.

- Align shared UI dependency revisions with the persistent floating surface API.
