#ifndef ZIRAN_CHARTS_X_AXIS_EVENTS_H
#define ZIRAN_CHARTS_X_AXIS_EVENTS_H

#include "x-stack.h"
#include <math.h>

/* BarChart and LineChart compute disableAxisListener from the guides and
 * tooltip trigger. ScatterChart forwards the supplied flag unchanged. */
zx_value x_axis_hover(zx_value props, zx_value hooks, int scatter) {
  zx_value state = zxv_call1(u_get(hooks, "state"), zxv_array());
  zx_value guides = chart_get(props, "axisHighlight");
  zx_value tip = chart_get(chart_get(props, "slotProps"), "tooltip");
  int disabled = scatter ? zxv_truth(chart_get(props, "disableAxisListener"))
                         : (u_is(chart_get(guides, "x"), "none") &&
                            u_is(chart_get(guides, "y"), "none") &&
                            !u_is(chart_get(tip, "trigger"), "axis"));
  int controlled = !u_is_undefined(chart_get(props, "highlightedAxis"));
  if (disabled || ((controlled || (scatter && x_missing(guides))) &&
                   !u_is(chart_get(tip, "trigger"), "axis") &&
                   !u_is_function(chart_get(props, "onHighlightedAxisChange")) &&
                   !u_is_function(chart_get(props, "onTooltipAxisChange")))) {
    return props;
  }
  zx_value own = zxv_object(), keys = zxv_keys(props);
  for (size_t i = 0; i < chart_count(keys); i++) {
    zx_value key = u_at(keys, i);
    zxv_set(own, key, zxv_get(props, key));
  }
  u_set(own, "__axisHover", u_at(state, 0));
  u_set(own, "__setAxisHover", u_at(state, 1));
  if (!controlled) {
    u_set(own, "highlightedAxis", u_at(state, 0));
  }
  return own;
}

/* Confirm monotonicity once. Unordered rows still use the original scan. */
static int axis_order(zx_value data) {
  size_t count = u_length(data);
  if (count < 16) {
    return 0;
  }
  double prev = u_value_number(u_at(data, 0));
  if (!u_is_finite(prev)) {
    return 0;
  }
  int direction = prev > u_value_number(u_at(data, count - 1)) ? -1 : 1;
  for (size_t i = 1; i < count; i++) {
    double value = u_value_number(u_at(data, i));
    if (!u_is_finite(value) || direction * (value - prev) < 0) {
      return 0;
    }
    prev = value;
  }
  return direction;
}

/* Retain scale parameters and the original rows after the frame is freed. */
static zx_value event_axes(XAxis *axes, size_t count, int given) {
  zx_value result = zxv_array();
  for (size_t i = 0; i < count; i++) {
    XAxis *axis = &axes[i];
    int ordinal = axis->band || axis->point;
    if ((!given && !ordinal) || !chart_count(axis->data)) {
      u_push(result, zxv_undefined());
      continue;
    }
    XScale scale = axis->scale;
    double step = fabs(scale.step);
    if (axis->point && !step) {
      step = fabs(scale.to - scale.from);
    }
    zx_value desc = zxv_record(
        "id", axis->id, "data", axis->data, "from", zxv_number(scale.from), "to",
        zxv_number(scale.to), "low", zxv_number(scale.low), "high",
        zxv_number(scale.high), "log", zxv_boolean(axis->logarithmic), "step",
        zxv_number(step), "point", zxv_boolean(ordinal && !scale.bandwidth), "reverse",
        zxv_boolean(axis->backwards));
    if (!ordinal) {
      u_number(desc, "constant", scale.constant);
    }
    u_push(result, desc);
  }
  return result;
}

/* A line and its area share the same nearest-row rules as axis events.
 * Determine the order only on first interaction, then reuse it for this draw. */
