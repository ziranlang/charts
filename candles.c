#include "view.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const double price_height = 170;
static const double volume_height = 56;
static const double volume_gap = 8;

typedef struct {
  zx_value state, props, id, plot, rows, selection;
  double width, height;
} CandleEvents;

static zx_value chart_render_candles(zx_value self, zx_value args);

static zx_value candle_color(zx_value props, const char *name, const char *fallback) {
  zx_value value = chart_value(props, name);
  return zxv_is_string(value) ? value : zxv_string(fallback);
}

static int candle_volume_on(zx_value props, zx_value rows) {
  zx_value option = chart_value(props, "volume");
  if (chart_is_boolean(option)) {
    return zxv_truth(option);
  }
  for (size_t i = 0; i < chart_count(rows); i++) {
    if (zxv_is_number(chart_get(chart_at(rows, i), "volume"))) {
      return 1;
    }
  }
  return 0;
}

static CandleEvents candle_events(zx_value capture) {
  return (CandleEvents){
      chart_get(capture, "state"),    chart_get(capture, "props"),
      chart_get(capture, "id"),       chart_get(capture, "plot"),
      chart_get(capture, "rows"),     chart_get(capture, "selection"),
      chart_number(capture, "width"), chart_number(capture, "height")};
}

static double candle_index_at(CandleEvents events, zx_value event) {
  ChartCoordinate point;
  double count = (double)chart_count(events.rows);
  if (!count ||
      !chart_plot_point(events.plot, event, events.width, events.height, &point)) {
    return -1;
  }
  if (point.x < 0 || point.x >= events.width) {
    return -1;
  }
  return chart_max(0, chart_min(count - 1, floor(point.x * count / events.width)));
}

static double candle_cursor(CandleEvents events) {
  double count = (double)chart_count(events.rows);
  double index = chart_number(events.selection, "index");
  if (index >= 0 && index < count) {
    return index;
  }
  index = chart_number(chart_inspection(events.state, events.id), "index");
  return index >= 0 && index < count ? index : -1;
}

static zx_value candle_select(CandleEvents events, double index) {
  chart_inspect(events.state, events.id, zxv_string(""), index, 1);
  zx_value selection = chart_selection(zxv_string(""), index);
  zxv_call1(chart_get(events.props, "onSelect"), selection);
  return zxv_boolean(1);
}

static zx_value candle_hover(zx_value self, zx_value args) {
  CandleEvents events = candle_events(self);
  if (!chart_count(args) ||
      chart_is(chart_get(u_at(args, 0), "pointerType"), "touch") ||
      zxv_truth(chart_get(chart_inspection(events.state, events.id), "pinned"))) {
    return zxv_boolean(0);
  }
  return zxv_boolean(chart_inspect(events.state, events.id, zxv_string(""),
                                   candle_index_at(events, u_at(args, 0)), 0));
}

static zx_value candle_click(zx_value self, zx_value args) {
  CandleEvents events = candle_events(self);
  /* Keyboard or screen-reader activation uses the current cursor. A pointer
     hit resolves the exact candle from plot coordinates. */
  double index = candle_cursor(events);
  if (chart_count(args) && chart_number(u_at(args, 0), "detail") != 0) {
    index = candle_index_at(events, u_at(args, 0));
  }
  if (index < 0) {
    index = chart_count(events.rows) ? 0 : -1;
  }
  return index < 0 ? zxv_boolean(0) : candle_select(events, index);
}

static zx_value candle_key(zx_value self, zx_value args) {
  if (!chart_count(args) || zxv_truth(chart_get(u_at(args, 0), "ctrlKey")) ||
      zxv_truth(chart_get(u_at(args, 0), "altKey"))) {
    return zxv_boolean(0);
  }
  CandleEvents events = candle_events(self);
  double length = (double)chart_count(events.rows);
  if (!length) {
    return zxv_boolean(0);
  }
  zx_value key = chart_get(u_at(args, 0), "key");
  double index = candle_cursor(events);
  if (index < 0) {
    index = 0;
  }
  if (chart_is(key, "ArrowLeft")) {
    index = chart_max(0, index - 1);
  } else if (chart_is(key, "ArrowRight")) {
    index = chart_min(length - 1, index + 1);
  } else if (chart_is(key, "Home")) {
    index = 0;
  } else if (chart_is(key, "End")) {
    index = length - 1;
  } else if (chart_is(key, "Enter") || chart_is(key, " ")) {
    return candle_select(events, index);
  } else {
    return zxv_boolean(0);
  }
  return candle_select(events, index);
}

