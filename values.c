#include "view.h"

#include <math.h>
#include <stdlib.h>

static const double padding = 4;

typedef struct {
  ZxValue state, props, geometry, plot;
  double width, height;
  int bars;
} ValueEvents;

static double index_at(ZxRuntime *r, ValueEvents events, ZxValue event) {
  ChartCoordinate point;
  if (!chart_plot_point(r, events.plot, event, events.width, events.height, &point)) {
    return -1;
  }
  return chart_nearest_mark(r, events.geometry, point.x, point.y, events.bars);
}

static ValueEvents value_events(ZxRuntime *r, ZxValue capture) {
  return (ValueEvents){
      chart_get(r, capture, "state"),         chart_get(r, capture, "props"),
      chart_get(r, capture, "geometry"),      chart_get(r, capture, "plot"),
      chart_number(r, capture, "width"),      chart_number(r, capture, "height"),
      zx_truth(chart_get(r, capture, "bars"))};
}

static ZxValue value_hover(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  ValueEvents events = value_events(r, self.heap->items[0]);
  ZxValue id = chart_get(r, events.props, "id");
  if (!count || chart_is(chart_get(r, args[0], "pointerType"), "touch") ||
      zx_truth(chart_get(r, chart_inspection(r, events.state, id), "pinned"))) {
    return zx_boolean(0);
  }
  return zx_boolean(chart_inspect(r, events.state, id, zx_utf8(r, ""),
                                  index_at(r, events, args[0]), 0));
}

static ZxValue value_click(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  ValueEvents events = value_events(r, self.heap->items[0]);
  double index = self.heap->items[1].number;
  /* A screen reader or keyboard activates its exact point. A pointer hit
     uses geometry, since enlarged neighboring SVG targets can overlap. */
  if (count && chart_number(r, args[0], "detail") != 0) {
    index = index_at(r, events, args[0]);
  }
  if (index < 0) {
    return zx_boolean(0);
  }
  chart_inspect(r, events.state, chart_get(r, events.props, "id"), zx_utf8(r, ""),
                index, 1);
  ZxValue selection = zx_number(index);
  zx_call(r, chart_get(r, events.props, "onSelect"), &selection, 1);
  return zx_boolean(1);
}

static ZxValue value_events_for(ZxRuntime *r, ChartView view, ZxValue geometry,
                                ZxValue plot, double width, double height, int bars) {
  ZxUiProperty props[] = {{"state", view.state},       {"props", view.props},
                          {"geometry", geometry},      {"plot", plot},
                          {"width", zx_number(width)}, {"height", zx_number(height)},
                          {"bars", zx_boolean(bars)}};
  return chart_object(r, props, CHART_COUNT(props));
}

static ZxValue value_mark(ZxRuntime *r, ZxValue events, ZxValue mark, ZxValue point,
                          double height, double selected, ZxValue mode, ZxValue color) {
  ValueEvents data = value_events(r, events);
  double index = chart_number(r, mark, "index");
  ZxValue captures[] = {events, zx_number(index)};
  ZxUiProperty props[] = {
      {"id", chart_point_id(r, chart_get(r, data.props, "id"), (size_t)index)},
      {"role", zx_utf8(r, "button")},
      {"tabIndex", zx_number(0)},
      {"aria-label", chart_get(r, point, "label")},
      {"aria-pressed", zx_boolean(selected == index)},
      {"onClick", zx_native_closure(r, value_click, captures, CHART_COUNT(captures))},
      {"cx", chart_get(r, mark, "cx")},
      {"cy", chart_get(r, mark, "cy")},
      {"r", zx_number(selected == index        ? 5
                      : chart_is(mode, "line") ? 2
                                               : 4)},
      {"fill", chart_number(r, point, "good") == 0 ? zx_utf8(r, "#aaaaaa") : color}};
  if (data.bars) {
    props[6] = (ZxUiProperty){"x", chart_get(r, mark, "x")};
    props[7] = (ZxUiProperty){"y", zx_number(0)};
    props[8] = (ZxUiProperty){"width", chart_get(r, mark, "width")};
    props[9] = (ZxUiProperty){"height", zx_number(height)};
  }
  return zx_ui_element(r, data.bars ? "rect" : "circle", props, CHART_COUNT(props),
                       NULL, 0);
}

