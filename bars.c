#include "view.h"

#include <math.h>
#include <stdlib.h>

static double cell_width(double width, size_t count, size_t index) {
  return floor((index + 1) * width / count) - floor(index * width / count);
}

static ZxValue bar_label(ZxRuntime *r, ZxValue labels, ZxValue values, size_t index) {
  return chart_text_join(r, chart_at(labels, index), ": ", chart_at(values, index));
}

static ZxValue bar_click(ZxRuntime *r, ZxValue self, const ZxValue *args,
                         size_t count) {
  (void)args;
  (void)count;
  const ZxValue *capture = self.heap->items;
  return zx_boolean(
      chart_inspect(r, capture[0], capture[1], zx_utf8(r, ""), capture[2].number, 1));
}

static ZxValue bar_hover(ZxRuntime *r, ZxValue self, const ZxValue *args,
                         size_t count) {
  const ZxValue *capture = self.heap->items;
  if (!count || chart_is(chart_get(r, args[0], "pointerType"), "touch") ||
      zx_truth(chart_get(r, chart_inspection(r, capture[0], capture[1]), "pinned"))) {
    return zx_boolean(0);
  }
  ZxValue box = chart_bounds(r, capture[2]);
  double length = capture[3].number;
  if (box.type != ZX_OBJECT || length <= 0) {
    return zx_boolean(0);
  }
  double offset = chart_number(r, args[0], "clientX") - chart_number(r, box, "x");
  double index = floor(offset * length / fmax(1, chart_number(r, box, "width")));
  index = fmax(0, fmin(length - 1, index));
  return zx_boolean(chart_inspect(r, capture[0], capture[1], zx_utf8(r, ""), index, 0));
}

typedef struct {
  ChartView view;
  ZxValue id, values, labels, color, colors;
  double width, height, maximum;
  size_t picked;
} BarPlot;

static ZxValue bar_column(ZxRuntime *r, BarPlot plot, size_t index) {
  ZxValue label = bar_label(r, plot.labels, plot.values, index);
  double value = chart_at(plot.values, index).number;
  double width = cell_width(plot.width, chart_count(plot.values), index);
  double height = value > 0 ? fmax(1, floor(value * plot.height / plot.maximum)) : 3;
  ZxValue color =
      plot.colors.type == ZX_ARRAY ? chart_at(plot.colors, index) : plot.color;
  if (value <= 0) {
    color = zx_utf8(r, "#dedede");
  }
  ZxUiProperty column[] = {{"className", zx_utf8(r, "bar-column")},
                           {"aria-label", label},
                           {"width", zx_number(fmax(2, width - 6))},
                           {"height", zx_number(height)},
                           {"bg", color}};
  ZxValue bar = zx_ui_element(r, "div", column, CHART_COUNT(column), NULL, 0);
  ZxValue captures[] = {plot.view.state, plot.id, zx_number(index)};
  ZxUiProperty slot[] = {
      {"id", chart_point_id(r, plot.id, index)},
      {"className", zx_utf8(r, "bar-slot")},
      {"role", zx_utf8(r, "button")},
      {"tabIndex", zx_number(0)},
      {"aria-label", label},
      {"aria-describedby",
       plot.picked == index ? chart_id(r, plot.id, "-tooltip") : zx_void()},
      {"width", zx_number(width)},
      {"height", zx_number(plot.height)},
      {"onClick", zx_native_closure(r, bar_click, captures, CHART_COUNT(captures))}};
  return zx_ui_element(r, "div", slot, CHART_COUNT(slot), &bar, 1);
}

static ZxValue bar_plot(ZxRuntime *r, BarPlot plot) {
  size_t length = chart_count(plot.values);
  ZxValue *columns = chart_allocate(length, sizeof(*columns));
  for (size_t i = 0; i < length; i++) {
    columns[i] = bar_column(r, plot, i);
  }
  ZxValue id = chart_id(r, plot.id, "-plot");
  ZxValue captures[] = {plot.view.state, plot.id, id, zx_number(length)};
  ZxUiProperty props[] = {{"id", id},
                          {"className", zx_utf8(r, "bar-plot")},
                          {"width", zx_number(plot.width)},
                          {"height", zx_number(plot.height)},
                          {"onPointerMove", zx_native_closure(r, bar_hover, captures,
                                                              CHART_COUNT(captures))},
                          {"onPointerLeave", chart_leave(r, plot.view)}};
  ZxValue bars = zx_ui_element(r, "div", props, CHART_COUNT(props), columns, length);
  free(columns);
  return bars;
}

