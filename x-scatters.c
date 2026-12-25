#include "x-stack.h"

#include <math.h>
#include <stdlib.h>

/* ScatterChart of MUI X Charts: the marks of scattered points and bubbles. */

/* The value of one point of a series. */
static double point_value(zx_value point, const char *name) {
  zx_value value = chart_get(point, name);
  return zxv_is_number(value) ? zxv_as_number(value) : 0.0 / 0.0;
}

/* The axes of a chart of scattered points, which hold the numbers of the
 * series themselves when the chart holds none of its own. */
static int open_points_frame(XFrame *frame, zx_value self, zx_value *given_x,
                             zx_value *given_y) {
  zx_value props = u_at(self, 0);
  zx_value axes[2] = {chart_get(props, "xAxis"), chart_get(props, "yAxis")};
  const int drawn[2] = {0, 1};
  for (int side = 0; side < 2; side++) {
    if (x_missing(axes[side])) {
      /* The numbers of this side, which the points of the series hold. */
      zx_value values = zxv_array();
      zx_value all = chart_get(props, "series");
      for (size_t i = 0; i < chart_count(all); i++) {
        zx_value data = chart_get(u_at(all, i), "data");
        for (size_t j = 0; j < chart_count(data); j++) {
          const double number = point_value(u_at(data, j), side ? "y" : "x");
          if (number == number) {
            u_push(values, zxv_number(number));
          }
        }
      }
      zx_value own = zxv_object();
      u_set(own, "scaleType", zxv_string("linear"));
      u_set(own, "data", values);
      axes[side] = zxv_list(own);
      zx_value copy = zxv_object(), keys = zxv_keys(props);
      for (size_t i = 0; i < u_length(keys); i++) {
        zx_value name = u_at(keys, i);
        if (!u_is(name, "children")) {
          zxv_set(copy, name, zxv_get(props, name));
        }
      }
      u_set(copy, side ? "yAxis" : "xAxis", axes[side]);
      /* The self of a draw is a list, whose first slot holds the props. */
      zxv_set(self, zxv_number(0), copy);
      props = copy;
    }
  }
  *given_x = axes[0];
  *given_y = axes[1];
  (void)drawn;
  return x_open_points(frame, self, 0);
}

/* What the value axes of the chart need for its points. */
static void measure_points(XFrame *frame) {
  for (int side = 0; side < 2; side++) {
    XAxis *axis = side ? &frame->y[0] : &frame->x[0];
    if (axis->band || axis->point || chart_count(axis->data) < 1) {
      continue;
    }
    for (size_t i = 0; i < chart_count(axis->data); i++) {
      zx_value at = u_at(axis->data, i);
      if (zxv_is_number(at)) {
        const double number = zxv_as_number(at);
        x_extend(axis, number, number);
      }
    }
  }
}

/* The legend of a chart of scattered points: one round mark per series. */
static zx_value scatter_legend(zx_value props) {
  zx_value all = chart_get(props, "series"), items = zxv_array();
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), label = x_label(series, "legend");
    if (x_missing(label)) {
      continue;
    }
    zx_value class_name, color = x_color(props, series, i, &class_name);
    zx_value circle =
        zxv_record("className", zxv_string("MuiChartsLabelMark-fill"), "r",
                   zxv_number(7.5), "cx", zxv_number(7.5), "cy", zxv_number(7.5));
    u_set(circle, "fill", color);
    zx_value drawing =
        u_node("svg", "", u_element(zxv_string("circle"), circle, zxv_array()));
    u_attr(drawing, "viewBox", zxv_string("0 0 15 15"));
    zx_value mark = u_node(
        "div", "MuiChartsLabelMark-root MuiChartsLabelMark-circle MuiChartsLegend-mark",
        drawing);
    u_attr(mark, "aria-hidden", zxv_string("true"));
    zx_value text = u_node("span", "MuiChartsLabel-root MuiChartsLegend-label", label);
    zx_value li = u_node("li", "MuiChartsLegend-item",
                         u_node("div", "MuiChartsLegend-series", zxv_list(mark, text)));
    u_attr(li, "data-series", x_series_id(series, i));
    u_push(items, li);
  }
  return u_length(items)
             ? u_node("ul", "MuiChartsLegend-root MuiChartsLegend-vertical", items)
             : zxv_undefined();
}