static ZxValue mark_layer(ZxRuntime *r, ZxValue events, ZxValue marks, ZxValue points,
                          double height, double selected, ZxValue mode, ZxValue color) {
  size_t count = chart_count(marks);
  ZxValue *children = chart_allocate(count, sizeof(*children));
  for (size_t i = 0; i < count; i++) {
    ZxValue mark = chart_at(marks, i);
    size_t index = chart_slot(chart_number(r, mark, "index"), chart_count(points));
    children[i] = value_mark(r, events, mark, chart_at(points, index), height, selected,
                             mode, color);
  }
  ZxUiProperty circles[] = {{"stroke", zx_utf8(r, "#000000")},
                            {"stroke-opacity", zx_number(0)},
                            {"stroke-width", zx_number(12)}};
  ZxUiProperty bars[] = {{"fill", zx_utf8(r, "#000000")},
                         {"fill-opacity", zx_number(0)}};
  int is_bar = chart_is(mode, "bars");
  ZxValue layer =
      zx_ui_element(r, "g", is_bar ? bars : circles,
                    is_bar ? CHART_COUNT(bars) : CHART_COUNT(circles), children, count);
  free(children);
  return layer;
}

static ZxValue polygon(ZxRuntime *r, ZxValue points, ZxValue color, double opacity) {
  ZxUiProperty props[] = {{"points", points},
                          {"fill", color},
                          {"fill-opacity", zx_number(opacity)},
                          {"aria-hidden", zx_utf8(r, "true")}};
  return zx_ui_element(r, "polygon", props, CHART_COUNT(props), NULL, 0);
}

static ZxValue trend(ZxRuntime *r, ZxValue points, ZxValue color) {
  ZxUiProperty props[] = {{"points", points},
                          {"fill", zx_utf8(r, "none")},
                          {"stroke", color},
                          {"stroke-width", zx_number(2)},
                          {"stroke-linejoin", zx_utf8(r, "round")},
                          {"aria-hidden", zx_utf8(r, "true")}};
  return zx_ui_element(r, "polyline", props, CHART_COUNT(props), NULL, 0);
}

static ZxValue selected_line(ZxRuntime *r, double x, double height) {
  ZxUiProperty props[] = {{"x1", zx_number(x)},
                          {"x2", zx_number(x)},
                          {"y1", zx_number(0)},
                          {"y2", zx_number(height)},
                          {"stroke", zx_utf8(r, "#aaaaaa")},
                          {"stroke-width", zx_number(1)},
                          {"aria-hidden", zx_utf8(r, "true")},
                          {"style", zx_utf8(r, "pointer-events:none")}};
  return zx_ui_element(r, "line", props, CHART_COUNT(props), NULL, 0);
}

static ChartCoordinate inspected_coordinate(ZxRuntime *r, ZxValue marks, double index) {
  for (size_t i = 0; i < chart_count(marks); i++) {
    ZxValue mark = chart_at(marks, i);
    if (chart_number(r, mark, "index") == index) {
      return (ChartCoordinate){chart_number(r, mark, "cx") + padding,
                               chart_number(r, mark, "cy") + padding};
    }
  }
  return (ChartCoordinate){0, 0};
}

