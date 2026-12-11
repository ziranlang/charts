#include "view.h"

#include <math.h>
#include <stdlib.h>

static const double padding = 4;

typedef struct {
  zx_value state, props, geometry, plot;
  double width, height;
  int bars;
} ValueEvents;

static double index_at(ValueEvents events, zx_value event) {
  ChartCoordinate point;
  if (!chart_plot_point(events.plot, event, events.width, events.height, &point)) {
    return -1;
  }
  return chart_nearest_mark(events.geometry, point.x, point.y, events.bars);
}

static ValueEvents value_events(zx_value capture) {
  return (ValueEvents){
      chart_get(capture, "state"),          chart_get(capture, "props"),
      chart_get(capture, "geometry"),       chart_get(capture, "plot"),
      chart_number(capture, "width"),       chart_number(capture, "height"),
      zxv_truth(chart_get(capture, "bars"))};
}

static zx_value value_hover(zx_value self, zx_value args) {
  ValueEvents events = value_events(self);
  zx_value id = chart_get(events.props, "id");
  if (!chart_count(args) ||
      chart_is(chart_get(u_at(args, 0), "pointerType"), "touch") ||
      zxv_truth(chart_get(chart_inspection(events.state, id), "pinned"))) {
    return zxv_boolean(0);
  }
  return zxv_boolean(chart_inspect(events.state, id, zxv_string(""),
                                   index_at(events, u_at(args, 0)), 0));
}

static zx_value value_click(zx_value self, zx_value args) {
  ValueEvents events = value_events(u_at(self, 0));
  double index = u_value_number(u_at(self, 1));
  /* A screen reader or keyboard activates its exact point. A pointer hit
     uses geometry, since enlarged neighboring SVG targets can overlap. */
  if (chart_count(args) && chart_number(u_at(args, 0), "detail") != 0) {
    index = index_at(events, u_at(args, 0));
  }
  if (index < 0) {
    return zxv_boolean(0);
  }
  chart_inspect(events.state, chart_get(events.props, "id"), zxv_string(""), index, 1);
  zx_value selection = zxv_number(index);
  zxv_call1(chart_get(events.props, "onSelect"), selection);
  return zxv_boolean(1);
}

static zx_value value_events_for(ChartView view, zx_value geometry, zx_value plot,
                                 double width, double height, int bars) {
  ChartProperty props[] = {{"state", view.state},        {"props", view.props},
                           {"geometry", geometry},       {"plot", plot},
                           {"width", zxv_number(width)}, {"height", zxv_number(height)},
                           {"bars", zxv_boolean(bars)}};
  return chart_object(props, CHART_COUNT(props));
}

static zx_value value_mark(zx_value events, zx_value mark, zx_value point,
                           double height, double selected, zx_value mode,
                           zx_value color) {
  ValueEvents data = value_events(events);
  double index = chart_number(mark, "index");
  zx_value captures[] = {events, zxv_number(index)};
  ChartProperty props[] = {
      {"id", chart_point_id(chart_get(data.props, "id"), (size_t)index)},
      {"role", zxv_string("button")},
      {"tabIndex", zxv_number(0)},
      {"aria-label", chart_get(point, "label")},
      {"aria-pressed", zxv_boolean(selected == index)},
      {"onClick", zxv_bind(value_click, u_array(captures, CHART_COUNT(captures)))},
      {"cx", chart_get(mark, "cx")},
      {"cy", chart_get(mark, "cy")},
      {"r", zxv_number(selected == index        ? 5
                       : chart_is(mode, "line") ? 2
                                                : 4)},
      {"fill", chart_number(point, "good") == 0 ? zxv_string("#aaaaaa") : color}};
  if (data.bars) {
    props[6].name = "x";
    props[6].value = chart_get(mark, "x");
    props[7].name = "y";
    props[7].value = zxv_number(0);
    props[8].name = "width";
    props[8].value = chart_get(mark, "width");
    props[9].name = "height";
    props[9].value = zxv_number(height);
  }
  return chart_element(data.bars ? "rect" : "circle", props, CHART_COUNT(props), NULL,
                       0);
}

