#include "view.h"

#include <math.h>
#include <stdlib.h>

static double cell_width(double width, size_t count, size_t index) {
  return floor((index + 1) * width / count) - floor(index * width / count);
}

static zx_value bar_label(zx_value labels, zx_value values, size_t index) {
  return chart_text_join(chart_at(labels, index), ": ", chart_at(values, index));
}

static zx_value bar_click(zx_value self, zx_value args) {
  (void)args;
  return zxv_boolean(chart_inspect(u_at(self, 0), u_at(self, 1), zxv_string(""),
                                   u_value_number(u_at(self, 2)), 1));
}

static zx_value bar_hover(zx_value self, zx_value args) {
  if (!chart_count(args) ||
      chart_is(chart_get(u_at(args, 0), "pointerType"), "touch") ||
      zxv_truth(chart_get(chart_inspection(u_at(self, 0), u_at(self, 1)), "pinned"))) {
    return zxv_boolean(0);
  }
  zx_value box = chart_bounds(u_at(self, 2));
  double length = u_value_number(u_at(self, 3));
  if (!u_is_object(box) || length <= 0) {
    return zxv_boolean(0);
  }
  double offset = chart_number(u_at(args, 0), "clientX") - chart_number(box, "x");
  double index = floor(offset * length / chart_max(1, chart_number(box, "width")));
  index = chart_max(0, chart_min(length - 1, index));
  return zxv_boolean(
      chart_inspect(u_at(self, 0), u_at(self, 1), zxv_string(""), index, 0));
}

typedef struct {
  ChartView view;
  zx_value id, values, labels, color, colors;
  double width, height, maximum;
  size_t picked;
} BarPlot;

static zx_value bar_column(BarPlot plot, size_t index) {
  zx_value label = bar_label(plot.labels, plot.values, index);
  double value = u_value_number(chart_at(plot.values, index));
  double width = cell_width(plot.width, chart_count(plot.values), index);
  double height =
      value > 0 ? chart_max(1, floor(value * plot.height / plot.maximum)) : 3;
  zx_value color =
      zxv_is_array(plot.colors) ? chart_at(plot.colors, index) : plot.color;
  if (value <= 0) {
    color = zxv_string("#dedede");
  }
  ChartProperty column[] = {{"className", zxv_string("bar-column")},
                            {"aria-label", label},
                            {"width", zxv_number(chart_max(2, width - 6))},
                            {"height", zxv_number(height)},
                            {"bg", color}};
  zx_value bar = chart_element("div", column, CHART_COUNT(column), NULL, 0);
  zx_value captures[] = {plot.view.state, plot.id, zxv_number(index)};
  ChartProperty slot[] = {
      {"id", chart_point_id(plot.id, index)},
      {"className", zxv_string("bar-slot")},
      {"role", zxv_string("button")},
      {"tabIndex", zxv_number(0)},
      {"aria-label", label},
      {"aria-describedby",
       plot.picked == index ? chart_id(plot.id, "-tooltip") : zxv_undefined()},
      {"width", zxv_number(width)},
      {"height", zxv_number(plot.height)},
      {"onClick", zxv_bind(bar_click, u_array(captures, CHART_COUNT(captures)))}};
  return chart_element("div", slot, CHART_COUNT(slot), &bar, 1);
}

static zx_value bar_plot(BarPlot plot) {
  size_t length = chart_count(plot.values);
  zx_value *columns = chart_allocate(length, sizeof(*columns));
  for (size_t i = 0; i < length; i++) {
    columns[i] = bar_column(plot, i);
  }
  zx_value id = chart_id(plot.id, "-plot");
  zx_value captures[] = {plot.view.state, plot.id, id, zxv_number(length)};
  ChartProperty props[] = {
      {"id", id},
      {"className", zxv_string("bar-plot")},
      {"width", zxv_number(plot.width)},
      {"height", zxv_number(plot.height)},
      {"onPointerMove", zxv_bind(bar_hover, u_array(captures, CHART_COUNT(captures)))},
      {"onPointerLeave", chart_leave(plot.view)}};
  zx_value bars = chart_element("div", props, CHART_COUNT(props), columns, length);
  free(columns);
  return bars;
}

