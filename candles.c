#include "view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const double price_height = 170;
static const double volume_height = 56;
static const double volume_gap = 8;

typedef struct {
  ZxValue state, props, id, plot, rows, selection;
  double width, height;
} CandleEvents;

static ZxValue chart_render_candles(ZxRuntime *r, ZxValue self,
                                    const ZxValue *args, size_t count);

static ZxValue candle_color(ZxRuntime *r, ZxValue props, const char *name,
                            const char *fallback) {
  ZxValue value = chart_value(r, props, name);
  return value.type == ZX_STRING ? value : zx_utf8(r, fallback);
}

static int candle_volume_on(ZxRuntime *r, ZxValue props, ZxValue rows) {
  ZxValue option = chart_value(r, props, "volume");
  if (option.type == ZX_BOOLEAN) {
    return zx_truth(option);
  }
  for (size_t i = 0; i < chart_count(rows); i++) {
    if (chart_get(r, chart_at(rows, i), "volume").type == ZX_NUMBER) {
      return 1;
    }
  }
  return 0;
}

static CandleEvents candle_events(ZxRuntime *r, ZxValue capture) {
  return (CandleEvents){chart_get(r, capture, "state"),
                        chart_get(r, capture, "props"),
                        chart_get(r, capture, "id"),
                        chart_get(r, capture, "plot"),
                        chart_get(r, capture, "rows"),
                        chart_get(r, capture, "selection"),
                        chart_number(r, capture, "width"),
                        chart_number(r, capture, "height")};
}

static double candle_index_at(ZxRuntime *r, CandleEvents events, ZxValue event) {
  ChartCoordinate point;
  double count = (double)chart_count(events.rows);
  if (!count ||
      !chart_plot_point(r, events.plot, event, events.width, events.height, &point)) {
    return -1;
  }
  if (point.x < 0 || point.x >= events.width) {
    return -1;
  }
  return fmax(0, fmin(count - 1, floor(point.x * count / events.width)));
}

static double candle_cursor(ZxRuntime *r, CandleEvents events) {
  double count = (double)chart_count(events.rows);
  double index = chart_number(r, events.selection, "index");
  if (index >= 0 && index < count) {
    return index;
  }
  index = chart_number(r, chart_inspection(r, events.state, events.id), "index");
  return index >= 0 && index < count ? index : -1;
}

static ZxValue candle_select(ZxRuntime *r, CandleEvents events, double index) {
  chart_inspect(r, events.state, events.id, zx_utf8(r, ""), index, 1);
  ZxValue selection = chart_selection(r, zx_utf8(r, ""), index);
  zx_call(r, chart_get(r, events.props, "onSelect"), &selection, 1);
  return zx_boolean(1);
}

static ZxValue candle_hover(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  CandleEvents events = candle_events(r, self.heap->items[0]);
  if (!count || chart_is(chart_get(r, args[0], "pointerType"), "touch") ||
      zx_truth(chart_get(r, chart_inspection(r, events.state, events.id), "pinned"))) {
    return zx_boolean(0);
  }
  return zx_boolean(chart_inspect(r, events.state, events.id, zx_utf8(r, ""),
                                  candle_index_at(r, events, args[0]), 0));
}

static ZxValue candle_click(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  CandleEvents events = candle_events(r, self.heap->items[0]);
  /* Keyboard or screen-reader activation uses the current cursor. A pointer
     hit resolves the exact candle from plot coordinates. */
  double index = candle_cursor(r, events);
  if (count && chart_number(r, args[0], "detail") != 0) {
    index = candle_index_at(r, events, args[0]);
  }
  if (index < 0) {
    index = chart_count(events.rows) ? 0 : -1;
  }
  return index < 0 ? zx_boolean(0) : candle_select(r, events, index);
}

static ZxValue candle_key(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  if (!count || zx_truth(chart_get(r, args[0], "ctrlKey")) ||
      zx_truth(chart_get(r, args[0], "altKey"))) {
    return zx_boolean(0);
  }
  CandleEvents events = candle_events(r, self.heap->items[0]);
  double length = (double)chart_count(events.rows);
  if (!length) {
    return zx_boolean(0);
  }
  ZxValue key = chart_get(r, args[0], "key");
  double index = candle_cursor(r, events);
  if (index < 0) {
    index = 0;
  }
  if (chart_is(key, "ArrowLeft")) {
    index = fmax(0, index - 1);
  } else if (chart_is(key, "ArrowRight")) {
    index = fmin(length - 1, index + 1);
  } else if (chart_is(key, "Home")) {
    index = 0;
  } else if (chart_is(key, "End")) {
    index = length - 1;
  } else if (chart_is(key, "Enter") || chart_is(key, " ")) {
    return candle_select(r, events, index);
  } else {
    return zx_boolean(0);
  }
  return candle_select(r, events, index);
}

