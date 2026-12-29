#ifndef ZIRAN_CHARTS_X_KEYBOARD_H
#define ZIRAN_CHARTS_X_KEYBOARD_H

#include "x-frame.h"
#include <math.h>

static zx_value focus_value(zx_value dataset, zx_value config, size_t row) {
  zx_value data = chart_get(config, "data");
  if (!u_is_undefined(data)) {
    return chart_at(data, row);
  }
  zx_value entry = chart_at(dataset, row), getter = chart_get(config, "valueGetter"),
           key = chart_get(config, "dataKey");
  if (x_missing(entry)) {
    return zxv_undefined();
  }
  if (u_is_function(getter)) {
    return zxv_call1(getter, entry);
  }
  return x_missing(key) ? zxv_undefined() : zxv_get(entry, key);
}

static void speak(ChartText *text, zx_value part, zx_value connector) {
  if (x_missing(part)) {
    return;
  }
  zx_value value = chart_display_text(part);
  if (!u_length(value)) {
    return;
  }
  if (text->length) {
    chart_append_value(text, connector);
  }
  chart_append_value(text, value);
}

static zx_value focus_axis(zx_value props, zx_value series, int y) {
  zx_value axes = chart_get(props, y ? "yAxis" : "xAxis"),
           id = chart_get(series, y ? "yAxisId" : "xAxisId");
  for (size_t i = 0; i < chart_count(axes); i++) {
    zx_value axis = u_at(axes, i);
    if (x_missing(id) || zxv_equal(id, chart_get(axis, "id"))) {
      return axis;
    }
  }
  return zxv_undefined();
}

static zx_value focus_format(zx_value formatter, zx_value value) {
  if (u_is_function(formatter)) {
    return zxv_call2(formatter, value, zxv_record("location", zxv_string("tooltip")));
  }
  return value;
}

/* Announce the category and value of the focused row. Scatter describes
 * each coordinate with its own axis formatter. */
static zx_value focus_text(zx_value props, zx_value kind, size_t index, size_t row,
                           zx_value slice) {
  zx_value series = chart_at(chart_get(props, "series"), index),
           dataset = chart_get(props, "dataset");
  if (x_missing(series)) {
    return zxv_undefined();
  }
  zx_value item = focus_value(dataset, series, row),
           locale = chart_get(props, "localeText");
  zx_value connector = x_or(chart_get(locale, "a11yConnector"), zxv_string("; "));
  ChartText text = {zxv_undefined(), 0};
  int pie = u_is(kind, "pie"), radar = u_is(kind, "radar");
  if (u_is(kind, "scatter")) {
    speak(&text, x_label(series, "tooltip"), connector);
    for (int y = 0; y < 2; y++) {
      zx_value axis = focus_axis(props, series, y);
      speak(&text,
            focus_format(chart_get(axis, "valueFormatter"),
                         chart_get(item, y ? "y" : "x")),
            connector);
    }
    return chart_finish(&text);
  }
  if (radar) {
    zx_value config = chart_get(props, "radar"),
             metric = chart_at(chart_get(config, "metrics"), row);
    zx_value name = zxv_is_string(metric) ? metric : chart_get(metric, "name");
    speak(&text, focus_format(chart_get(config, "labelFormatter"), name), connector);
  } else if (!pie) {
    int y = u_is(kind, "bar") &&
            u_is(x_or(chart_get(props, "layout"), chart_get(series, "layout")),
                 "horizontal");
    zx_value axis = focus_axis(props, series, y);
    zx_value category =
        x_missing(axis) ? zxv_number(row) : focus_value(dataset, axis, row);
    zx_value type = chart_get(axis, "scaleType"),
             format = chart_get(axis, "valueFormatter");
    if (u_is_function(format) ||
        (!x_missing(axis) && !u_is(type, "point") && !u_is(type, "band") &&
         (!x_missing(type) || !u_is(kind, "bar")))) {
      speak(&text, focus_format(format, category), connector);
    }
  }
  speak(&text, x_label(pie ? item : series, "tooltip"), connector);
  zx_value value = pie ? chart_get(item, "value") : item,
           formatter = chart_get(series, "valueFormatter");
  zx_value written = zxv_undefined();
  if (pie && !x_missing(slice)) {
    written = chart_get(slice, "formattedValue");
  } else if (x_missing(value)) {
    written = x_or(chart_get(locale, "a11yNoValue"), zxv_string("no value"));
  } else if (u_is_function(formatter)) {
    written = zxv_call2(formatter, item, zxv_record("dataIndex", zxv_number(row)));
  } else {
    written =
        zxv_is_number(value) && floor(zxv_as_number(value)) == zxv_as_number(value)
            ? x_tick_text(zxv_as_number(value), 0, 1, 1)
            : value;
  }
  speak(&text, written, connector);
  return chart_finish(&text);
}

static int focus_length(zx_value props, zx_value series) {
  zx_value data = chart_get(series, "data");
  if (u_is_undefined(data)) {
    data = chart_get(props, "dataset");
  }
  return (int)chart_count(data);
}