/* What a screen reader says: the points of every series. */
static zx_value describe_scatters(zx_value props) {
  zx_value all = chart_get(props, "series");
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    zx_value label = x_label(series, "tooltip");
    if (!x_missing(label)) {
      chart_append(&text, text.length ? ". " : "");
      chart_append_value(&text, chart_display_text(label));
      chart_append(&text, ": ");
    } else if (text.length) {
      chart_append(&text, ". ");
    }
    chart_append_number(&text, (double)chart_count(data));
    chart_append(&text, chart_count(data) == 1 ? " point" : " points");
  }
  return chart_finish(&text);
}

/* The marks of the scattered points of every series. */
static zx_value draw_scatters(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0);
  zx_value given_x, given_y;
  XStacks none = {0};
  XFrame frame;
  if (!open_points_frame(&frame, self, &given_x, &given_y)) {
    return zxv_array();
  }
  measure_points(&frame);
  x_scales(&frame);
  int empty = 1;
  zx_value all = chart_get(props, "series"), roots = zxv_array();
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    const double size = x_number(series, "markerSize", 4);
    zx_value class_name, color = x_color(props, series, i, &class_name);
    XAxis *names = &frame.x[x_find_axis(&frame, 0, chart_get(series, "xAxisId"))];
    XAxis *values = &frame.y[x_find_axis(&frame, 1, chart_get(series, "yAxisId"))];
    zx_value marks = zxv_array();
    for (size_t j = 0; j < chart_count(data); j++) {
      zx_value point = u_at(data, j);
      const double x = point_value(point, "x"), y = point_value(point, "y");
      if (x != x || y != y) {
        continue;
      }
      const double along = names->scale.high == names->scale.low
                               ? (names->scale.from + names->scale.to) / 2
                               : x_place(names->scale, x);
      const double down = values->scale.high == values->scale.low
                              ? (values->scale.from + values->scale.to) / 2
                              : x_place(values->scale, y);
      ChartText place = {zxv_undefined(), 0};
      chart_append(&place, "translate(");
      chart_append_point(&place, along, ", ", down);
      chart_append(&place, ")");
      zx_value mark = zxv_record("cx", zxv_number(0), "cy", zxv_number(0), "r",
                                 zxv_number(size), "cursor", zxv_string("unset"));
      u_set(mark, "transform", chart_finish(&place));
      u_set(mark, "fill", color);
      u_set(mark, "className", zxv_string("MuiScatterChart-marker"));
      u_push(marks, u_element(zxv_string("circle"), mark, zxv_array()));
    }
    empty &= !chart_count(marks);
    zx_value group = u_node("g", "MuiScatterChart-series", marks);
    u_attr(group, "data-series", x_series_id(series, i));
    u_push(roots, group);
  }
  /* The original draws its axes first, then the grid, then the marks. */
  zx_value plot = u_node("g", "", zxv_list(u_node("g", "MuiScatterChart-root", roots)));
  u_attr(plot, "data-drawing-container", zxv_string("true"));
  zx_value axes = x_axes(&frame), nodes = axes;
  u_push(nodes, x_grid(&frame));
  u_push(nodes, plot);
  zx_value overlay = x_overlay(&frame, empty);
  if (!u_is_undefined(overlay)) {
    u_push(nodes, overlay);
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, frame.width, " ", frame.height);
  zx_value svg = u_node("svg", "MuiChartsSvgLayer-root", nodes);
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", frame.width);
  u_number(u_get(svg, "props"), "height", frame.height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  x_close(&frame);
  x_stacks_free(&none);
  return zxv_list(svg);
}

static zx_value scatter_chart(zx_value hooks, zx_value args) {
  zx_value props = u_at(args, 0);
  return x_chart_custom(props, hooks, describe_scatters(props), draw_scatters,
                        "MuiChartsWrapper-root MuiScatterChart-wrapper",
                        scatter_legend(props), 0);
}

/* One component for every chart, so that each keeps its own id. */
static zx_value scatter_chart_component;

zx_value x_scatter_chart(zx_value props) {
  if (!zxv_truth(scatter_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    scatter_chart_component = zxv_call1(zxv_import("ziran/react", "component"),
                                        zxv_bind(scatter_chart, hooks));
  }
  return zxv_call1(scatter_chart_component, props);
}