static ZxValue candle_detail(ZxRuntime *r, ZxValue rows, double picked) {
  ZxValue candle = picked >= 0 ? chart_at(rows, (size_t)picked) : zx_void();
  if (candle.type == ZX_VOID) {
    return zx_utf8(r, "");
  }
  ChartText text = {0};
  char *time = zx_to_utf8(r, chart_get(r, candle, "time"));
  chart_append(&text, time);
  free(time);
  double open = chart_number(r, candle, "open"), high = chart_number(r, candle, "high"),
         low = chart_number(r, candle, "low"), close = chart_number(r, candle, "close");
  if (isfinite(open) && isfinite(high) && isfinite(low) && isfinite(close)) {
    chart_append(&text, " O");
    chart_append_number(&text, open);
    chart_append(&text, " H");
    chart_append_number(&text, high);
    chart_append(&text, " L");
    chart_append_number(&text, low);
    chart_append(&text, " C");
    chart_append_number(&text, close);
    ZxValue volume = chart_get(r, candle, "volume");
    if (volume.type == ZX_NUMBER && isfinite(volume.number)) {
      chart_append(&text, " V");
      chart_append_number(&text, volume.number);
    }
  }
  return chart_finish(r, &text);
}

static double candle_body_width(double width, double count) {
  return fmax(1, fmin(13, floor(width / count) - 2));
}

static ZxValue candle_marks(ZxRuntime *r, CandleEvents events, ZxValue up, ZxValue down,
                            double minimum, double maximum, int volume,
                            double volume_max) {
  double count = (double)chart_count(events.rows);
  ZxValue *marks = chart_allocate((size_t)count, sizeof(*marks));
  double body = candle_body_width(events.width, count);
  for (size_t i = 0; i < (size_t)count; i++) {
    ZxValue candle = chart_at(events.rows, i);
    double open = chart_number(r, candle, "open"), high = chart_number(r, candle, "high"),
           low = chart_number(r, candle, "low"), close = chart_number(r, candle, "close");
    if (!isfinite(open) || !isfinite(high) || !isfinite(low) || !isfinite(close)) {
      marks[i] = zx_ui_element(r, "g", NULL, 0, NULL, 0);
      continue;
    }
    double center = ((double)i + 0.5) * events.width / count;
    ZxValue color = close >= open ? up : down;
    double top = chart_y(open, minimum, maximum, price_height),
           bottom = chart_y(close, minimum, maximum, price_height);
    ZxUiProperty wick[] = {{"x1", zx_number(center)},
                           {"y1", zx_number(chart_y(high, minimum, maximum, price_height))},
                           {"x2", zx_number(center)},
                           {"y2", zx_number(chart_y(low, minimum, maximum, price_height))},
                           {"stroke", color},
                           {"stroke-width", zx_number(1)},
                           {"aria-hidden", zx_utf8(r, "true")}};
    ZxUiProperty shape[] = {{"x", zx_number(center - body / 2)},
                            {"y", zx_number(fmin(top, bottom))},
                            {"width", zx_number(body)},
                            {"height", zx_number(fmax(1, fabs(bottom - top)))},
                            {"fill", color},
                            {"aria-hidden", zx_utf8(r, "true")}};
    ZxValue parts[3];
    size_t part_count = 2;
    parts[0] = zx_ui_element(r, "line", wick, CHART_COUNT(wick), NULL, 0);
    parts[1] = zx_ui_element(r, "rect", shape, CHART_COUNT(shape), NULL, 0);
    ZxValue bar = chart_get(r, candle, "volume");
    if (volume && bar.type == ZX_NUMBER && isfinite(bar.number)) {
      double height = fmax(1, floor(bar.number * volume_height / volume_max));
      ZxUiProperty column[] = {{"x", zx_number(center - body / 2)},
                               {"y",
                                zx_number(price_height + volume_gap + volume_height -
                                          height)},
                               {"width", zx_number(body)},
                               {"height", zx_number(height)},
                               {"fill", color},
                               {"fill-opacity", zx_number(0.45)},
                               {"aria-hidden", zx_utf8(r, "true")}};
      parts[2] = zx_ui_element(r, "rect", column, CHART_COUNT(column), NULL, 0);
      part_count = 3;
    }
    marks[i] = zx_ui_element(r, "g", NULL, 0, parts, part_count);
  }
  ZxValue result = zx_array(r, marks, (size_t)count);
  free(marks);
  return result;
}