static zx_value mark_layer(zx_value events, zx_value marks, zx_value points,
                           double height, double selected, zx_value mode,
                           zx_value color) {
  size_t count = chart_count(marks);
  zx_value *children = chart_allocate(count, sizeof(*children));
  for (size_t i = 0; i < count; i++) {
    zx_value mark = chart_at(marks, i);
    size_t index = chart_slot(chart_number(mark, "index"), chart_count(points));
    children[i] = value_mark(events, mark, chart_at(points, index), height, selected,
                             mode, color);
  }
  ChartProperty circles[] = {{"stroke", zxv_string("#000000")},
                             {"stroke-opacity", zxv_number(0)},
                             {"stroke-width", zxv_number(12)}};
  ChartProperty bars[] = {{"fill", zxv_string("#000000")},
                          {"fill-opacity", zxv_number(0)}};
  int is_bar = chart_is(mode, "bars");
  zx_value layer =
      chart_element("g", is_bar ? bars : circles,
                    is_bar ? CHART_COUNT(bars) : CHART_COUNT(circles), children, count);
  free(children);
  return layer;
}

static zx_value polygon(zx_value points, zx_value color, double opacity) {
  ChartProperty props[] = {{"points", points},
                           {"fill", color},
                           {"fill-opacity", zxv_number(opacity)},
                           {"aria-hidden", zxv_string("true")}};
  return chart_element("polygon", props, CHART_COUNT(props), NULL, 0);
}

static zx_value trend(zx_value points, zx_value color) {
  ChartProperty props[] = {{"points", points},
                           {"fill", zxv_string("none")},
                           {"stroke", color},
                           {"stroke-width", zxv_number(2)},
                           {"stroke-linejoin", zxv_string("round")},
                           {"aria-hidden", zxv_string("true")}};
  return chart_element("polyline", props, CHART_COUNT(props), NULL, 0);
}

static zx_value selected_line(double x, double height) {
  ChartProperty props[] = {{"x1", zxv_number(x)},
                           {"x2", zxv_number(x)},
                           {"y1", zxv_number(0)},
                           {"y2", zxv_number(height)},
                           {"stroke", zxv_string("#aaaaaa")},
                           {"stroke-width", zxv_number(1)},
                           {"aria-hidden", zxv_string("true")},
                           {"style", zxv_string("pointer-events:none")}};
  return chart_element("line", props, CHART_COUNT(props), NULL, 0);
}

static void inspected_coordinate(zx_value marks, double index, ChartCoordinate *point) {
  for (size_t i = 0; i < chart_count(marks); i++) {
    zx_value mark = chart_at(marks, i);
    if (chart_number(mark, "index") == index) {
      point->x = chart_number(mark, "cx") + padding;
      point->y = chart_number(mark, "cy") + padding;
      return;
    }
  }
}