static ZxValue bar_scale(ZxRuntime *r, double maximum, double height) {
  ZxUiProperty props[] = {{"className", zx_utf8(r, "bar-scale")},
                          {"height", zx_number(height)}};
  ZxValue children[] = {chart_paragraph(r, zx_number(maximum)),
                        chart_div(r, "bar-scale-space", NULL, 0),
                        chart_paragraph(r, zx_number(0))};
  return zx_ui_element(r, "div", props, CHART_COUNT(props), children,
                       CHART_COUNT(children));
}

static ZxValue bar_labels(ZxRuntime *r, ZxValue labels, double width) {
  size_t length = chart_count(labels);
  ZxValue *children = chart_allocate(length, sizeof(*children));
  for (size_t i = 0; i < length; i++) {
    ZxValue text = chart_paragraph(r, chart_at(labels, i));
    ZxUiProperty props[] = {{"className", zx_utf8(r, "bar-label")},
                            {"width", zx_number(cell_width(width, length, i))}};
    children[i] = zx_ui_element(r, "div", props, CHART_COUNT(props), &text, 1);
  }
  ZxUiProperty props[] = {{"className", zx_utf8(r, "bar-labels")},
                          {"width", zx_number(width)}};
  ZxValue result = zx_ui_element(r, "div", props, CHART_COUNT(props), children, length);
  free(children);
  return result;
}

ZxValue chart_render_bars(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  (void)args;
  (void)count;
  ChartView view = chart_view(self);

  enum { VALUES, LABELS, TICKS, COLOR, COLORS, ROW, TOOLTIP, BASELINE, NAMES, COUNT };

  ZxValue held[COUNT] = {0};
  ZxRoots guard = {r->roots, held, COUNT};
  r->roots = &guard;
  held[VALUES] = chart_value(r, view.props, "values");
  held[LABELS] = chart_value(r, view.props, "labels");
  held[TICKS] = chart_value(r, view.props, "ticks");
  held[COLOR] = chart_value(r, view.props, "color");
  held[COLORS] = chart_value(r, view.props, "colors");
  double width = fmax(0, floor(chart_value(r, view.props, "width").number) - 52);
  ZxValue height_value = chart_get(r, view.props, "height");
  double height = height_value.type == ZX_NUMBER ? height_value.number : 100;
  size_t length = chart_count(held[VALUES]);
  ZxValue maximum_value = chart_value(r, view.props, "maximum");
  double maximum = 1;
  if (maximum_value.type == ZX_NUMBER) {
    maximum = fmax(1, maximum_value.number);
  } else {
    for (size_t i = 0; i < length; i++) {
      maximum = fmax(maximum, chart_at(held[VALUES], i).number);
    }
  }
  ZxValue id = chart_get(r, view.props, "id");
  size_t picked =
      chart_slot(chart_number(r, chart_inspection(r, view.state, id), "index"), length);
  BarPlot plot = {view,         id,    held[VALUES], held[LABELS], held[COLOR],
                  held[COLORS], width, height,       maximum,      picked};
  ZxValue row[] = {bar_scale(r, maximum, height), bar_plot(r, plot)};
  held[ROW] = chart_div(r, "bar-plot-row", row, CHART_COUNT(row));
  ZxUiProperty base[] = {{"className", zx_utf8(r, "bar-baseline")},
                         {"width", zx_number(width)}};
  held[BASELINE] = zx_ui_element(r, "div", base, CHART_COUNT(base), NULL, 0);
  held[NAMES] =
      bar_labels(r, held[TICKS].type == ZX_ARRAY ? held[TICKS] : held[LABELS], width);
  ZxValue tooltip = zx_utf8(r, "");
  ChartCoordinate point = {0, 0};
  if (picked < length) {
    tooltip = bar_label(r, held[LABELS], held[VALUES], picked);
    point = (ChartCoordinate){
        width * (picked + 0.5) / length,
        height - floor(chart_at(held[VALUES], picked).number * height / maximum)};
  }
  held[TOOLTIP] = chart_tooltip(r, view, tooltip, point);
  ZxValue children = zx_array(r, held + ROW, COUNT - ROW);
  r->roots = guard.parent;
  return children;
}
