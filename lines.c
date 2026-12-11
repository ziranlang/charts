#include "view.h"

#include <math.h>
#include <stdlib.h>

static const double line_height = 170;

typedef struct {
  zx_value state, props, id, plot, rows, selection;
  double width;
} LinePlot;

static LinePlot line_plot(zx_value self) {
  return (LinePlot){
      u_at(self, 0), u_at(self, 1), chart_get(u_at(self, 1), "id"), u_at(self, 2),
      u_at(self, 3), u_at(self, 4), u_value_number(u_at(self, 5))};
}

static zx_value select_line(LinePlot plot, zx_value selection) {
  chart_inspect(plot.state, plot.id, chart_get(selection, "id"),
                chart_number(selection, "index"), 1);
  zxv_call1(chart_get(plot.props, "onSelect"), selection);
  return zxv_boolean(1);
}

static zx_value line_at(LinePlot plot, zx_value event, zx_value preference) {
  ChartCoordinate point;
  if (!chart_plot_point(plot.plot, event, plot.width, line_height, &point)) {
    return chart_selection(zxv_string(""), -1);
  }
  return chart_nearest_series(plot.rows, preference, point.x, point.y, plot.width - 8,
                              line_height - 8, 14);
}

static zx_value line_hover(zx_value self, zx_value args) {
  LinePlot plot = line_plot(self);
  if (!chart_count(args) ||
      chart_is(chart_get(u_at(args, 0), "pointerType"), "touch") ||
      zxv_truth(chart_get(chart_inspection(plot.state, plot.id), "pinned"))) {
    return zxv_boolean(0);
  }
  zx_value pick = line_at(plot, u_at(args, 0), chart_selection(zxv_string(""), -1));
  return zxv_boolean(chart_inspect(plot.state, plot.id, chart_get(pick, "id"),
                                   chart_number(pick, "index"), 0));
}

static zx_value line_click(zx_value self, zx_value args) {
  LinePlot plot = line_plot(self);
  if (!chart_count(args) || chart_number(u_at(args, 0), "detail") == 0) {
    return select_line(
        plot, chart_series_key(plot.rows, plot.selection, zxv_string("Enter")));
  }
  zx_value pick = line_at(plot, u_at(args, 0), plot.selection);
  return chart_number(pick, "index") >= 0 ? select_line(plot, pick) : zxv_boolean(0);
}

static zx_value line_key(zx_value self, zx_value args) {
  if (!chart_count(args) || zxv_truth(chart_get(u_at(args, 0), "ctrlKey")) ||
      zxv_truth(chart_get(u_at(args, 0), "altKey"))) {
    return zxv_boolean(0);
  }
  zx_value key = chart_get(u_at(args, 0), "key");
  const char *supported[] = {"ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown",
                             "Home",      "End",        "Enter",   " "};
  for (size_t i = 0; i < CHART_COUNT(supported); i++) {
    if (chart_is(key, supported[i])) {
      LinePlot plot = line_plot(self);
      return select_line(plot, chart_series_key(plot.rows, plot.selection, key));
    }
  }
  return zxv_boolean(0);
}

static zx_value series_point(zx_value row, zx_value selection) {
  zx_value points = chart_get(row, "points");
  return chart_at(points,
                  chart_slot(chart_number(selection, "index"), chart_count(points)));
}

static zx_value series_label(zx_value row, zx_value point) {
  return u_is_undefined(row) || u_is_undefined(point)
             ? zxv_string("")
             : chart_text_join(chart_get(row, "label"), " · ",
                               chart_get(point, "label"));
}

static ptrdiff_t axis_row(zx_value rows, ptrdiff_t selected) {
  if (selected >= 0) {
    return selected;
  }
  ptrdiff_t first = -2;
  for (size_t i = 0; i < chart_count(rows); i++) {
    if (chart_count(chart_get(chart_at(rows, i), "points"))) {
      if (first >= 0) {
        return -1;
      }
      first = (ptrdiff_t)i;
    }
  }
  return first;
}

