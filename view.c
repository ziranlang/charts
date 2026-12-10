#include "view.h"

#include <math.h>
#include <stdlib.h>

ZxValue chart_value(ZxRuntime *r, ZxValue props, const char *name) {
  ZxValue value = chart_get(r, props, name);
  return value.type == ZX_FUNCTION ? zx_call(r, value, NULL, 0) : value;
}

ZxValue chart_text_join(ZxRuntime *r, ZxValue first, const char *separator,
                        ZxValue last) {
  char *left = zx_to_utf8(r, first), *right = zx_to_utf8(r, last);
  ChartText text = {0};
  chart_append(&text, left);
  chart_append(&text, separator);
  chart_append(&text, right);
  free(left);
  free(right);
  return chart_finish(r, &text);
}

ZxValue chart_id(ZxRuntime *r, ZxValue id, const char *suffix) {
  char *base = zx_to_utf8(r, id);
  ChartText text = {0};
  chart_append(&text, base);
  chart_append(&text, suffix);
  free(base);
  return chart_finish(r, &text);
}

ZxValue chart_point_id(ZxRuntime *r, ZxValue id, size_t index) {
  char suffix[48];
  snprintf(suffix, sizeof suffix, "-point-%zu", index);
  return chart_id(r, id, suffix);
}

ZxValue chart_bounds(ZxRuntime *r, ZxValue id) {
  if (!r->bounds) {
    return zx_void();
  }
  char *name = zx_to_utf8(r, id);
  ZxValue bounds = r->bounds(r, name);
  free(name);
  return bounds;
}

int chart_visible(ZxRuntime *r, ZxValue plot) {
  if (!r->viewport) {
    return 0;
  }
  ZxValue box = chart_bounds(r, plot);
  double y = chart_number(r, box, "y");
  return y < chart_number(r, r->viewport(r), "height") &&
         y + chart_number(r, box, "height") > 0;
}

int chart_plot_point(ZxRuntime *r, ZxValue plot, ZxValue event, double width,
                     double height, ChartCoordinate *point) {
  ZxValue box = chart_bounds(r, plot);
  double box_width = chart_number(r, box, "width");
  double box_height = chart_number(r, box, "height");
  if (!(box_width > 0 && box_height > 0 && width > 0 && height > 0)) {
    return 0;
  }
  /* SVG viewBox uses centered, uniform scaling. Its origin includes the margin. */
  double scale = fmin(box_width / width, box_height / height);
  double x = chart_number(r, event, "clientX") - chart_number(r, box, "x");
  double y = chart_number(r, event, "clientY") - chart_number(r, box, "y");
  *point = (ChartCoordinate){(x - (box_width - width * scale) / 2) / scale - 4,
                             (y - (box_height - height * scale) / 2) / scale - 4};
  return isfinite(point->x) && isfinite(point->y);
}

ZxValue chart_view_box(ZxRuntime *r, double width, double height) {
  ChartText text = {0};
  chart_append(&text, "-4 -4 ");
  chart_append_point(&text, width, " ", height);
  return chart_finish(r, &text);
}

ZxValue chart_paragraph(ZxRuntime *r, ZxValue value) {
  return zx_ui_element(r, "p", NULL, 0, &value, 1);
}

ZxValue chart_div(ZxRuntime *r, const char *class_name, const ZxValue *children,
                  size_t count) {
  ZxUiProperty style = {"className", zx_utf8(r, class_name)};
  return zx_ui_element(r, "div", &style, 1, children, count);
}

ZxValue chart_scale(ZxRuntime *r, ZxValue top, ZxValue bottom, double axis,
                    double height) {
  ZxUiProperty properties[] = {{"className", zx_utf8(r, "value-chart-scale")},
                               {"width", zx_number(axis)},
                               {"height", zx_number(height)}};
  ZxValue children[] = {chart_paragraph(r, top),
                        chart_div(r, "value-chart-space", NULL, 0),
                        chart_paragraph(r, bottom)};
  return zx_ui_element(r, "div", properties, CHART_COUNT(properties), children,
                       CHART_COUNT(children));
}

ZxValue chart_dates(ZxRuntime *r, ZxValue first, ZxValue last) {
  ZxValue children[] = {chart_paragraph(r, first),
                        chart_div(r, "value-chart-space", NULL, 0),
                        chart_paragraph(r, last)};
  return chart_div(r, "value-chart-dates", children, CHART_COUNT(children));
}

ZxValue chart_detail(ZxRuntime *r, ZxValue id, ZxValue detail) {
  ZxUiProperty properties[] = {{"id", chart_id(r, id, "-detail")},
                               {"className", zx_utf8(r, "value-chart-detail")},
                               {"aria-live", zx_utf8(r, "polite")}};
  return zx_ui_element(r, "p", properties, CHART_COUNT(properties), &detail, 1);
}