static int hidden_slice(zx_value props, zx_value id, int row) {
  zx_value hidden = chart_get(props, "hiddenItems");
  for (size_t i = 0; i < chart_count(hidden); i++) {
    zx_value item = u_at(hidden, i);
    if (zxv_equal(chart_get(item, "seriesId"), id) &&
        x_number(item, "dataIndex", -1) == row) {
      return 1;
    }
  }
  return 0;
}

/* Pointer focus can be held without showing the indicator. Keyboard navigation
 * reveals it, and Tab leaves the selected item available for the next visit. */
static int focus_visible(zx_value current) {
  return !x_missing(current) && !zxv_truth(chart_at(current, 2));
}

static int focus_series(zx_value props, zx_value focus, zx_value id, size_t row) {
  zx_value all = chart_get(props, "series"), current = chart_get(focus, "current");
  size_t count = chart_count(all);
  int pie = u_is(chart_get(focus, "kind"), "pie"), axis = x_missing(id);
  /* A click along the axis keeps the active series if it still has this row.
   * Check it first, then search in display order if the item changed. */
  size_t preferred = x_missing(current) ? count : (size_t)u_int(current, 0);
  for (size_t at = 0; at <= count; at++) {
    size_t i = at ? at - 1 : preferred;
    if (i >= count || (at && i == preferred)) {
      continue;
    }
    zx_value series = u_at(all, i), key = x_series_id(series, i);
    if ((axis || zxv_equal(id, key)) && row < (size_t)focus_length(props, series) &&
        (pie || !x_series_hidden(props, key))) {
      return (int)i;
    }
  }
  return -1;
}

static zx_value hide_focus(zx_value state, zx_value args) {
  (void)args;
  zx_value current = u_at(state, 0);
  if (focus_visible(current)) {
    zxv_call1(u_at(state, 1),
              zxv_list(u_at(current, 0), u_at(current, 1), zxv_boolean(1)));
    return zxv_boolean(1);
  }
  return zxv_boolean(0);
}

/* Activation is opt-in. The topmost rendered mark has priority over a
 * line or area, and a pie returns the same slice detail as a pointer click. */
static zx_value key_activate(zx_value self, zx_value event) {
  zx_value props = u_at(self, 0), kind = u_at(self, 1),
           current = u_at(u_at(self, 2), 0);
  if (!focus_visible(current) || zxv_truth(chart_get(event, "repeat")) ||
      !zxv_truth(
          chart_get(chart_get(props, "experimentalFeatures"), "keyboardActivation"))) {
    return zxv_boolean(0);
  }
  size_t index = u_int(current, 0), row = u_int(current, 1);
  zx_value series = chart_at(chart_get(props, "series"), index);
  if (x_missing(series)) {
    return zxv_boolean(0);
  }
  zx_value id = x_series_id(series, index),
           item =
               zxv_record("type", kind, "seriesId", id, "dataIndex", zxv_number(row));
  zx_value click = chart_get(props, "onItemClick");
  int line = u_is(kind, "line"), radar = u_is(kind, "radar");
  if (line || radar) {
    zx_value show = chart_get(series, "showMark");
    int mark = radar ? !zxv_truth(chart_get(series, "hideMark")) : zxv_truth(show);
    if (line && u_is_function(show)) {
      mark = zxv_truth(chart_get(u_at(self, 3), "mark"));
    }
    if (line && (u_is(show, "start") || u_is(show, "end"))) {
      mark = row == (u_is(show, "start") ? 0 : focus_length(props, series) - 1);
    }
    click = mark ? chart_get(props, "onMarkClick") : zxv_undefined();
    if (!u_is_function(click) && line) {
      click = chart_get(props, "onLineClick");
    }
    if (!u_is_function(click) && (radar || zxv_truth(chart_get(series, "area")))) {
      click = chart_get(props, "onAreaClick");
    }
  }
  int axis = radar && u_is_function(chart_get(props, "onAxisClick"));
  if (axis) {
    x_radar_axis(props, event, row);
  }
  if (!u_is_function(click)) {
    return zxv_boolean(axis);
  }
  if (u_is(kind, "pie")) {
    zx_value detail = chart_get(u_at(self, 3), "slice");
    if (x_missing(detail)) {
      return zxv_boolean(0);
    }
    zxv_call3(click, event, item, detail);
  } else {
    zxv_call2(click, event, item);
  }
  return zxv_boolean(1);
}