ZxValue chart_render_values(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  (void)args;
  (void)count;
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

  ZxValue values[VALUES] = {0};
  ZxRoots guard = {r->roots, values, VALUES};
  r->roots = &guard;
  values[POINTS] = chart_value(r, view.props, "points");
  values[BANDS] = chart_value(r, view.props, "bands");
  values[TOP] = chart_value(r, view.props, "topLabel");
  values[BOTTOM] = chart_value(r, view.props, "bottomLabel");
  values[FIRST] = chart_value(r, view.props, "firstLabel");
  values[LAST] = chart_value(r, view.props, "lastLabel");
  values[COLOR] = chart_value(r, view.props, "color");
  values[LABEL] = chart_value(r, view.props, "label");
  double slots = chart_value(r, view.props, "slots").number;
  double minimum = chart_value(r, view.props, "minimum").number;
  double maximum = chart_value(r, view.props, "maximum").number;
  double width = chart_value(r, view.props, "width").number;
  double selected = chart_value(r, view.props, "selected").number;
  ZxValue height_value = chart_get(r, view.props, "height");
  double height = height_value.type == ZX_NUMBER ? height_value.number : 100;
  double axis =
      fmax(26, fmax(values[TOP].heap->length, values[BOTTOM].heap->length) * 7);
  width = fmax(16, floor(width) - 34 - axis);
  ZxValue id = chart_get(r, view.props, "id"), mode = chart_get(r, view.props, "mode");
  ZxValue plot = chart_id(r, id, "-plot");
  int bars = chart_is(mode, "bars"),
      averages = zx_truth(chart_get(r, view.props, "averages"));
  double inspected = chart_number(r, chart_inspection(r, view.state, id), "index");
  size_t point_count = chart_count(values[POINTS]);
  ZxValue tooltip = chart_get(
      r, chart_at(values[POINTS], chart_slot(inspected, point_count)), "label");
  ChartCoordinate point = {0, 0};
  if (point_count) {
    ZxValue layers[7];
    size_t layer_count = 0;
    ZxValue click = zx_void(), hover = zx_void();
    if (chart_visible(r, plot)) {
      ZxValue geometry = chart_geometry(r, values[POINTS], values[BANDS], slots, mode,
                                        minimum, maximum, width - 8, height - 8);
      ZxValue marks = chart_get(r, geometry, "marks");
      ZxValue events = value_events_for(r, view, geometry, plot, width, height, bars);
      ZxValue captures[] = {events, zx_number(-1)};
      click = zx_native_closure(r, value_click, captures, CHART_COUNT(captures));
      hover = zx_native_closure(r, value_hover, &events, 1);
      point = inspected_coordinate(r, marks, inspected);
      layers[layer_count++] =
          polygon(r, chart_rectangle_points(r, chart_get(r, geometry, "bands")),
                  values[COLOR], 0.14);
      layers[layer_count++] =
          chart_grid(r, width - 8, height - 8, chart_get(r, geometry, "separators"));
      if (averages || chart_is(mode, "line")) {
        ZxValue path = averages ? chart_average_line(r, values[POINTS], geometry, slots,
                                                     minimum, maximum, height - 8)
                                : chart_get(r, geometry, "line");
        layers[layer_count++] = trend(r, path, values[COLOR]);
      }
      if (bars) {
        layers[layer_count++] = polygon(
            r, chart_bar_points(r, geometry, values[POINTS], 1), values[COLOR], 1);
        layers[layer_count++] =
            polygon(r, chart_bar_points(r, geometry, values[POINTS], 0),
                    zx_utf8(r, "#aaaaaa"), 1);
      }
      if (tooltip.type == ZX_STRING && tooltip.heap->length) {
        layers[layer_count++] = selected_line(r, point.x - padding, height - 8);
      }
      layers[layer_count++] = mark_layer(r, events, marks, values[POINTS], height - 8,
                                         selected, mode, values[COLOR]);
    }
    ZxUiProperty props[] = {{"id", plot},
                            {"width", zx_number(width)},
                            {"height", zx_number(height)},
                            {"viewBox", chart_view_box(r, width, height)},
                            {"aria-label", values[LABEL]},
                            {"aria-describedby", tooltip.type == ZX_STRING
                                                     ? chart_id(r, id, "-tooltip")
                                                     : zx_void()},
                            {"onClick", click},
                            {"onPointerMove", hover},
                            {"onPointerLeave", chart_leave(r, view)}};
    ZxValue row[] = {
        chart_scale(r, values[TOP], values[BOTTOM], axis, height),
        zx_ui_element(r, "svg", props, CHART_COUNT(props), layers, layer_count)};
    values[ROW] = chart_div(r, "value-chart-row", row, CHART_COUNT(row));
  } else {
    ZxUiProperty space = {"height", zx_number(height)};
    values[EMPTY] = zx_ui_element(r, "div", &space, 1, NULL, 0);
  }
  if (values[FIRST].heap->length) {
    values[DATES] = chart_dates(r, values[FIRST], values[LAST]);
  }
  if (selected >= 0 && selected < (double)point_count) {
    ZxValue detail = chart_get(r, chart_at(values[POINTS], (size_t)selected), "label");
    values[DETAIL] = chart_detail(r, id, detail);
  }
  values[TOOLTIP] = chart_tooltip(
      r, view, tooltip.type == ZX_STRING ? tooltip : zx_utf8(r, ""), point);
  ZxValue children = zx_array(r, values + ROW, VALUES - ROW);
  r->roots = guard.parent;
  return children;
}