static ZxValue candle_outline(ZxRuntime *r, CandleEvents events, double index,
                              double minimum, double maximum) {
  ZxValue candle = chart_at(events.rows, (size_t)index);
  double count = (double)chart_count(events.rows);
  double body = candle_body_width(events.width, count);
  double center = (index + 0.5) * events.width / count;
  double top = chart_y(chart_number(r, candle, "high"), minimum, maximum, price_height),
         bottom = chart_y(chart_number(r, candle, "low"), minimum, maximum, price_height);
  ZxUiProperty properties[] = {{"x", zx_number(center - body / 2 - 1)},
                               {"y", zx_number(top - 1)},
                               {"width", zx_number(body + 2)},
                               {"height", zx_number(fmax(body, bottom - top) + 2)},
                               {"fill", zx_utf8(r, "none")},
                               {"stroke", zx_utf8(r, "#4f46e5")},
                               {"stroke-width", zx_number(1)},
                               {"rx", zx_number(2)},
                               {"aria-hidden", zx_utf8(r, "true")}};
  return zx_ui_element(r, "rect", properties, CHART_COUNT(properties), NULL, 0);
}

static ZxValue candle_target(ZxRuntime *r, CandleEvents events, ZxValue label,
                             ZxValue detail, ZxValue click, ZxValue key) {
  ZxUiProperty properties[] = {{"id", chart_id(r, events.id, "-target")},
                               {"x", zx_number(-4)},
                               {"y", zx_number(-4)},
                               {"width", zx_number(events.width)},
                               {"height", zx_number(events.height)},
                               {"fill", zx_utf8(r, "#000000")},
                               {"fill-opacity", zx_number(0)},
                               {"role", zx_utf8(r, "button")},
                               {"tabIndex", zx_number(0)},
                               {"aria-label", label},
                               {"aria-valuetext", detail},
                               {"aria-describedby", chart_id(r, events.id, "-help")},
                               {"onClick", click},
                               {"onKeyDown", key}};
  return zx_ui_element(r, "rect", properties, CHART_COUNT(properties), NULL, 0);
}