static zx_value candle_detail(zx_value rows, double picked) {
  zx_value candle = picked >= 0 ? chart_at(rows, (size_t)picked) : zxv_undefined();
  if (u_is_undefined(candle)) {
    return zxv_string("");
  }
  ChartText text = {zxv_undefined(), 0};
  chart_append_value(&text, chart_display_text(chart_get(candle, "time")));
  double open = chart_number(candle, "open"), high = chart_number(candle, "high"),
         low = chart_number(candle, "low"), close = chart_number(candle, "close");
  if (u_is_finite(open) && u_is_finite(high) && u_is_finite(low) &&
      u_is_finite(close)) {
    chart_append(&text, " O");
    chart_append_number(&text, open);
    chart_append(&text, " H");
    chart_append_number(&text, high);
    chart_append(&text, " L");
    chart_append_number(&text, low);
    chart_append(&text, " C");
    chart_append_number(&text, close);
    zx_value volume = chart_get(candle, "volume");
    if (zxv_is_number(volume) && u_is_finite(u_value_number(volume))) {
      chart_append(&text, " V");
      chart_append_number(&text, u_value_number(volume));
    }
  }
  return chart_finish(&text);
}

static double candle_body_width(double width, double count) {
  return chart_max(1, chart_min(13, floor(width / count) - 2));
}

static zx_value candle_marks(CandleEvents events, zx_value up, zx_value down,
                             double minimum, double maximum, int volume,
                             double volume_max) {
  double count = (double)chart_count(events.rows);
  zx_value *marks = chart_allocate((size_t)count, sizeof(*marks));
  double body = candle_body_width(events.width, count);
  for (size_t i = 0; i < (size_t)count; i++) {
    zx_value candle = chart_at(events.rows, i);
    double open = chart_number(candle, "open"), high = chart_number(candle, "high"),
           low = chart_number(candle, "low"), close = chart_number(candle, "close");
    if (!u_is_finite(open) || !u_is_finite(high) || !u_is_finite(low) ||
        !u_is_finite(close)) {
      marks[i] = chart_element("g", NULL, 0, NULL, 0);
      continue;
    }
    double center = ((double)i + 0.5) * events.width / count;
    zx_value color = close >= open ? up : down;
    double top = chart_y(open, minimum, maximum, price_height),
           bottom = chart_y(close, minimum, maximum, price_height);
    ChartProperty wick[] = {
        {"x1", zxv_number(center)},
        {"y1", zxv_number(chart_y(high, minimum, maximum, price_height))},
        {"x2", zxv_number(center)},
        {"y2", zxv_number(chart_y(low, minimum, maximum, price_height))},
        {"stroke", color},
        {"stroke-width", zxv_number(1)},
        {"aria-hidden", zxv_string("true")}};
    ChartProperty shape[] = {{"x", zxv_number(center - body / 2)},
                             {"y", zxv_number(chart_min(top, bottom))},
                             {"width", zxv_number(body)},
                             {"height", zxv_number(chart_max(1, fabs(bottom - top)))},
                             {"fill", color},
                             {"aria-hidden", zxv_string("true")}};
    zx_value parts[3];
    size_t part_count = 2;
    parts[0] = chart_element("line", wick, CHART_COUNT(wick), NULL, 0);
    parts[1] = chart_element("rect", shape, CHART_COUNT(shape), NULL, 0);
    zx_value bar = chart_get(candle, "volume");
    if (volume && zxv_is_number(bar) && u_is_finite(u_value_number(bar))) {
      double height =
          chart_max(1, floor(u_value_number(bar) * volume_height / volume_max));
      ChartProperty column[] = {
          {"x", zxv_number(center - body / 2)},
          {"y", zxv_number(price_height + volume_gap + volume_height - height)},
          {"width", zxv_number(body)},
          {"height", zxv_number(height)},
          {"fill", color},
          {"fill-opacity", zxv_number(0.45)},
          {"aria-hidden", zxv_string("true")}};
      parts[2] = chart_element("rect", column, CHART_COUNT(column), NULL, 0);
      part_count = 3;
    }
    marks[i] = chart_element("g", NULL, 0, parts, part_count);
  }
  zx_value result = u_array(marks, (size_t)count);
  free(marks);
  return result;
}

