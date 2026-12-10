#include "view.h"

#include <math.h>
#include <stdlib.h>

static const double line_height = 170;

typedef struct {
  ZxValue state, props, id, plot, rows, selection;
  double width;
} LinePlot;

static LinePlot line_plot(ZxRuntime *r, ZxValue self) {
  const ZxValue *items = self.heap->items;
  return (LinePlot){items[0],       items[1], chart_get(r, items[1], "id"),
                    items[2],       items[3], items[4],
                    items[5].number};
}

static ZxValue select_line(ZxRuntime *r, LinePlot plot, ZxValue selection) {
  chart_inspect(r, plot.state, plot.id, chart_get(r, selection, "id"),
                chart_number(r, selection, "index"), 1);
  zx_call(r, chart_get(r, plot.props, "onSelect"), &selection, 1);
  return zx_boolean(1);
}

static ZxValue line_at(ZxRuntime *r, LinePlot plot, ZxValue event, ZxValue preference) {
  ChartCoordinate point;
  if (!chart_plot_point(r, plot.plot, event, plot.width, line_height, &point)) {
    return chart_selection(r, zx_utf8(r, ""), -1);
  }
  return chart_nearest_series(r, plot.rows, preference, point.x, point.y,
                              plot.width - 8, line_height - 8, 14);
}

static ZxValue line_hover(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  LinePlot plot = line_plot(r, self);
  if (!count || chart_is(chart_get(r, args[0], "pointerType"), "touch") ||
      zx_truth(chart_get(r, chart_inspection(r, plot.state, plot.id), "pinned"))) {
    return zx_boolean(0);
  }
  ZxValue pick = line_at(r, plot, args[0], chart_selection(r, zx_utf8(r, ""), -1));
  return zx_boolean(chart_inspect(r, plot.state, plot.id, chart_get(r, pick, "id"),
                                  chart_number(r, pick, "index"), 0));
}

static ZxValue line_click(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  LinePlot plot = line_plot(r, self);
  if (!count || chart_number(r, args[0], "detail") == 0) {
    return select_line(
        r, plot, chart_series_key(r, plot.rows, plot.selection, zx_utf8(r, "Enter")));
  }
  ZxValue pick = line_at(r, plot, args[0], plot.selection);
  return chart_number(r, pick, "index") >= 0 ? select_line(r, plot, pick)
                                             : zx_boolean(0);
}

static ZxValue line_key(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  if (!count || zx_truth(chart_get(r, args[0], "ctrlKey")) ||
      zx_truth(chart_get(r, args[0], "altKey"))) {
    return zx_boolean(0);
  }
  ZxValue key = chart_get(r, args[0], "key");
  const char *supported[] = {"ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown",
                             "Home",      "End",        "Enter",   " "};
  for (size_t i = 0; i < CHART_COUNT(supported); i++) {
    if (chart_is(key, supported[i])) {
      LinePlot plot = line_plot(r, self);
      return select_line(r, plot, chart_series_key(r, plot.rows, plot.selection, key));
    }
  }
  return zx_boolean(0);
}

static ZxValue series_point(ZxRuntime *r, ZxValue row, ZxValue selection) {
  ZxValue points = chart_get(r, row, "points");
  return chart_at(points,
                  chart_slot(chart_number(r, selection, "index"), chart_count(points)));
}

static ZxValue series_label(ZxRuntime *r, ZxValue row, ZxValue point) {
  return row.type == ZX_VOID || point.type == ZX_VOID
             ? zx_utf8(r, "")
             : chart_text_join(r, chart_get(r, row, "label"), " · ",
                               chart_get(r, point, "label"));
}

static ptrdiff_t axis_row(ZxRuntime *r, ZxValue rows, ptrdiff_t selected) {
  if (selected >= 0) {
    return selected;
  }
  ptrdiff_t first = -2;
  for (size_t i = 0; i < chart_count(rows); i++) {
    if (chart_count(chart_get(r, chart_at(rows, i), "points"))) {
      if (first >= 0) {
        return -1;
      }
      first = (ptrdiff_t)i;
    }
  }
  return first;
}