int x_numeric_row(zx_value axis, double part) {
  double target = x_invert_numeric(axis, part);
  if (!u_is_finite(target)) {
    return -1;
  }
  zx_value data = u_get(axis, "data");
  zx_value cached = u_get(axis, "order");
  int order;
  if (u_is_undefined(cached)) {
    order = axis_order(data);
    u_number(axis, "order", order);
  } else {
    order = (int)zxv_as_number(cached);
  }
  if (order) {
    /* Upper bound leaves the last equal value on the left. Equidistant
     * neighbors favor the larger value, then its last source row. */
    size_t low = 0, high = u_length(data);
    while (low < high) {
      size_t mid = low + (high - low) / 2;
      if (order * (u_value_number(u_at(data, mid)) - target) <= 0) {
        low = mid + 1;
      } else {
        high = mid;
      }
    }
    if (low == u_length(data)) {
      return (int)low - 1;
    }
    double right = u_value_number(u_at(data, low));
    if (low) {
      double left = u_value_number(u_at(data, low - 1));
      double a = fabs(left - target), b = fabs(right - target);
      if (a < b || (a == b && left > right)) {
        return (int)low - 1;
      }
    }
    if (low + 1 == u_length(data) || u_value_number(u_at(data, low + 1)) != right) {
      return (int)low;
    }
    high = u_length(data);
    while (low < high) {
      size_t mid = low + (high - low) / 2;
      if (u_value_number(u_at(data, mid)) == right) {
        low = mid + 1;
      } else {
        high = mid;
      }
    }
    return (int)low - 1;
  }
  int best = -1;
  double distance = CHART_INFINITY, previous = -CHART_INFINITY;
  for (size_t i = 0; i < u_length(data); i++) {
    double value = u_value_number(u_at(data, i)), d = fabs(target - value);
    if (u_is_finite(d) && (d < distance || (d == distance && value >= previous))) {
      distance = d;
      previous = value;
      best = (int)i;
    }
  }
  return best;
}

static int axis_row(zx_value axis, double coordinate) {
  if (x_missing(axis)) {
    return -1;
  }
  double from = u_num(axis, "from"), to = u_num(axis, "to"), step = u_num(axis, "step");
  if (from == to) {
    return -1;
  }
  if (step > 0) {
    int n = (int)u_length(u_get(axis, "data"));
    double shift = zxv_truth(u_get(axis, "point")) ? step / 2 : 0;
    int row = (int)floor((coordinate - fmin(from, to) + shift) / step);
    if (row < 0 || row >= n) {
      return -1;
    }
    return zxv_truth(u_get(axis, "reverse")) ? n - 1 - row : row;
  }
  double t = (coordinate - from) / (to - from);
  return x_numeric_row(axis, t);
}

static void axis_change(zx_value props, zx_value rows) {
  zx_value previous = u_get(props, "__axisHover");
  size_t i = 0;
  if (u_length(previous) == u_length(rows)) {
    for (; i < u_length(rows); i++) {
      zx_value a = u_at(previous, i), b = u_at(rows, i);
      if (!zxv_equal(u_get(a, "axisId"), u_get(b, "axisId")) ||
          u_num(a, "dataIndex") != u_num(b, "dataIndex")) {
        break;
      }
    }
    if (i == u_length(rows)) {
      return;
    }
  }
  zx_value highlight = chart_get(props, "onHighlightedAxisChange"),
           tip = chart_get(props, "onTooltipAxisChange");
  if (u_is_function(highlight)) {
    zxv_call1(highlight, rows);
  }
  if (u_is_function(tip)) {
    zxv_call1(tip, rows);
  }
  zxv_call1(u_get(props, "__setAxisHover"), rows);
}

/* Axis callbacks coexist with item handlers on the same SVG surface. */
enum { AXIS_MOVE, AXIS_CLICK, AXIS_LEAVE };