static zx_value candle_outline(CandleEvents events, double index, double minimum,
                               double maximum) {
  zx_value candle = chart_at(events.rows, (size_t)index);
  double count = (double)chart_count(events.rows);
  double body = candle_body_width(events.width, count);
  double center = (index + 0.5) * events.width / count;
  double top = chart_y(chart_number(candle, "high"), minimum, maximum, price_height),
         bottom = chart_y(chart_number(candle, "low"), minimum, maximum, price_height);
  ChartProperty properties[] = {
      {"x", zxv_number(center - body / 2 - 1)},
      {"y", zxv_number(top - 1)},
      {"width", zxv_number(body + 2)},
      {"height", zxv_number(chart_max(body, bottom - top) + 2)},
      {"fill", zxv_string("none")},
      {"stroke", zxv_string("#4f46e5")},
      {"stroke-width", zxv_number(1)},
      {"rx", zxv_number(2)},
      {"aria-hidden", zxv_string("true")}};
  return chart_element("rect", properties, CHART_COUNT(properties), NULL, 0);
}

static zx_value candle_target(CandleEvents events, zx_value label, zx_value detail,
                              zx_value click, zx_value key) {
  ChartProperty properties[] = {{"id", chart_id(events.id, "-target")},
                                {"x", zxv_number(-4)},
                                {"y", zxv_number(-4)},
                                {"width", zxv_number(events.width)},
                                {"height", zxv_number(events.height)},
                                {"fill", zxv_string("#000000")},
                                {"fill-opacity", zxv_number(0)},
                                {"role", zxv_string("button")},
                                {"tabIndex", zxv_number(0)},
                                {"aria-label", label},
                                {"aria-valuetext", detail},
                                {"aria-describedby", chart_id(events.id, "-help")},
                                {"onClick", click},
                                {"onKeyDown", key}};
  return chart_element("rect", properties, CHART_COUNT(properties), NULL, 0);
}