static ZxValue strokes_for(ZxRuntime *r, ZxValue state, ZxValue rows, double width) {
  ZxValue cache = chart_get(r, state, "lineCache");
  ZxValue previous = chart_get(r, cache, "rows");
  if (previous.type == ZX_ARRAY && rows.type == ZX_ARRAY &&
      previous.heap == rows.heap && chart_number(r, cache, "width") == width) {
    return chart_get(r, cache, "strokes");
  }
  ZxValue strokes = chart_series_strokes(r, rows, width, line_height - 8);
  ZxUiProperty properties[] = {
      {"rows", rows}, {"width", zx_number(width)}, {"strokes", strokes}};
  zx_set(r, state, zx_utf8(r, "lineCache"),
         chart_object(r, properties, CHART_COUNT(properties)));
  return strokes;
}

static ZxValue line_paths(ZxRuntime *r, ZxValue strokes) {
  size_t count = chart_count(strokes);
  ZxValue *paths = chart_allocate(count, sizeof(*paths));
  for (size_t i = 0; i < count; i++) {
    ZxValue stroke = chart_at(strokes, i);
    ZxUiProperty props[] = {{"d", chart_get(r, stroke, "path")},
                            {"fill", zx_utf8(r, "none")},
                            {"stroke", chart_get(r, stroke, "color")},
                            {"stroke-width", chart_get(r, stroke, "width")},
                            {"stroke-linecap", zx_utf8(r, "round")},
                            {"aria-hidden", zx_utf8(r, "true")}};
    paths[i] = zx_ui_element(r, "path", props, CHART_COUNT(props), NULL, 0);
  }
  ZxValue result = zx_array(r, paths, count);
  free(paths);
  return result;
}

static ZxValue line_selected(ZxRuntime *r, double width, ZxValue row, ZxValue point) {
  if (point.type == ZX_VOID) {
    return zx_void();
  }
  ZxUiProperty props[] = {
      {"cx", zx_number(chart_series_x(r, point, width - 8))},
      {"cy", zx_number(chart_series_y(r, row, point, line_height - 8))},
      {"r", zx_number(4)},
      {"fill", chart_get(r, row, "color")},
      {"aria-hidden", zx_utf8(r, "true")}};
  return zx_ui_element(r, "circle", props, CHART_COUNT(props), NULL, 0);
}

static ZxValue line_target(ZxRuntime *r, LinePlot plot, ZxValue label, ZxValue detail,
                           ZxValue click, ZxValue key) {
  ZxUiProperty props[] = {{"id", chart_id(r, plot.id, "-target")},
                          {"x", zx_number(-4)},
                          {"y", zx_number(-4)},
                          {"width", zx_number(plot.width)},
                          {"height", zx_number(line_height)},
                          {"fill", zx_utf8(r, "#000000")},
                          {"fill-opacity", zx_number(0)},
                          {"role", zx_utf8(r, "button")},
                          {"tabIndex", zx_number(0)},
                          {"aria-label", label},
                          {"aria-valuetext", detail},
                          {"aria-describedby", chart_id(r, plot.id, "-help")},
                          {"onClick", click},
                          {"onKeyDown", key}};
  return zx_ui_element(r, "rect", props, CHART_COUNT(props), NULL, 0);
}