static zx_value chart_key_move(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), key = chart_get(event, "key"), props = u_at(self, 0),
           kind = u_at(self, 1), state = u_at(self, 2);
  if (u_is(key, "Enter") || u_is(key, " ")) {
    return key_activate(self, event);
  }
  int ctrl =
      zxv_truth(chart_get(event, "ctrlKey")) || zxv_truth(chart_get(event, "metaKey"));
  int home = u_is(key, "Home"), end = u_is(key, "End"), next = u_is(key, "ArrowRight"),
      back = u_is(key, "ArrowLeft");
  int up = u_is(key, "ArrowUp"), down = u_is(key, "ArrowDown"),
      first = u_is(key, "PageUp") || (ctrl && home),
      last = u_is(key, "PageDown") || (ctrl && end);
  if (zxv_truth(chart_get(event, "altKey")) ||
      zxv_truth(chart_get(event, "shiftKey")) || (ctrl && !home && !end) ||
      !(next || back || home || end || up || down || first || last)) {
    return zxv_boolean(0);
  }
  zx_value all = chart_get(props, "series"), current = u_at(state, 0);
  int count = (int)chart_count(all),
      index = x_missing(current) ? -1 : u_int(current, 0),
      row = x_missing(current) ? -1 : u_int(current, 1);
  int pie = u_is(kind, "pie"), radar = u_is(kind, "radar"), maximum = 0;
  if (!count) {
    return zxv_boolean(1);
  }
  int direction = down || last || ((back || end) && index < 0 && !first) ? -1 : 1;
  if (first || last || index < 0 || index >= count) {
    index = direction > 0 ? 0 : count - 1;
  } else if (up || down) {
    index = (index + direction + count) % count;
  }
  int limit = 0;
  int switching = up || down || first || last;
  int shared = !switching && !pie && !u_is(kind, "scatter");
  for (int i = 0; shared && i < count; i++) {
    zx_value series = u_at(all, i);
    int n = focus_length(props, series);
    if (n > maximum && !x_series_hidden(props, x_series_id(series, i))) {
      maximum = n;
    }
  }
  for (int i = 0; i < count; i++) {
    zx_value series = u_at(all, index);
    limit = focus_length(props, series);
    if (limit && (pie || !x_series_hidden(props, x_series_id(series, index)))) {
      break;
    }
    limit = 0;
    index = (index + direction + count) % count;
  }
  if (!limit) {
    return zxv_boolean(1);
  }
  if (shared) {
    limit = maximum;
  }
  if (home) {
    row = 0;
  } else if (end) {
    row = limit - 1;
  } else if (row < 0) {
    row = back || down ? limit - 1 : 0;
  } else if (next || back) {
    row += next ? 1 : -1;
  }
  if (radar && !switching) {
    row = (row + limit) % limit;
  }
  row = row < 0 ? 0 : row >= limit ? limit - 1 : row;
  if (pie) {
    zx_value id = x_series_id(u_at(all, index), index);
    for (int i = 0; hidden_slice(props, id, row); i++) {
      if (i >= limit) {
        return zxv_boolean(1);
      }
      row += back || end || down ? -1 : 1;
      if (switching) {
        row = (row + limit) % limit;
      }
      if (row < 0 || row >= limit) {
        return zxv_boolean(1);
      }
    }
  }
  if (!focus_visible(current) || index != u_int(current, 0) ||
      row != u_int(current, 1)) {
    zxv_call1(u_at(state, 1), zxv_list(zxv_number(index), zxv_number(row)));
  }
  return zxv_boolean(1);
}

/* Keep a stable tab stop when the announcement changes. */
static void chart_keyboard(zx_value props, zx_value state, zx_value kind, zx_value id,
                           zx_value nodes, zx_value focus) {
  if (zxv_truth(chart_get(props, "disableKeyboardNavigation")) || x_missing(kind)) {
    return;
  }
  zx_value current = u_at(state, 0), message = zxv_undefined();
  if (!x_missing(current)) {
    message = focus_text(props, kind, u_int(current, 0), u_int(current, 1),
                         chart_get(focus, "slice"));
  }
  zx_value proxy = u_node("div", "MuiCharts-keyboard", zxv_array());
  u_attr(proxy, "role", zxv_string(zxv_truth(message) ? "img" : "none"));
  u_attr(proxy, "id", chart_get(focus, "id"));
  u_attr(proxy, "onBlurCapture", zxv_bind(hide_focus, state));
  u_attr(proxy, "tabIndex", zxv_number(0));
  u_attr(proxy, "onKeyDown",
         zxv_bind(chart_key_move, zxv_list(props, kind, state, focus)));
  u_attr(proxy, "style",
         zxv_string(
             "position:absolute;inset:0;width:100%;height:100%;pointer-events:none"));
  u_push(nodes, proxy);
  zx_value status = u_node("div", "MuiCharts-announcement",
                           zxv_truth(message) ? zxv_list(message) : zxv_array());
  u_attr(status, "role", zxv_string("status"));
  u_attr(status, "aria-live", zxv_string("polite"));
  u_attr(status, "aria-atomic", zxv_string("true"));
  u_attr(status, "style",
         zxv_string("position:absolute;width:1px;height:1px;overflow:hidden;clip-path:"
                    "inset(50%);pointer-events:none"));
  if (zxv_truth(message)) {
    zx_value label = chart_id(id, "-voice");
    u_attr(status, "id", label);
    u_attr(proxy, "aria-labelledby", label);
  }
  u_push(nodes, status);
}
#endif