static zx_value strokes_for(zx_value state, zx_value rows, double width) {
  zx_value cache = chart_get(state, "lineCache");
  zx_value previous = chart_get(cache, "rows");
  if (zxv_is_array(previous) && zxv_is_array(rows) && zxv_equal(previous, rows) &&
      chart_number(cache, "width") == width) {
    return chart_get(cache, "strokes");
  }
  zx_value strokes = chart_series_strokes(rows, width, line_height - 8);
  ChartProperty properties[] = {
      {"rows", rows}, {"width", zxv_number(width)}, {"strokes", strokes}};
  u_set(state, "lineCache", chart_object(properties, CHART_COUNT(properties)));
  return strokes;
}

static zx_value line_paths(zx_value strokes) {
  size_t count = chart_count(strokes);
  zx_value *paths = chart_allocate(count, sizeof(*paths));
  for (size_t i = 0; i < count; i++) {
    zx_value stroke = chart_at(strokes, i);
    ChartProperty props[] = {{"d", chart_get(stroke, "path")},
                             {"fill", zxv_string("none")},
                             {"stroke", chart_get(stroke, "color")},
                             {"stroke-width", chart_get(stroke, "width")},
                             {"stroke-linecap", zxv_string("round")},
                             {"aria-hidden", zxv_string("true")}};
    paths[i] = chart_element("path", props, CHART_COUNT(props), NULL, 0);
  }
  zx_value result = u_array(paths, count);
  free(paths);
  return result;
}

static zx_value line_selected(double width, zx_value row, zx_value point) {
  if (u_is_undefined(point)) {
    return zxv_undefined();
  }
  ChartProperty props[] = {
      {"cx", zxv_number(chart_series_x(point, width - 8))},
      {"cy", zxv_number(chart_series_y(row, point, line_height - 8))},
      {"r", zxv_number(4)},
      {"fill", chart_get(row, "color")},
      {"aria-hidden", zxv_string("true")}};
  return chart_element("circle", props, CHART_COUNT(props), NULL, 0);
}

static zx_value line_target(LinePlot plot, zx_value label, zx_value detail,
                            zx_value click, zx_value key) {
  ChartProperty props[] = {{"id", chart_id(plot.id, "-target")},
                           {"x", zxv_number(-4)},
                           {"y", zxv_number(-4)},
                           {"width", zxv_number(plot.width)},
                           {"height", zxv_number(line_height)},
                           {"fill", zxv_string("#000000")},
                           {"fill-opacity", zxv_number(0)},
                           {"role", zxv_string("button")},
                           {"tabIndex", zxv_number(0)},
                           {"aria-label", label},
                           {"aria-valuetext", detail},
                           {"aria-describedby", chart_id(plot.id, "-help")},
                           {"onClick", click},
                           {"onKeyDown", key}};
  return chart_element("rect", props, CHART_COUNT(props), NULL, 0);
}