static zx_value bar_scale(double maximum, double height) {
  ChartProperty props[] = {{"className", zxv_string("bar-scale")},
                           {"height", zxv_number(height)}};
  zx_value children[] = {chart_paragraph(zxv_number(maximum)),
                         chart_div("bar-scale-space", NULL, 0),
                         chart_paragraph(zxv_number(0))};
  return chart_element("div", props, CHART_COUNT(props), children,
                       CHART_COUNT(children));
}

static zx_value bar_labels(zx_value labels, double width) {
  size_t length = chart_count(labels);
  zx_value *children = chart_allocate(length, sizeof(*children));
  for (size_t i = 0; i < length; i++) {
    zx_value text = chart_paragraph(chart_at(labels, i));
    ChartProperty props[] = {{"className", zxv_string("bar-label")},
                             {"width", zxv_number(cell_width(width, length, i))}};
    children[i] = chart_element("div", props, CHART_COUNT(props), &text, 1);
  }
  ChartProperty props[] = {{"className", zxv_string("bar-labels")},
                           {"width", zxv_number(width)}};
  zx_value result = chart_element("div", props, CHART_COUNT(props), children, length);
  free(children);
  return result;
}

static zx_value chart_render_bars(zx_value self, zx_value args) {
  (void)args;
  ChartView view = chart_view(self);

  enum { VALUES, LABELS, TICKS, COLOR, COLORS, ROW, TOOLTIP, BASELINE, NAMES, COUNT };

  zx_value held[COUNT];
  for (size_t i = 0; i < COUNT; i++) {
    held[i] = zxv_undefined();
  }
  held[VALUES] = chart_value(view.props, "values");
  held[LABELS] = chart_value(view.props, "labels");
  held[TICKS] = chart_value(view.props, "ticks");
  held[COLOR] = chart_value(view.props, "color");
  held[COLORS] = chart_value(view.props, "colors");
  double width =
      chart_max(0, floor(u_value_number(chart_value(view.props, "width"))) - 52);
  zx_value height_value = chart_get(view.props, "height");
  double height = zxv_is_number(height_value) ? u_value_number(height_value) : 100;
  size_t length = chart_count(held[VALUES]);
  zx_value maximum_value = chart_value(view.props, "maximum");
  double maximum = 1;
  if (zxv_is_number(maximum_value)) {
    maximum = chart_max(1, u_value_number(maximum_value));
  } else {
    for (size_t i = 0; i < length; i++) {
      maximum = chart_max(maximum, u_value_number(chart_at(held[VALUES], i)));
    }
  }
  zx_value id = chart_get(view.props, "id");
  size_t picked =
      chart_slot(chart_number(chart_inspection(view.state, id), "index"), length);
  BarPlot plot = {view,         id,    held[VALUES], held[LABELS], held[COLOR],
                  held[COLORS], width, height,       maximum,      picked};
  zx_value row[] = {bar_scale(maximum, height), bar_plot(plot)};
  held[ROW] = chart_div("bar-plot-row", row, CHART_COUNT(row));
  ChartProperty base[] = {{"className", zxv_string("bar-baseline")},
                          {"width", zxv_number(width)}};
  held[BASELINE] = chart_element("div", base, CHART_COUNT(base), NULL, 0);
  held[NAMES] =
      bar_labels(zxv_is_array(held[TICKS]) ? held[TICKS] : held[LABELS], width);
  zx_value tooltip = zxv_string("");
  ChartCoordinate point = {0, 0};
  if (picked < length) {
    tooltip = bar_label(held[LABELS], held[VALUES], picked);
    point.x = width * (picked + 0.5) / length;
    point.y = height -
              floor(u_value_number(chart_at(held[VALUES], picked)) * height / maximum);
  }
  held[TOOLTIP] = chart_tooltip(view, tooltip, point);
  zx_value children = u_array(held + ROW, COUNT - ROW);
  return children;
}

zx_value chart_bars_view(zx_value props, zx_value tooltip) {
  return chart_root(props, tooltip, "bar-chart", chart_render_bars);
}