static zx_value chart_render_values(zx_value self, zx_value args) {
  (void)args;
  ChartView view = chart_view(self);

  enum {
    POINTS,
    BANDS,
    TOP,
    BOTTOM,
    FIRST,
    LAST,
    COLOR,
    LABEL,
    ROW,
    TOOLTIP,
    EMPTY,
    DATES,
    DETAIL,
    VALUES
  };

  zx_value values[VALUES];
  for (size_t i = 0; i < VALUES; i++) {
    values[i] = zxv_undefined();
  }
  values[POINTS] = chart_value(view.props, "points");
  values[BANDS] = chart_value(view.props, "bands");
  values[TOP] = chart_value(view.props, "topLabel");
  values[BOTTOM] = chart_value(view.props, "bottomLabel");
  values[FIRST] = chart_value(view.props, "firstLabel");
  values[LAST] = chart_value(view.props, "lastLabel");
  values[COLOR] = chart_value(view.props, "color");
  values[LABEL] = chart_value(view.props, "label");
  double slots = u_value_number(chart_value(view.props, "slots"));
  double minimum = u_value_number(chart_value(view.props, "minimum"));
  double maximum = u_value_number(chart_value(view.props, "maximum"));
  double width = u_value_number(chart_value(view.props, "width"));
  double selected = u_value_number(chart_value(view.props, "selected"));
  zx_value height_value = chart_get(view.props, "height");
  double height = zxv_is_number(height_value) ? u_value_number(height_value) : 100;
  double axis =
      chart_max(26, chart_max(u_length(values[TOP]), u_length(values[BOTTOM])) * 7);
  width = chart_max(16, floor(width) - 34 - axis);
  zx_value id = chart_get(view.props, "id"), mode = chart_get(view.props, "mode");
  zx_value plot = chart_id(id, "-plot");
  int bars = chart_is(mode, "bars"),
      averages = zxv_truth(chart_get(view.props, "averages"));
  double inspected = chart_number(chart_inspection(view.state, id), "index");
  size_t point_count = chart_count(values[POINTS]);
  zx_value tooltip =
      chart_get(chart_at(values[POINTS], chart_slot(inspected, point_count)), "label");
  ChartCoordinate point = {0, 0};
  if (point_count) {
    zx_value layers[7];
    size_t layer_count = 0;
    zx_value click = zxv_undefined(), hover = zxv_undefined();
    if (chart_visible(plot)) {
      zx_value geometry = chart_geometry(values[POINTS], values[BANDS], slots, mode,
                                         minimum, maximum, width - 8, height - 8);
      zx_value marks = chart_get(geometry, "marks");
      zx_value events = value_events_for(view, geometry, plot, width, height, bars);
      zx_value captures[] = {events, zxv_number(-1)};
      click = zxv_bind(value_click, u_array(captures, CHART_COUNT(captures)));
      hover = zxv_bind(value_hover, events);
      inspected_coordinate(marks, inspected, &point);
      layers[layer_count++] = polygon(
          chart_rectangle_points(chart_get(geometry, "bands")), values[COLOR], 0.14);
      layers[layer_count++] =
          chart_grid(width - 8, height - 8, chart_get(geometry, "separators"));
      if (averages || chart_is(mode, "line")) {
        zx_value path = averages ? chart_average_line(values[POINTS], geometry, slots,
                                                      minimum, maximum, height - 8)
                                 : chart_get(geometry, "line");
        layers[layer_count++] = trend(path, values[COLOR]);
      }
      if (bars) {
        layers[layer_count++] =
            polygon(chart_bar_points(geometry, values[POINTS], 1), values[COLOR], 1);
        layers[layer_count++] = polygon(chart_bar_points(geometry, values[POINTS], 0),
                                        zxv_string("#aaaaaa"), 1);
      }
      if (zxv_is_string(tooltip) && u_length(tooltip)) {
        layers[layer_count++] = selected_line(point.x - padding, height - 8);
      }
      layers[layer_count++] = mark_layer(events, marks, values[POINTS], height - 8,
                                         selected, mode, values[COLOR]);
    }
    ChartProperty props[] = {{"id", plot},
                             {"width", zxv_number(width)},
                             {"height", zxv_number(height)},
                             {"viewBox", chart_view_box(width, height)},
                             {"aria-label", values[LABEL]},
                             {"aria-describedby", zxv_is_string(tooltip)
                                                      ? chart_id(id, "-tooltip")
                                                      : zxv_undefined()},
                             {"onClick", click},
                             {"onPointerMove", hover},
                             {"onPointerLeave", chart_leave(view)}};
    zx_value row[] = {
        chart_scale(values[TOP], values[BOTTOM], axis, height),
        chart_element("svg", props, CHART_COUNT(props), layers, layer_count)};
    values[ROW] = chart_div("value-chart-row", row, CHART_COUNT(row));
  } else {
    ChartProperty space = {"height", zxv_number(height)};
    values[EMPTY] = chart_element("div", &space, 1, NULL, 0);
  }
  if (u_length(values[FIRST])) {
    values[DATES] = chart_dates(values[FIRST], values[LAST]);
  }
  if (selected >= 0 && selected < (double)point_count) {
    zx_value detail = chart_get(chart_at(values[POINTS], (size_t)selected), "label");
    values[DETAIL] = chart_detail(id, detail);
  }
  values[TOOLTIP] =
      chart_tooltip(view, zxv_is_string(tooltip) ? tooltip : zxv_string(""), point);
  zx_value children = u_array(values + ROW, VALUES - ROW);
  return children;
}

zx_value chart_values_view(zx_value props, zx_value tooltip) {
  return chart_root(props, tooltip, "value-chart", chart_render_values);
}