static zx_value chart_render_lines(zx_value self, zx_value args) {
  (void)args;
  ChartView view = chart_view(self);

  enum {
    ROWS,
    SELECTION,
    LABEL,
    FIRST,
    LAST,
    HELP,
    ROW,
    TOOLTIP,
    DATES,
    DETAIL,
    HINT,
    CONTENT,
    COUNT
  };

  zx_value held[COUNT];
  for (size_t i = 0; i < COUNT; i++) {
    held[i] = zxv_undefined();
  }
  held[ROWS] = chart_value(view.props, "rows");
  held[SELECTION] = chart_value(view.props, "selected");
  held[LABEL] = chart_value(view.props, "label");
  held[FIRST] = chart_value(view.props, "firstLabel");
  held[LAST] = chart_value(view.props, "lastLabel");
  held[HELP] = chart_value(view.props, "help");
  held[CONTENT] = chart_get(view.props, "children");
  double available = u_value_number(chart_value(view.props, "width"));
  zx_value rows = held[ROWS], selection = held[SELECTION];
  ptrdiff_t selected = chart_series_selection(rows, selection);
  ptrdiff_t axis = axis_row(rows, selected);
  zx_value axis_series = chart_at(rows, (size_t)axis);
  zx_value top = axis >= 0 ? chart_get(axis_series, "topLabel")
                           : zxv_string(axis == -2 ? "" : "100%");
  zx_value bottom = axis >= 0 ? chart_get(axis_series, "bottomLabel")
                              : zxv_string(axis == -2 ? "" : "0%");
  double axis_width = chart_max(40, chart_max(u_length(top), u_length(bottom)) * 7);
  double width = chart_max(16, floor(available) - 34 - axis_width);
  zx_value id = chart_get(view.props, "id");
  zx_value plot_id = chart_id(id, "-plot");
  LinePlot plot = {view.state, view.props, id, plot_id, rows, selection, width};
  zx_value row = chart_at(rows, (size_t)selected);
  zx_value point = series_point(row, selection);
  zx_value detail = series_label(row, point);
  zx_value inspected = chart_inspection(view.state, id);
  zx_value inspected_selection =
      chart_selection(chart_get(inspected, "key"), chart_number(inspected, "index"));
  ptrdiff_t inspected_index = chart_series_selection(rows, inspected_selection);
  zx_value inspected_row = chart_at(rows, (size_t)inspected_index);
  zx_value inspected_point = series_point(inspected_row, inspected_selection);
  ChartCoordinate location = {0, 0};
  if (!u_is_undefined(inspected_point)) {
    location.x = chart_series_x(inspected_point, width - 8) + 4;
    location.y = chart_series_y(inspected_row, inspected_point, line_height - 8) + 4;
  }
  zx_value captures[] = {view.state, view.props, plot_id,
                         rows,       selection,  zxv_number(width)};
  ChartProperty props[] = {
      {"id", plot_id},
      {"width", zxv_number(width)},
      {"height", zxv_number(line_height)},
      {"viewBox", chart_view_box(width, line_height)},
      {"aria-label", held[LABEL]},
      {"onPointerMove", zxv_bind(line_hover, u_array(captures, CHART_COUNT(captures)))},
      {"onPointerLeave", chart_leave(view)}};
  zx_value layers[4];
  size_t layer_count = 0;
  if (chart_visible(plot_id)) {
    layers[layer_count++] = chart_grid(width - 8, line_height - 8, zxv_undefined());
    layers[layer_count++] = line_paths(strokes_for(view.state, rows, width - 8));
    layers[layer_count++] = line_selected(width, row, point);
    layers[layer_count++] =
        line_target(plot, held[LABEL], detail,
                    zxv_bind(line_click, u_array(captures, CHART_COUNT(captures))),
                    zxv_bind(line_key, u_array(captures, CHART_COUNT(captures))));
  }
  zx_value children[] = {
      chart_scale(top, bottom, axis_width, line_height),
      chart_element("svg", props, CHART_COUNT(props), layers, layer_count)};
  held[ROW] = chart_div("value-chart-row", children, CHART_COUNT(children));
  held[DATES] = chart_dates(held[FIRST], held[LAST]);
  if (u_length(detail)) {
    held[DETAIL] = chart_detail(id, detail);
  }
  ChartProperty help[] = {{"id", chart_id(id, "-help")},
                          {"className", zxv_string("value-chart-detail")}};
  held[HINT] = chart_element("p", help, CHART_COUNT(help), held + HELP, 1);
  held[TOOLTIP] =
      chart_tooltip(view, series_label(inspected_row, inspected_point), location);
  zx_value result = u_array(held + ROW, COUNT - ROW);
  return result;
}

zx_value chart_lines_view(zx_value props, zx_value tooltip) {
  return chart_root(props, tooltip, "value-chart", chart_render_lines);
}