static ZxValue chart_render_candles(ZxRuntime *r, ZxValue self, const ZxValue *args,
                                    size_t count) {
  (void)args;
  (void)count;
  ChartView view = chart_view(self);

  enum { ROWS, SELECTED, LABEL, HELP, FIRST, LAST, EVENT, ROW, DATES, DETAIL, HINT,
         TOOLTIP, COUNT };

  ZxValue held[COUNT] = {0};
  ZxRoots guard = {r->roots, held, COUNT};
  r->roots = &guard;
  held[ROWS] = chart_value(r, view.props, "rows");
  held[SELECTED] = chart_value(r, view.props, "selected");
  held[LABEL] = chart_value(r, view.props, "label");
  held[HELP] = chart_value(r, view.props, "help");
  held[FIRST] = chart_value(r, view.props, "firstLabel");
  held[LAST] = chart_value(r, view.props, "lastLabel");
  double available = chart_value(r, view.props, "width").number;
  size_t length = chart_count(held[ROWS]);
  int volume = candle_volume_on(r, view.props, held[ROWS]);
  double minimum = INFINITY, maximum = -INFINITY, volume_max = 1;
  for (size_t i = 0; i < length; i++) {
    ZxValue candle = chart_at(held[ROWS], i);
    minimum = fmin(minimum, chart_number(r, candle, "low"));
    maximum = fmax(maximum, chart_number(r, candle, "high"));
    if (volume) {
      volume_max = fmax(volume_max, chart_number(r, candle, "volume"));
    }
  }
  if (!isfinite(minimum) || !isfinite(maximum) || minimum > maximum) {
    minimum = 0;
    maximum = 1;
  }
  double height = price_height + (volume ? volume_gap + volume_height : 0);
  char top_label[64], bottom_label[64];
  zx_format_number(maximum, top_label, sizeof top_label);
  zx_format_number(minimum, bottom_label, sizeof bottom_label);
  double axis_width = fmax(40, fmax(strlen(top_label), strlen(bottom_label)) * 7);
  double width = fmax(16, floor(available) - 34 - axis_width);
  ZxValue id = chart_get(r, view.props, "id");
  ZxValue plot_id = chart_id(r, id, "-plot");
  ZxUiProperty capture[] = {{"state", view.state},       {"props", view.props},
                            {"id", id},                  {"plot", plot_id},
                            {"rows", held[ROWS]},        {"selection", held[SELECTED]},
                            {"width", zx_number(width)}, {"height", zx_number(height)}};
  held[EVENT] = chart_object(r, capture, CHART_COUNT(capture));
  CandleEvents events = candle_events(r, held[EVENT]);
  double selected = chart_number(r, held[SELECTED], "index");
  int picked = selected >= 0 && selected < (double)length;
  ZxValue inspected = chart_inspection(r, view.state, id);
  double inspected_index = chart_number(r, inspected, "index");
  int hovered = inspected_index >= 0 && inspected_index < (double)length;
  ZxValue up = candle_color(r, view.props, "up", "#15803d");
  ZxValue down = candle_color(r, view.props, "down", "#dc2626");
  ZxValue click = zx_native_closure(r, candle_click, held + EVENT, 1);
  ZxValue key = zx_native_closure(r, candle_key, held + EVENT, 1);
  ZxValue hover = zx_native_closure(r, candle_hover, held + EVENT, 1);
  ZxValue detail = candle_detail(r, held[ROWS], picked ? selected : -1);
  ZxValue layers[4];
  size_t layer_count = 0;
  if (chart_visible(r, plot_id)) {
    layers[layer_count++] = chart_grid(r, width, price_height, zx_void());
    layers[layer_count++] = candle_marks(r, events, up, down, minimum, maximum, volume,
                                         volume_max);
    if (picked) {
      layers[layer_count++] = candle_outline(r, events, selected, minimum, maximum);
    }
    layers[layer_count++] = candle_target(r, events, held[LABEL], detail, click, key);
  }
  ZxUiProperty svg[] = {{"id", plot_id},
                        {"width", zx_number(width)},
                        {"height", zx_number(height)},
                        {"viewBox", chart_view_box(r, width, height)},
                        {"aria-label", held[LABEL]},
                        {"onPointerMove", hover},
                        {"onPointerLeave", chart_leave(r, view)}};
  ZxValue row[] = {chart_scale(r, zx_number(maximum), zx_number(minimum), axis_width,
                               height),
                   zx_ui_element(r, "svg", svg, CHART_COUNT(svg), layers, layer_count)};
  held[ROW] = chart_div(r, "value-chart-row", row, CHART_COUNT(row));
  held[DATES] = chart_dates(r, held[FIRST], held[LAST]);
  if (detail.type == ZX_STRING && detail.heap->length) {
    held[DETAIL] = chart_detail(r, id, detail);
  }
  ZxUiProperty help[] = {{"id", chart_id(r, id, "-help")},
                         {"className", zx_utf8(r, "value-chart-detail")}};
  held[HINT] = zx_ui_element(r, "p", help, CHART_COUNT(help), held + HELP, 1);
  ChartCoordinate point = {0, 0};
  ZxValue text = zx_utf8(r, "");
  if (hovered) {
    text = candle_detail(r, held[ROWS], inspected_index);
    point = (ChartCoordinate){
        (inspected_index + 0.5) * width / (double)length,
        chart_y(chart_number(r, chart_at(held[ROWS], (size_t)inspected_index), "high"),
                minimum, maximum, price_height)};
  }
  held[TOOLTIP] = chart_tooltip(r, view, text, point);
  ZxValue result = zx_array(r, held + ROW, COUNT - ROW);
  r->roots = guard.parent;
  return result;
}

static ZxValue native_candles(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  if (count != 2 || args[0].type != ZX_OBJECT || args[1].type != ZX_FUNCTION) {
    zx_error("chart view requires chart props and a tooltip component");
  }
  ZxValue props = args[0];
  ZxValue captures[] = {self.heap->items[0], props, args[1]};
  ZxValue content = zx_native_closure(r, chart_render_candles, captures,
                                      CHART_COUNT(captures));
  ZxUiProperty properties[] = {{"id", chart_get(r, props, "id")},
                               {"className", zx_utf8(r, "value-chart")},
                               {"role", zx_utf8(r, "group")},
                               {"aria-label", chart_get(r, props, "label")},
                               {"width", chart_get(r, props, "width")}};
  return zx_ui_element(r, "div", properties, CHART_COUNT(properties), &content, 1);
}

void zx_charts_candles_register(ZxRuntime *r, ZxValue state) {
  zx_register_native_with_captures(r, "charts.candleChart", native_candles, &state, 1);
}