static zx_value axis_event(zx_value self, zx_value args) {
  zx_value context = u_at(self, 0), previous = u_at(self, 1), event = u_at(args, 0);
  if (u_is_function(previous)) {
    zxv_call1(previous, event);
  }
  zx_value props = u_get(context, "props");
  int action = u_int(self, 2);
  if (action == AXIS_LEAVE) {
    axis_change(props, zxv_array());
    return zxv_undefined();
  }
  zx_value box = chart_bounds(u_get(context, "id"));
  double x = u_num(event, "clientX") - x_number(box, "x", 0),
         y = u_num(event, "clientY") - x_number(box, "y", 0);
  zx_value xs = u_get(context, "x"), ys = u_get(context, "y");
  if (action == AXIS_CLICK) {
    zx_value keyboard = chart_get(props, "__keyboard");
    if (!x_missing(keyboard) && !u_is(chart_get(keyboard, "kind"), "scatter") &&
        x >= u_num(context, "left") && x <= u_num(context, "right") &&
        y >= u_num(context, "top") && y <= u_num(context, "bottom")) {
      int horizontal = u_is(chart_get(keyboard, "kind"), "bar") && x_layout(props);
      int selected = axis_row(chart_at(horizontal ? ys : xs, 0), horizontal ? y : x);
      zx_value pick = chart_get(keyboard, "pick");
      zx_value item = u_is_function(pick)
                          ? zxv_call2(pick, zxv_number(x), zxv_number(y))
                          : zxv_undefined();
      selected = (int)x_number(item, "dataIndex", selected);
      if (selected >= 0) {
        x_focus_select(props, chart_get(item, "seriesId"), selected);
      }
    }
    if (!u_is_function(chart_get(props, "onAxisClick"))) {
      return zxv_undefined();
    }
    zx_value axis = chart_at(xs, 0);
    int row = axis_row(axis, x), vertical = row < 0;
    if (vertical) {
      axis = chart_at(ys, 0);
      row = axis_row(axis, y);
    }
    if (row < 0) {
      return zxv_undefined();
    }
    zx_value value = u_at(u_get(axis, "data"), row);
    if (u_is_undefined(value)) {
      return zxv_undefined();
    }
    zx_value series = u_get(context, "series"), values = zxv_object();
    for (size_t i = 0; i < u_length(series); i++) {
      zx_value entry = u_at(series, i),
               key = chart_get(u_at(entry, 0), vertical ? "yAxisId" : "xAxisId");
      if (u_is_undefined(key) || zxv_equal(key, u_get(axis, "id"))) {
        zxv_set(values, zxv_to_string(u_at(entry, 1)), chart_at(u_at(entry, 2), row));
      }
    }
    return zxv_call2(u_get(props, "onAxisClick"), event,
                     zxv_record("dataIndex", zxv_number(row), "axisValue", value,
                                "seriesValues", values));
  }
  zx_value rows = zxv_array();
  if (x >= u_num(context, "left") && x <= u_num(context, "right") &&
      y >= u_num(context, "top") && y <= u_num(context, "bottom")) {
    for (int vertical = 0; vertical <= 1; vertical++) {
      zx_value axes = vertical ? ys : xs;
      for (size_t i = 0; i < u_length(axes); i++) {
        zx_value axis = u_at(axes, i);
        int row = axis_row(axis, vertical ? y : x);
        if (row >= 0) {
          u_push(rows,
                 zxv_record("axisId", u_get(axis, "id"), "dataIndex", zxv_number(row)));
        }
      }
    }
  }
  axis_change(props, rows);
  return zxv_undefined();
}

void x_axis_events(XFrame *frame, zx_value svg, XStacks *stacks) {
  zx_value props = frame->props;
  int click = u_is_function(chart_get(props, "onAxisClick")) ||
              (stacks && !x_missing(chart_get(props, "__keyboard"))),
      hover = u_is_function(chart_get(props, "__setAxisHover"));
  if (!click && !hover) {
    return;
  }
  zx_value series = zxv_array();
  if (u_is_function(chart_get(props, "onAxisClick")) && stacks) {
    for (size_t i = 0; i < stacks->count; i++) {
      XSeries *s = &stacks->series[i];
      u_push(series, zxv_list(s->config, s->id, s->data));
    }
  }
  zx_value context = zxv_record(
      "props", props, "id", frame->id, "series", series, "left",
      zxv_number(frame->left), "right", zxv_number(frame->right), "top",
      zxv_number(frame->top), "bottom", zxv_number(frame->bottom), "x",
      event_axes(frame->x, frame->x_count, chart_count(chart_get(props, "xAxis")) > 0),
      "y",
      event_axes(frame->y, frame->y_count, chart_count(chart_get(props, "yAxis")) > 0));
  const char *names[] = {"onClick", "onPointerMove", "onPointerLeave"};
  const int actions[] = {AXIS_CLICK, AXIS_MOVE, AXIS_LEAVE};
  for (int i = click ? 0 : 1; i < (hover ? 3 : 1); i++) {
    zx_value previous = chart_get(u_get(svg, "props"), names[i]);
    u_attr(svg, names[i],
           zxv_bind(axis_event, zxv_list(context, previous, zxv_number(actions[i]))));
  }
}
#endif