static zx_value chart_render_candles(zx_value self, zx_value args) {
  (void)args;
  ChartView view = chart_view(self);

  enum {
    ROWS,
    SELECTED,
    LABEL,
    HELP,
    FIRST,
    LAST,
    EVENT,
    ROW,
    DATES,
    DETAIL,
    HINT,
    TOOLTIP,
    COUNT
  };

  zx_value held[COUNT];
  for (size_t i = 0; i < COUNT; i++) {
    held[i] = zxv_undefined();
  }
  held[ROWS] = chart_value(view.props, "rows");
  held[SELECTED] = chart_value(view.props, "selected");
  held[LABEL] = chart_value(view.props, "label");
  held[HELP] = chart_value(view.props, "help");
  held[FIRST] = chart_value(view.props, "firstLabel");
  held[LAST] = chart_value(view.props, "lastLabel");
  double available = u_value_number(chart_value(view.props, "width"));
  size_t length = chart_count(held[ROWS]);
  int volume = candle_volume_on(view.props, held[ROWS]);
  double minimum = CHART_INFINITY, maximum = -CHART_INFINITY, volume_max = 1;
  for (size_t i = 0; i < length; i++) {
    zx_value candle = chart_at(held[ROWS], i);
    minimum = chart_min(minimum, chart_number(candle, "low"));
    maximum = chart_max(maximum, chart_number(candle, "high"));
    if (volume) {
      volume_max = chart_max(volume_max, chart_number(candle, "volume"));
    }
  }
  if (!u_is_finite(minimum) || !u_is_finite(maximum) || minimum > maximum) {
    minimum = 0;
    maximum = 1;
  }
  double height = price_height + (volume ? volume_gap + volume_height : 0);
  size_t top_length = u_length(zxv_to_string(zxv_number(maximum)));
  size_t bottom_length = u_length(zxv_to_string(zxv_number(minimum)));
  double axis_width = chart_max(40, chart_max(top_length, bottom_length) * 7);
  double width = chart_max(16, floor(available) - 34 - axis_width);
  zx_value id = chart_get(view.props, "id");
  zx_value plot_id = chart_id(id, "-plot");
  ChartProperty capture[] = {{"state", view.state},
                             {"props", view.props},
                             {"id", id},
                             {"plot", plot_id},
                             {"rows", held[ROWS]},
                             {"selection", held[SELECTED]},
                             {"width", zxv_number(width)},
                             {"height", zxv_number(height)}};
  held[EVENT] = chart_object(capture, CHART_COUNT(capture));
  CandleEvents events = candle_events(held[EVENT]);
  double selected = chart_number(held[SELECTED], "index");
  int picked = selected >= 0 && selected < (double)length;
  zx_value inspected = chart_inspection(view.state, id);
  double inspected_index = chart_number(inspected, "index");
  int hovered = inspected_index >= 0 && inspected_index < (double)length;
  zx_value up = candle_color(view.props, "up", "#15803d");
  zx_value down = candle_color(view.props, "down", "#dc2626");
  zx_value click = zxv_bind(candle_click, held[EVENT]);
  zx_value key = zxv_bind(candle_key, held[EVENT]);
  zx_value hover = zxv_bind(candle_hover, held[EVENT]);
  zx_value detail = candle_detail(held[ROWS], picked ? selected : -1);
  zx_value layers[4];
  size_t layer_count = 0;
  if (chart_visible(plot_id)) {
    layers[layer_count++] = chart_grid(width, price_height, zxv_undefined());
    layers[layer_count++] =
        candle_marks(events, up, down, minimum, maximum, volume, volume_max);
    if (picked) {
      layers[layer_count++] = candle_outline(events, selected, minimum, maximum);
    }
    layers[layer_count++] = candle_target(events, held[LABEL], detail, click, key);
  }
  ChartProperty svg[] = {{"id", plot_id},
                         {"width", zxv_number(width)},
                         {"height", zxv_number(height)},
                         {"viewBox", chart_view_box(width, height)},
                         {"aria-label", held[LABEL]},
                         {"onPointerMove", hover},
                         {"onPointerLeave", chart_leave(view)}};
  zx_value row[] = {
      chart_scale(zxv_number(maximum), zxv_number(minimum), axis_width, height),
      chart_element("svg", svg, CHART_COUNT(svg), layers, layer_count)};
  held[ROW] = chart_div("value-chart-row", row, CHART_COUNT(row));
  held[DATES] = chart_dates(held[FIRST], held[LAST]);
  if (zxv_is_string(detail) && u_length(detail)) {
    held[DETAIL] = chart_detail(id, detail);
  }
  ChartProperty help[] = {{"id", chart_id(id, "-help")},
                          {"className", zxv_string("value-chart-detail")}};
  held[HINT] = chart_element("p", help, CHART_COUNT(help), held + HELP, 1);
  ChartCoordinate point = {0, 0};
  zx_value text = zxv_string("");
  if (hovered) {
    text = candle_detail(held[ROWS], inspected_index);
    point.x = (inspected_index + 0.5) * width / (double)length;
    point.y =
        chart_y(chart_number(chart_at(held[ROWS], (size_t)inspected_index), "high"),
                minimum, maximum, price_height);
  }
  held[TOOLTIP] = chart_tooltip(view, text, point);
  zx_value result = u_array(held + ROW, COUNT - ROW);
  return result;
}

zx_value chart_candles_view(zx_value props, zx_value tooltip) {
  return chart_root(props, tooltip, "value-chart", chart_render_candles);
}