static ZxValue grid_line(ZxRuntime *r, double y, double width) {
  ZxUiProperty properties[] = {{"x1", zx_number(0)},
                               {"y1", zx_number(y)},
                               {"x2", zx_number(width)},
                               {"y2", zx_number(y)}};
  return zx_ui_element(r, "line", properties, CHART_COUNT(properties), NULL, 0);
}

ZxValue chart_grid(ZxRuntime *r, double width, double height, ZxValue separators) {
  ZxUiProperty properties[] = {{"stroke", zx_utf8(r, "#dedede")},
                               {"stroke-width", zx_number(1)},
                               {"fill", zx_utf8(r, "none")},
                               {"aria-hidden", zx_utf8(r, "true")}};
  ZxUiProperty cuts = {"points", chart_grid_points(r, separators, height)};
  ZxValue children[] = {grid_line(r, 0, width), grid_line(r, height, width),
                        zx_ui_element(r, "polyline", &cuts, 1, NULL, 0)};
  return zx_ui_element(r, "g", properties, CHART_COUNT(properties), children,
                       separators.type == ZX_VOID ? 2 : 3);
}

ChartView chart_view(ZxValue self) {
  return (ChartView){self.heap->items[0], self.heap->items[1], self.heap->items[2]};
}

static ZxValue constant(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)r;
  (void)args;
  (void)count;
  return self.heap->items[0];
}

static ZxValue clear(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)args;
  (void)count;
  const ZxValue *capture = self.heap->items;
  return zx_boolean(chart_clear(r, capture[0], capture[1], zx_truth(capture[2])));
}

ZxValue chart_leave(ZxRuntime *r, ChartView view) {
  ZxValue captures[] = {view.state, chart_get(r, view.props, "id"), zx_boolean(1)};
  return zx_native_closure(r, clear, captures, CHART_COUNT(captures));
}

ZxValue chart_tooltip(ZxRuntime *r, ChartView view, ZxValue text,
                      ChartCoordinate point) {
  ZxValue id = chart_get(r, view.props, "id");
  ZxValue open = zx_boolean(text.type == ZX_STRING && text.heap->length != 0);
  ZxValue location = chart_coordinate(r, point);
  ZxValue captures[] = {view.state, id, zx_boolean(0)};
  ZxUiProperty properties[] = {
      {"id", chart_id(r, id, "-tooltip")},
      {"anchor", chart_id(r, id, "-plot")},
      {"within", id},
      {"open", zx_native_closure(r, constant, &open, 1)},
      {"text", zx_native_closure(r, constant, &text, 1)},
      {"point", zx_native_closure(r, constant, &location, 1)},
      {"onClose", zx_native_closure(r, clear, captures, CHART_COUNT(captures))}};
  ZxValue props = chart_object(r, properties, CHART_COUNT(properties));
  ZxRoots guard = {r->roots, &props, 1};
  r->roots = &guard;
  ZxValue tooltip = zx_call(r, view.tooltip, &props, 1);
  r->roots = guard.parent;
  return tooltip;
}

static ZxValue chart_root(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count,
                          const char *class_name, ZxNative render) {
  if (count != 2 || args[0].type != ZX_OBJECT || args[1].type != ZX_FUNCTION) {
    zx_error("chart view requires chart props and a tooltip component");
  }
  ZxValue props = args[0];
  ZxValue captures[] = {self.heap->items[0], props, args[1]};
  ZxValue content = zx_native_closure(r, render, captures, CHART_COUNT(captures));
  ZxUiProperty properties[] = {{"id", chart_get(r, props, "id")},
                               {"className", zx_utf8(r, class_name)},
                               {"role", zx_utf8(r, "group")},
                               {"aria-label", chart_get(r, props, "label")},
                               {"width", chart_get(r, props, "width")}};
  return zx_ui_element(r, "div", properties, CHART_COUNT(properties), &content, 1);
}

static ZxValue native_bars(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  return chart_root(r, self, args, count, "bar-chart", chart_render_bars);
}

static ZxValue native_values(ZxRuntime *r, ZxValue self, const ZxValue *args,
                             size_t count) {
  return chart_root(r, self, args, count, "value-chart", chart_render_values);
}

static ZxValue native_lines(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  return chart_root(r, self, args, count, "value-chart", chart_render_lines);
}

void zx_charts_view_register(ZxRuntime *r, ZxValue state) {
  zx_register_native_with_captures(r, "charts.barChart", native_bars, &state, 1);
  zx_register_native_with_captures(r, "charts.valueChart", native_values, &state, 1);
  zx_register_native_with_captures(r, "charts.lineChart", native_lines, &state, 1);
}