ZxValue chart_render_lines(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  (void)args;
  (void)count;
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

  ZxValue held[COUNT] = {0};
  ZxRoots guard = {r->roots, held, COUNT};
  r->roots = &guard;
  held[ROWS] = chart_value(r, view.props, "rows");
  held[SELECTION] = chart_value(r, view.props, "selected");
  held[LABEL] = chart_value(r, view.props, "label");
  held[FIRST] = chart_value(r, view.props, "firstLabel");
  held[LAST] = chart_value(r, view.props, "lastLabel");
  held[HELP] = chart_value(r, view.props, "help");
  held[CONTENT] = chart_get(r, view.props, "children");
  double available = chart_value(r, view.props, "width").number;
  ZxValue rows = held[ROWS], selection = held[SELECTION];
  ptrdiff_t selected = chart_series_selection(r, rows, selection);
  ptrdiff_t axis = axis_row(r, rows, selected);
  ZxValue axis_series = chart_at(rows, (size_t)axis);
  ZxValue top = axis >= 0 ? chart_get(r, axis_series, "topLabel")
                          : zx_utf8(r, axis == -2 ? "" : "100%");
  ZxValue bottom = axis >= 0 ? chart_get(r, axis_series, "bottomLabel")
                             : zx_utf8(r, axis == -2 ? "" : "0%");
  double axis_width = fmax(40, fmax(top.heap->length, bottom.heap->length) * 7);
  double width = fmax(16, floor(available) - 34 - axis_width);
  ZxValue id = chart_get(r, view.props, "id");
  ZxValue plot_id = chart_id(r, id, "-plot");
  LinePlot plot = {view.state, view.props, id, plot_id, rows, selection, width};
  ZxValue row = chart_at(rows, (size_t)selected);
  ZxValue point = series_point(r, row, selection);
  ZxValue detail = series_label(r, row, point);
  ZxValue inspected = chart_inspection(r, view.state, id);
  ZxValue inspected_selection = chart_selection(r, chart_get(r, inspected, "key"),
                                                chart_number(r, inspected, "index"));
  ptrdiff_t inspected_index = chart_series_selection(r, rows, inspected_selection);
  ZxValue inspected_row = chart_at(rows, (size_t)inspected_index);
  ZxValue inspected_point = series_point(r, inspected_row, inspected_selection);
  ChartCoordinate location = {0, 0};
  if (inspected_point.type != ZX_VOID) {
    location = (ChartCoordinate){
        chart_series_x(r, inspected_point, width - 8) + 4,
        chart_series_y(r, inspected_row, inspected_point, line_height - 8) + 4};
  }
  ZxValue captures[] = {view.state, view.props, plot_id,
                        rows,       selection,  zx_number(width)};
  ZxUiProperty props[] = {{"id", plot_id},
                          {"width", zx_number(width)},
                          {"height", zx_number(line_height)},
                          {"viewBox", chart_view_box(r, width, line_height)},
                          {"aria-label", held[LABEL]},
                          {"onPointerMove", zx_native_closure(r, line_hover, captures,
                                                              CHART_COUNT(captures))},
                          {"onPointerLeave", chart_leave(r, view)}};
  ZxValue layers[4];
  size_t layer_count = 0;
  if (chart_visible(r, plot_id)) {
    layers[layer_count++] = chart_grid(r, width - 8, line_height - 8, zx_void());
    layers[layer_count++] = line_paths(r, strokes_for(r, view.state, rows, width - 8));
    layers[layer_count++] = line_selected(r, width, row, point);
    layers[layer_count++] =
        line_target(r, plot, held[LABEL], detail,
                    zx_native_closure(r, line_click, captures, CHART_COUNT(captures)),
                    zx_native_closure(r, line_key, captures, CHART_COUNT(captures)));
  }
  ZxValue children[] = {
      chart_scale(r, top, bottom, axis_width, line_height),
      zx_ui_element(r, "svg", props, CHART_COUNT(props), layers, layer_count)};
  held[ROW] = chart_div(r, "value-chart-row", children, CHART_COUNT(children));
  held[DATES] = chart_dates(r, held[FIRST], held[LAST]);
  if (detail.heap->length) {
    held[DETAIL] = chart_detail(r, id, detail);
  }
  ZxUiProperty help[] = {{"id", chart_id(r, id, "-help")},
                         {"className", zx_utf8(r, "value-chart-detail")}};
  held[HINT] = zx_ui_element(r, "p", help, CHART_COUNT(help), held + HELP, 1);
  held[TOOLTIP] =
      chart_tooltip(r, view, series_label(r, inspected_row, inspected_point), location);
  ZxValue result = zx_array(r, held + ROW, COUNT - ROW);
  r->roots = guard.parent;
  return result;
}
