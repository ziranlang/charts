#include "x-frame.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "x-gradients.h"
#include "x-keyboard.h"
#include "x-style.h"

int x_missing(zx_value value) {
  return u_is_undefined(value) || u_is_null(value);
}

zx_value x_or(zx_value value, zx_value otherwise) {
  return x_missing(value) ? otherwise : value;
}

double x_number(zx_value props, const char *name, double otherwise) {
  zx_value value = chart_get(props, name);
  return zxv_is_number(value) ? zxv_as_number(value) : otherwise;
}

void x_focus_select(zx_value props, zx_value id, size_t row) {
  zx_value focus = chart_get(props, "__keyboard");
  if (x_missing(focus)) {
    return;
  }
  zx_value current = chart_get(focus, "current");
  int selected = focus_series(props, focus, id, row);
  if (selected < 0) {
    return;
  }
  int visible =
      zxv_truth(chart_get(props, "focusItemOnClick")) || focus_visible(current);
  zxv_focus(u_get(focus, "id"));
  if (x_missing(current) || u_int(current, 0) != selected ||
      u_int(current, 1) != (int)row || focus_visible(current) != visible) {
    zxv_call1(u_get(focus, "set"),
              zxv_list(zxv_number(selected), zxv_number(row), zxv_boolean(!visible)));
  }
}

void x_focus_rect(zx_value focus, double x, double y, double width, double height) {
  zx_value rect = u_node("rect", "MuiCharts-focusIndicator", zxv_array());
  zx_value attrs = u_get(rect, "props");
  u_number(attrs, "x", x);
  u_number(attrs, "y", y);
  u_number(attrs, "width", width);
  u_number(attrs, "height", height);
  u_number(attrs, "rx", 3);
  u_number(attrs, "ry", 3);
  u_set(attrs, "stroke", zxv_string("currentColor"));
  u_number(attrs, "stroke-width", 2);
  u_set(attrs, "fill", zxv_string("none"));
  u_set(attrs, "pointer-events", zxv_string("none"));
  u_set(focus, "indicator", rect);
}

static int item_trigger(zx_value kind, zx_value trigger) {
  return u_is(trigger, "item") ||
         (x_missing(trigger) && (u_is(kind, "pie") || u_is(kind, "scatter")));
}

zx_value x_hover(zx_value props, zx_value hooks, zx_value kind) {
  zx_value state = zxv_call1(u_get(hooks, "state"), zxv_null());
  zx_value trigger =
      chart_get(chart_get(chart_get(props, "slotProps"), "tooltip"), "trigger");
  int radar = u_is(kind, "radar");
  zx_value spoke =
      radar ? zxv_call1(u_get(hooks, "state"), zxv_null()) : zxv_undefined();
  int follow = radar && (x_missing(trigger) || u_is(trigger, "axis")) &&
               !zxv_truth(chart_get(props, "loading"));
  int interactive = (item_trigger(kind, trigger) &&
                     (radar || u_is_undefined(chart_get(props, "tooltipItem")))) ||
                    u_is(chart_get(props, "highlight"), "series") ||
                    u_is_function(chart_get(props, "onHighlightChange")) ||
                    u_is_function(chart_get(props, "onTooltipItemChange"));
  zx_value all = chart_get(props, "series");
  if (u_is_undefined(chart_get(props, "highlightedItem"))) {
    for (size_t i = 0; i < chart_count(all) && !interactive; i++) {
      interactive = !x_missing(chart_get(u_at(all, i), "highlightScope"));
    }
  }
  if (interactive || follow) {
    zx_value own = zxv_object(), keys = zxv_keys(props);
    for (size_t i = 0; i < chart_count(keys); i++) {
      zx_value key = u_at(keys, i);
      zxv_set(own, key, zxv_get(props, key));
    }
    props = own;
    if (follow) {
      u_set(props, "__radarRow", u_at(spoke, 0));
      u_set(props, "__setRadarRow", u_at(spoke, 1));
    }
    if (!interactive) {
      return props;
    }
    u_set(props, "__itemHover", u_at(state, 0));
    u_set(props, "__setItemHover", u_at(state, 1));
    if (u_is_undefined(chart_get(props, "highlightedItem"))) {
      u_set(props, "highlightedItem", u_at(state, 0));
    }
  }
  return props;
}

void x_hover_events(zx_value props, zx_value svg, zx_value move, zx_value leave) {
  u_attr(svg, "onPointerMove", move);
  u_attr(svg, "onPointerLeave", leave);
  /* ZX captures a pointer with a down handler. Leave the press available to
   * the axis and mark click handlers when the chart provides either. */
  if (x_missing(chart_get(props, "__keyboard")) &&
      !u_is_function(chart_get(props, "onAxisClick")) &&
      !u_is_function(chart_get(props, "onItemClick")) &&
      !u_is_function(chart_get(props, "onAreaClick")) &&
      !u_is_function(chart_get(props, "onLineClick")) &&
      !u_is_function(chart_get(props, "onMarkClick"))) {
    u_attr(svg, "onPointerDown", move);
  }
}

static int same_point(zx_value a, zx_value b) {
  return zxv_equal(chart_get(a, "seriesId"), chart_get(b, "seriesId")) &&
         zxv_equal(chart_get(a, "dataIndex"), chart_get(b, "dataIndex"));
}

zx_value x_hover_change(zx_value props, zx_value item) {
  zx_value previous = chart_get(props, "__itemHover");
  zx_value tip = chart_get(props, "onTooltipItemChange"),
           highlight = chart_get(props, "onHighlightChange");
  if (!same_point(previous, item)) {
    if (u_is_function(tip) && x_missing(chart_get(props, "radar"))) {
      zxv_call1(tip, item);
    }
    zxv_call1(chart_get(props, "__setItemHover"), item);
  }
  if (u_is_function(highlight) &&
      !same_point(chart_get(props, "highlightedItem"), item)) {
    zxv_call1(highlight, item);
  }
  return zxv_undefined();
}

zx_value x_radar_axis(zx_value props, zx_value event, size_t row) {
  zx_value metrics = chart_get(chart_get(props, "radar"), "metrics"),
           metric = chart_at(metrics, row);
  zx_value name = zxv_is_string(metric) ? metric : chart_get(metric, "name");
  zx_value series = chart_get(props, "series"), values = zxv_object();
  if (x_missing(name)) {
    return zxv_undefined();
  }
  for (size_t i = 0; i < chart_count(series); i++) {
    zx_value config = u_at(series, i);
    zxv_set(values, zxv_to_string(x_series_id(config, i)),
            chart_at(chart_get(config, "data"), row));
  }
  return zxv_call2(chart_get(props, "onAxisClick"), event,
                   zxv_record("dataIndex", zxv_number(row), "axisValue", name,
                              "seriesValues", values));
}

/* The selected series owns the scope, including how other series fade. Resolve
 * it once per draw so each mark only compares its series and source row. */
XHighlight x_highlight(zx_value props, const char *type) {
  XHighlight result = {0};
  zx_value item = chart_get(props, "highlightedItem"), kind = chart_get(item, "type");
  if (x_missing(item) || (!x_missing(kind) && !u_is(kind, type))) {
    return result;
  }
  zx_value series = chart_get(props, "series"), id = chart_get(item, "seriesId");
  for (size_t i = 0; i < chart_count(series); i++) {
    zx_value config = u_at(series, i);
    if (!zxv_equal(id, x_series_id(config, i))) {
      continue;
    }
    zx_value scope = chart_get(config, "highlightScope");
    result.series = i;
    result.row = x_number(item, "dataIndex", -1);
    if (x_missing(scope) && !strcmp(type, "radar") &&
        u_is(chart_get(props, "highlight"), "series")) {
      result.whole = result.global = 1;
    } else {
      zx_value highlight = chart_get(scope, "highlight"),
               fade = chart_get(scope, "fade");
      result.whole = u_is(highlight, "series");
      result.item = u_is(highlight, "item");
      result.global = u_is(fade, "global");
      result.local = u_is(fade, "series");
    }
    break;
  }
  return result;
}

int x_emphasis(const XHighlight *scope, size_t series, double row) {
  if (series == scope->series) {
    if (scope->whole || (scope->item && row == scope->row)) {
      return X_HIGHLIGHT;
    }
    if (row == scope->row) {
      return X_NORMAL;
    }
    if (scope->local) {
      return X_FADE;
    }
  }
  return scope->global ? X_FADE : X_NORMAL;
}

void x_emphasis_attrs(zx_value props, int state, double opacity, int brightness) {
  if (state == X_HIGHLIGHT) {
    u_set(props, "data-highlighted", zxv_string("true"));
    if (brightness) {
      u_set(props, "filter",
            zxv_string(brightness == 140 ? "brightness(140%)" : "brightness(120%)"));
    }
  } else if (state == X_FADE) {
    u_set(props, "data-faded", zxv_string("true"));
    if (opacity < 1) {
      /* The portable SVG renderer takes alpha per paint. */
      u_number(props, "fill-opacity", opacity);
      u_number(props, "stroke-opacity", opacity);
    }
  }
}

/* The data of a series or an axis: its own, or a column of the dataset. */
zx_value x_dataset(zx_value dataset, zx_value config) {
  zx_value data = chart_get(config, "data"), key = chart_get(config, "dataKey");
  zx_value getter = chart_get(config, "valueGetter");
  if (!u_is_undefined(data) || (u_is_undefined(key) && !u_is_function(getter))) {
    return data;
  }
  if (!zxv_is_array(dataset)) {
    chart_error("MUI X Charts: `dataKey` and `valueGetter` need a `dataset`");
  }
  zx_value values = zxv_array();
  for (size_t i = 0; i < chart_count(dataset); i++) {
    zx_value row = u_at(dataset, i);
    u_push(values, u_is_function(getter) ? zxv_call1(getter, row) : zxv_get(row, key));
  }
  return values;
}

void x_text_size(zx_value text, double size, double weight, double *width,
                 double *height) {
  zx_value box = zxv_call3(zxv_native("window.textSize"), chart_display_text(text),
                           zxv_number(size), zxv_number(weight));
  *width = zxv_is_array(box) ? u_at_number(box, 0) : 0;
  /* The sizes of axes fit letters as tall as those of Roboto. */
  *height = zxv_is_array(box) ? chart_min(u_at_number(box, 1), size * 1.17) : 0;
}

/* fontSize is font-size. */
static zx_value css_name(zx_value name) {
  zx_value result = zxv_string("");
  for (size_t i = 0; i < u_length(name); i++) {
    unsigned code = u_code(name, i);
    if (code >= 'A' && code <= 'Z') {
      result = u_suffix(result, "-");
      code += 'a' - 'A';
    }
    result = zxv_concat(result, zxv_char(code));
  }
  return result;
}

static zx_value text_style(XText style) {
  zx_value css = u_pixels("font-size:", style.size, "px;"), keys;
  if (style.weight) {
    css = zxv_concat(css, u_pixels("font-weight:", style.weight, ";"));
  }
  if (!u_is_object(style.style)) {
    return css;
  }
  keys = zxv_keys(style.style);
  for (size_t i = 0; i < u_length(keys); i++) {
    zx_value key = u_at(keys, i), value = zxv_get(style.style, key);
    if (u_is(key, "angle") || u_is(key, "textAnchor") ||
        u_is(key, "dominantBaseline") || u_is(key, "fontSize") || x_missing(value)) {
      continue;
    }
    css =
        zxv_concat(u_suffix(zxv_concat(css, css_name(key)), ":"), zxv_to_string(value));
    if (zxv_is_number(value) && !u_is(key, "fontWeight") && !u_is(key, "opacity")) {
      css = u_suffix(css, "px");
    }
    css = u_suffix(css, ";");
  }
  return css;
}

/* The settings of the caller over those of the chart. */
static XText own_text(XText style, zx_value own) {
  style.style = own;
  style.size = x_number(own, "fontSize", style.size);
  style.weight = x_number(own, "fontWeight", style.weight);
  style.angle = x_number(own, "angle", style.angle);
  return style;
}

static zx_value anchor_of(XText style) {
  return x_or(chart_get(style.style, "textAnchor"), zxv_string(style.anchor));
}

static zx_value baseline_of(XText style) {
  return x_or(chart_get(style.style, "dominantBaseline"), zxv_string(style.baseline));
}

static zx_value text_line(XText style, zx_value line, double x, double y, double dy,
                          zx_value css) {
  zx_value props = zxv_object();
  if (style.angle) {
    ChartText turn = {zxv_undefined(), 0};
    chart_append(&turn, "rotate(");
    chart_append_number(&turn, style.angle);
    chart_append(&turn, ", ");
    chart_append_point(&turn, x, ", ", y);
    chart_append(&turn, ")");
    u_set(props, "transform", chart_finish(&turn));
  }
  u_number(props, "x", x);
  u_number(props, "y", y + dy);
  u_set(props, "text-anchor", anchor_of(style));
  u_set(props, "dominant-baseline", baseline_of(style));
  if (style.class_name) {
    u_set(props, "className", zxv_string(style.class_name));
  }
  u_set(props, "style", css);
  return u_element(zxv_string("text"), props, zxv_list(line));
}

static zx_value styled_text(XText style, zx_value text, double x, double y,
                            zx_value css) {
  zx_value lines = zxv_split(text, zxv_string("\n"));
  const size_t count = u_length(lines);
  if (count == 1) {
    return text_line(style, text, x, y, 0, css);
  }
  double width, height, down = 0;
  x_text_size(text, style.size, style.weight ? style.weight : 400, &width, &height);
  zx_value baseline = baseline_of(style);
  if (u_is(baseline, "central")) {
    down = -(double)(count - 1) / 2 * height;
  } else if (!u_is(baseline, "hanging") && !u_is(baseline, "text-before-edge")) {
    down = -(double)(count - 1) * height;
  }
  zx_value nodes = zxv_array();
  for (size_t i = 0; i < count; i++) {
    u_push(nodes,
           text_line(style, u_at(lines, i), x, y, down + (double)i * height, css));
  }
  return u_element(zxv_string("g"), zxv_object(), nodes);
}

zx_value x_text(XText style, zx_value text, double x, double y) {
  return styled_text(style, text, x, y, text_style(style));
}

/* Axes. */

static zx_value axis_configs(zx_value props, const char *name) {
  zx_value given = chart_get(props, name);
  return chart_count(given) ? given : zxv_list(zxv_object());
}

static int axis_position(zx_value config, int upright, size_t index) {
  zx_value position = chart_get(config, "position");
  if (x_missing(position)) {
    return index ? X_NONE : X_START;
  }
  return u_is(position, "none")                      ? X_NONE
         : u_is(position, upright ? "right" : "top") ? X_END
                                                     : X_START;
}

static zx_value numbers_until(size_t length) {
  zx_value numbers = zxv_array();
  for (size_t i = 0; i < length; i++) {
    u_push(numbers, zxv_number(i));
  }
  return numbers;
}

/* Hover and controlled tooltip selections use the same generated IDs as the axes. */
static zx_value axis_key(zx_value config, int given, int upright, size_t i) {
  zx_value id = chart_get(config, "id");
  if (!x_missing(id)) {
    return id;
  }
  if (!given) {
    return zxv_string(upright ? "DEFAULT_Y_AXIS_KEY" : "DEFAULT_X_AXIS_KEY");
  }
  return u_number_suffix(
      zxv_string(upright ? "defaultized-y-axis-" : "defaultized-x-axis-"), i, "");
}

/* AXES, with the space that they take from each side. POINTS makes the level axis
 * of the lines, whose usual scale is one of points. */
static XAxis *read_axes(XFrame *frame, int upright, int categories, int points,
                        size_t length, size_t *count) {
  const char *name = upright ? "yAxis" : "xAxis";
  zx_value configs = axis_configs(frame->props, name);
  const int given = chart_count(chart_get(frame->props, name)) > 0;
  zx_value dataset = chart_get(frame->props, "dataset");
  *count = chart_count(configs);
  XAxis *axes = chart_allocate(*count, sizeof *axes);
  double taken[] = {0, 0, 0};
  int occupied[] = {0, 0, 0};
  const double gap = x_number(frame->props, "axesGap", 0);
  for (size_t i = 0; i < *count; i++) {
    XAxis *axis = &axes[i];
    axis->config = u_at(configs, i);
    axis->id = axis_key(axis->config, given, upright, i);
    axis->upright = upright;
    zx_value type = chart_get(axis->config, "scaleType");
    if (u_is_undefined(type)) {
      /* A level axis that the chart names keeps its numbers unless the bars
       * hold it, and the bars always hold their categories in bands. The
       * axis that a chart of lines holds without any is one of points. */
      axis->band = categories && !points;
      axis->point = !given && !categories && points;
    } else {
      axis->band = u_is(type, "band");
      axis->point = u_is(type, "point");
      axis->logarithmic = u_is(type, "log");
    }
    axis->data = given ? x_dataset(dataset, axis->config) : numbers_until(length);
    if (axis->band && !zxv_is_array(axis->data)) {
      chart_error(upright ? "MUI X Charts: The y-axis should have a data property"
                          : "MUI X Charts: The x-axis should have a data property");
    }
    axis->colors = x_map(chart_get(axis->config, "colorMap"),
                         axis->band || axis->point ? axis->data : zxv_undefined(), 0,
                         zxv_undefined());
    axis->position = axis_position(axis->config, upright, i);
    axis->backwards = zxv_truth(chart_get(axis->config, "reverse"));
    const double usual =
        (upright ? 45 : 25) + (zxv_truth(chart_get(axis->config, "label")) ? 20 : 0);
    axis->size = x_number(axis->config, upright ? "width" : "height", usual);
    if (occupied[axis->position]) {
      taken[axis->position] += gap;
    }
    axis->offset = taken[axis->position];
    if (axis->position != X_NONE) {
      occupied[axis->position] = 1;
      taken[axis->position] += axis->size;
    }
    axis->low = CHART_INFINITY;
    axis->high = -CHART_INFINITY;
  }
  if (upright) {
    frame->left += taken[X_START];
    frame->right -= taken[X_END];
  } else {
    frame->bottom -= taken[X_START];
    frame->top += taken[X_END];
  }
  return axes;
}

static double margin(zx_value props, const char *side) {
  zx_value given = chart_get(props, "margin");
  return zxv_is_number(given) ? zxv_as_number(given) : x_number(given, side, 20);
}

/* Reads the sizes and axes of a chart. Fails while its size isn't known. SELF holds
 * the props, the id and the size that the window gave the chart. POINTS makes the
 * level axis of the lines, whose usual scale is one of points. */
static int open_frame(XFrame *frame, zx_value self, int categories_upright, int points,
                      size_t length) {
  memset(frame, 0, sizeof *frame);
  frame->props = u_at(self, 0);
  frame->id = u_at(self, 1);
  zx_value box = u_at(self, 2);
  if (!u_is_object(box)) {
    return 0;
  }
  frame->width = x_number(frame->props, "width", floor(u_num(box, "width")));
  frame->height = x_number(frame->props, "height", floor(u_num(box, "height")));
  if (!(frame->width > 0 && frame->height > 0)) {
    return 0;
  }
  frame->left = margin(frame->props, "left");
  frame->top = margin(frame->props, "top");
  frame->right = frame->width - margin(frame->props, "right");
  frame->bottom = frame->height - margin(frame->props, "bottom");
  frame->x = read_axes(frame, 0, !categories_upright && !points, points, length,
                       &frame->x_count);
  frame->y = read_axes(frame, 1, categories_upright, 0, length, &frame->y_count);
  frame->right = chart_max(frame->right, frame->left);
  frame->bottom = chart_max(frame->bottom, frame->top);
  return 1;
}

int x_open(XFrame *frame, zx_value self, int categories_upright, size_t length) {
  return open_frame(frame, self, categories_upright, 0, length);
}

int x_open_points(XFrame *frame, zx_value self, size_t length) {
  return open_frame(frame, self, 0, 1, length);
}

void x_close(XFrame *frame) {
  free(frame->x);
  free(frame->y);
}

size_t x_find_axis(XFrame *frame, int upright, zx_value id) {
  XAxis *axes = upright ? frame->y : frame->x;
  const size_t count = upright ? frame->y_count : frame->x_count;
  if (x_missing(id)) {
    return 0;
  }
  for (size_t i = 0; i < count; i++) {
    if (zxv_equal(axes[i].id, id)) {
      return i;
    }
  }
  chart_error(upright ? "MUI X Charts: a series names a y-axis that is missing"
                      : "MUI X Charts: a series names an x-axis that is missing");
  return 0;
}

void x_extend(XAxis *axis, double low, double high) {
  if (axis->logarithmic) {
    if (!(high > 0)) {
      return;
    }
    if (!(low > 0)) {
      low = high;
    }
  }
  if (u_is_finite(low) && low < axis->low) {
    axis->low = low;
  }
  if (u_is_finite(high) && high > axis->high) {
    axis->high = high;
  }
}

/* The numbers that a value axis shows: those of its series, wider up to round ones,
 * unless its own min and max say otherwise. */
static void value_domain(XAxis *axis, double size) {
  const double none = 0.0 / 0.0;
  const double min = x_number(axis->config, "min", none);
  const double max = x_number(axis->config, "max", none);
  double low = axis->low, high = axis->high;
  if (max == max && max < axis->low) {
    low = max;
  }
  if (min == min && min > axis->high) {
    high = min;
  }
  low = min == min ? min : low;
  high = max == max ? max : high;
  if (axis->logarithmic && (!(low > 0) || !(high >= low) || !u_is_finite(high))) {
    axis->low = axis->high = none;
    return;
  }
  const double span = fabs(high - low);
  const double least = x_number(axis->config, "tickMinStep", none);
  const double most = x_number(axis->config, "tickMaxStep", none);
  const double wanted = x_number(axis->config, "tickNumber", floor(fabs(size) / 50));
  axis->ticks = chart_min(least == least ? floor(span / least) : 999,
                          chart_max(most == most ? ceil(span / most) : 2, wanted));
  if (!u_is(chart_get(axis->config, "domainLimit"), "strict") && u_is_finite(low) &&
      u_is_finite(high)) {
    if (axis->logarithmic) {
      x_log_nice(&low, &high);
    } else {
      x_nice(&low, &high, axis->ticks);
    }
  }
  axis->low = min == min ? min : low;
  axis->high = max == max ? max : high;
}

static void scale_axes(XFrame *frame, XAxis *axes, size_t count) {
  for (size_t i = 0; i < count; i++) {
    XAxis *axis = &axes[i];
    double from = axis->upright ? frame->bottom : frame->left;
    double to = axis->upright ? frame->top : frame->right;
    if (axis->band) {
      /* A category axis keeps its own ends and reverses its categories instead. */
      axis->ticks = floor(fabs(to - from) / 50);
      axis->scale =
          x_band(axis->data, from, to, x_number(axis->config, "categoryGapRatio", 0.2),
                 axis->backwards);
    } else if (axis->point) {
      /* A scale of points, which the lines of a chart stand on. */
      axis->ticks = floor(fabs(to - from) / 50);
      axis->scale = x_points(axis->data, from, to, axis->backwards);
    } else {
      if (axis->backwards) {
        const double other = from;
        from = to;
        to = other;
      }
      value_domain(axis, to - from);
      if (axis->logarithmic) {
        axis->scale = x_linear(log10(axis->low), log10(axis->high), from, to);
        axis->scale.logarithmic = 1;
      } else if (u_is(chart_get(axis->config, "scaleType"), "symlog")) {
        double constant = x_number(axis->config, "constant", 1);
        if (!(constant > 0) || !u_is_finite(constant)) {
          chart_error("MUI X Charts: symlog needs a positive finite constant");
        }
        axis->scale = x_symlog(axis->low, axis->high, from, to, constant);
      } else {
        axis->scale = x_linear(axis->low, axis->high, from, to);
      }
    }
  }
}

void x_scales(XFrame *frame) {
  scale_axes(frame, frame->x, frame->x_count);
  scale_axes(frame, frame->y, frame->y_count);
}

/* Controlled highlights refer to source rows. Keep all the axis guides,
 * but let the last selection on each x-axis choose its line marker. */
void x_axis_highlights(XFrame *frame, zx_value nodes, int lines, int horizontal) {
  zx_value selected = chart_get(frame->props, "highlightedAxis");
  if (!chart_count(selected)) {
    return;
  }
  zx_value options = chart_get(frame->props, "axisHighlight");
  for (int y = 0; y <= 1; y++) {
    XAxis *axes = y ? frame->y : frame->x;
    size_t count = y ? frame->y_count : frame->x_count;
    zx_value kind = chart_get(options, y ? "y" : "x");
    const int band = x_missing(kind) ? !lines && horizontal == y : u_is(kind, "band");
    const int line = x_missing(kind) ? lines && !y : u_is(kind, "line");
    for (size_t i = 0; i < chart_count(selected); i++) {
      zx_value item = u_at(selected, i), id = chart_get(item, "axisId");
      for (size_t k = 0; k < count; k++) {
        XAxis *axis = &axes[k];
        if (!zxv_equal(axis->id, id)) {
          continue;
        }
        size_t length = chart_count(axis->data),
               row = chart_slot(chart_number(item, "dataIndex"), length);
        axis->selected = row < length ? row + 1 : 0;
        if (row == length || (!line && !band)) {
          continue;
        }
        const int ordinal = axis->point || axis->band;
        zx_value value = u_at(axis->data, row);
        if (x_missing(value) || (band && !ordinal)) {
          continue;
        }
        const double step = axis->point && u_length(axis->scale.values) == 1
                                ? fabs(axis->scale.to - axis->scale.from)
                                : fabs(axis->scale.step);
        double at = ordinal ? x_category_row(&axis->scale, axis->data, row) +
                                  axis->scale.bandwidth / 2
                            : x_place(axis->scale, u_value_number(value));
        if (!u_is_finite(at)) {
          continue;
        }
        if (band) {
          at -= step / 2;
        }
        ChartText path = {zxv_undefined(), 0};
        chart_append(&path, "M ");
        chart_append_point(&path, y ? frame->left : at, " ", y ? at : frame->top);
        if (band) {
          chart_append(&path, " l ");
          chart_append_point(&path, y ? 0 : step, " ", y ? step : 0);
          chart_append(&path, " l ");
          chart_append_point(&path, y ? frame->right - frame->left : 0, " ",
                             y ? 0 : frame->bottom - frame->top);
          chart_append(&path, " l ");
          chart_append_point(&path, y ? 0 : -step, " ", y ? -step : 0);
          chart_append(&path, " Z");
        } else {
          chart_append(&path, " L ");
          chart_append_point(&path, y ? frame->right : at, " ", y ? at : frame->bottom);
        }
        zx_value guide = u_node("path", "MuiChartsAxisHighlight-root", zxv_array());
        u_attr(guide, "d", chart_finish(&path));
        u_attr(
            guide, "style",
            zxv_string(band ? "pointer-events:none;fill:gray;fill-opacity:0.1"
                            : "pointer-events:none;stroke:#000;stroke-dasharray:5 2"));
        u_push(nodes, guide);
      }
    }
  }
}

/* Ticks. */

typedef struct XTick {
  double at, label_at; /* The label is LABEL_AT away from the tick. */
  zx_value value, text;
  size_t level;
  int skip;
} XTick;

static zx_value written(XAxis *axis, zx_value value, zx_value usual,
                        const char *location) {
  zx_value formatter = chart_get(axis->config, "valueFormatter");
  if (!u_is_function(formatter)) {
    return usual;
  }
  zx_value text =
      zxv_call2(formatter, value,
                zxv_record("location", zxv_string(location), "tickNumber",
                           zxv_number(axis->ticks), "defaultTickLabel", usual));
  return zxv_to_string(x_or(text, usual));
}

zx_value x_category(XAxis *axis, zx_value value) {
  return written(axis, value, zxv_to_string(value), "tooltip");
}

/* A little outside still counts, for numbers that are not exact. */
static int inside(XFrame *frame, int upright, double at) {
  return upright ? at >= frame->top - 1 && at <= frame->bottom
                 : at >= frame->left - 1 && at <= frame->right;
}

static double within_band(zx_value placement) {
  return u_is(placement, "end") ? 1 : u_is(placement, "middle") ? 0.5 : 0;
}

static XTick *band_ticks(XFrame *frame, XAxis *axis, int with_grid, size_t *count) {
  XScale scale = axis->scale;
  zx_value chosen = chart_get(axis->config, "tickInterval"), values = scale.values;
  zx_value placement =
      with_grid ? zxv_undefined() : chart_get(axis->config, "tickPlacement");
  zx_value labels =
      with_grid ? zxv_undefined() : chart_get(axis->config, "tickLabelPlacement");
  if (zxv_is_array(chosen)) {
    values = chosen;
  } else {
    if (u_is_function(chosen)) {
      values = zxv_array();
      for (size_t i = 0; i < u_length(scale.values); i++) {
        zx_value value = u_at(scale.values, i);
        if (zxv_truth(zxv_call2(chosen, value, zxv_number(i)))) {
          u_push(values, value);
        }
      }
    }
    const double spacing = x_number(axis->config, "tickSpacing", 0);
    const double every =
        spacing > 0
            ? ceil((double)u_length(values) / (fabs(scale.to - scale.from) / spacing))
            : 1;
    if (every > 1) {
      zx_value some = zxv_array();
      for (size_t i = 0; i < u_length(values); i += (size_t)every) {
        u_push(some, u_at(values, i));
      }
      values = some;
    }
  }
  const size_t length = u_length(values);
  XTick *ticks = chart_allocate(length + 1, sizeof *ticks);
  const double part = within_band(placement);
  const double label_part = x_missing(labels) ? 0.5 : within_band(labels);
  const int ends = x_missing(placement) || u_is(placement, "extremities");
  /* The far end of the axis in the direction of the categories, which the last
   * category's trailing gap reaches: the end of the range itself. */
  const double far = scale.backwards ? chart_min(scale.from, scale.to)
                                     : chart_max(scale.from, scale.to);
  size_t used = 0;
  int last = 0;
  for (size_t i = 0; i < length; i++) {
    zx_value value = u_at(values, i);
    const double start =
        x_band_place(scale, value) - (scale.step - scale.bandwidth) / 2;
    if (start != start) {
      continue;
    }
    XTick *tick = &ticks[used++];
    tick->value = value;
    tick->text = written(axis, value, zxv_to_string(value), "tick");
    tick->at = start + part * scale.step;
    tick->label_at = u_is(labels, "tick") ? 0 : scale.step * (label_part - part);
    last = i + 1 == length;
  }
  /* The end of the last category. */
  if (ends && last && length == u_length(scale.values) &&
      inside(frame, axis->upright, far)) {
    XTick *tick = &ticks[used++];
    tick->value = tick->text = zxv_undefined();
    tick->at = far;
  }
  *count = used;
  return ticks;
}

/* The ticks of a scale of points: one at every category, its label right on it. */
static XTick *point_ticks(XFrame *frame, XAxis *axis, int with_grid, size_t *count) {
  XScale scale = axis->scale;
  zx_value chosen = chart_get(axis->config, "tickInterval"), values = scale.values;
  if (zxv_is_array(chosen)) {
    values = chosen;
  } else if (u_is_function(chosen)) {
    zx_value some = zxv_array();
    for (size_t i = 0; i < u_length(scale.values); i++) {
      zx_value value = u_at(scale.values, i);
      if (zxv_truth(zxv_call2(chosen, value, zxv_number(i)))) {
        u_push(some, value);
      }
    }
    values = some;
  } else {
    const double spacing = x_number(axis->config, "tickSpacing", 0);
    const double every =
        spacing > 0
            ? ceil((double)u_length(values) / (fabs(scale.to - scale.from) / spacing))
            : 1;
    if (every > 1) {
      zx_value some = zxv_array();
      for (size_t i = 0; i < u_length(values); i += (size_t)every) {
        u_push(some, u_at(values, i));
      }
      values = some;
    }
  }
  const size_t length = u_length(values);
  XTick *ticks = chart_allocate(length, sizeof *ticks);
  size_t used = 0;
  for (size_t i = 0; i < length; i++) {
    zx_value value = u_at(values, i);
    const double at = x_band_place(scale, value);
    if (at != at) {
      continue;
    }
    XTick *tick = &ticks[used++];
    tick->value = value;
    tick->text = with_grid ? zxv_undefined()
                           : written(axis, value, zxv_to_string(value), "tick");
    tick->at = at;
    tick->label_at = 0;
  }
  *count = used;
  return ticks;
}

/* The default logarithmic formatter uses SI prefixes with up to six
 * significant digits. Keep the original numeric value for callbacks. */
static zx_value log_label(double value, double limit) {
  static const char *const suffix[] = {"y", "z", "a", "f", "p", "n", "µ", "m", "",
                                       "k", "M", "G", "T", "P", "E", "Z", "Y"};
  const double exponent = floor(log10(value));
  const double factor = value / pow(10, exponent);
  if (factor > limit) {
    return zxv_string("");
  }
  int group = (int)fmax(-8, fmin(8, floor(exponent / 3)));
  const double scaled = value / pow(10, group * 3);
  const double precision = pow(10, 5 - floor(log10(scaled)));
  return u_suffix(
      zxv_to_string(zxv_number(floor(scaled * precision + 0.5) / precision)),
      suffix[group + 8]);
}

/* MUI creates the three tick domains before setting a custom constant.
 * Their boundaries stay at -1 and 1. The requested constant controls how
 * many linear ticks contribute to each domain and where they are drawn. */
typedef struct XSymTicks {
  XTicks parts[3];
  int reverse[3];
  double limits[3];
} XSymTicks;

static XTicks symlog_side(double low, double high, double count, int *reverse) {
  *reverse = low > high;
  return *reverse ? x_log_ticks(high, low, count) : x_log_ticks(low, high, count);
}

static size_t symlog_ticks(XAxis *axis, XTicks linear, XSymTicks *ticks) {
  XTicks *parts = ticks->parts;
  size_t counts[3] = {0};
  double c = axis->scale.constant;
  for (size_t i = 0; i < linear.count; i++) {
    double value = x_tick(linear, i);
    counts[value <= -c ? 0 : value >= c ? 2 : 1]++;
  }
  if (counts[0]) {
    parts[0] =
        symlog_side(fmax(-axis->high, 1), -axis->low, counts[0], &ticks->reverse[0]);
  }
  if (counts[1]) {
    parts[1] = x_ticks(fmax(axis->low, -1), fmin(axis->high, 1), counts[1]);
  }
  if (counts[2]) {
    parts[2] =
        symlog_side(fmax(axis->low, 1), axis->high, counts[2], &ticks->reverse[2]);
  }
  return parts[0].count + parts[1].count + parts[2].count;
}

static double symlog_tick(const XSymTicks *ticks, size_t index) {
  int side = 0;
  while (side < 2 && index >= ticks->parts[side].count) {
    index -= ticks->parts[side++].count;
  }
  XTicks part = ticks->parts[side];
  if ((side == 0) != ticks->reverse[side]) {
    index = part.count - 1 - index;
  }
  double value = x_tick(part, index);
  return side == 0 ? -value : value;
}

/* Each section gets a label budget proportional to its raw domain span.
 * As in d3, minor labels depend on the default ten-tick log scale. */
static double symlog_limit(double low, double high, double density) {
  if (!(high > low)) {
    return 1;
  }
  size_t count = x_log_ticks(low, high, 10).count;
  return fmax(1, 10 * density * (high - low) / chart_max(count, 1));
}

static zx_value symlog_label(XAxis *axis, XSymTicks *ticks, double value) {
  if (fabs(value) < axis->scale.constant) {
    if (!(ticks->limits[1] > 0)) {
      return x_tick_text(value, 0, 0, 1);
    }
    return x_tick_text(value, fmax(-1, axis->low), fmin(1, axis->high),
                       ticks->limits[1]);
  }
  zx_value label = log_label(fabs(value), ticks->limits[value < 0 ? 0 : 2]);
  return value < 0 && zxv_truth(label) ? zxv_concat(zxv_string("−"), label) : label;
}

/* Coalesce only adjacent equal categories. A shared boundary belongs to the
 * outermost group, while labels stay centered over the original run. */
static XTick *group_ticks(XAxis *axis, zx_value groups, size_t *count) {
  XScale scale = axis->scale;
  zx_value values = scale.values, interval = chart_get(axis->config, "tickInterval");
  if (zxv_is_array(interval)) {
    values = interval;
  } else if (u_is_function(interval)) {
    values = zxv_array();
    for (size_t i = 0; i < chart_count(scale.values); i++) {
      zx_value v = u_at(scale.values, i);
      if (zxv_truth(zxv_call2(interval, v, zxv_number(i)))) {
        u_push(values, v);
      }
    }
  }
  size_t n = chart_count(values), levels = chart_count(groups);
  if (levels && n > ((size_t)-1 - 2) / levels) {
    chart_error("Too many grouped chart ticks");
  }
  XTick *ticks = chart_allocate(n * levels + 2, sizeof *ticks);
  size_t *boundary = chart_allocate(n, sizeof *boundary), used = 0;
  double sign = scale.backwards ? -1 : 1;
  double low = fmin(scale.from, scale.to), high = fmax(scale.from, scale.to);
  if (axis->band) {
    ticks[used].at = sign > 0 ? low : high;
    ticks[used].text = zxv_undefined();
    ticks[used++].level = levels - 1;
  }
  double part = within_band(chart_get(axis->config, "tickPlacement"));
  zx_value labels = chart_get(axis->config, "tickLabelPlacement");
  double label_part = x_missing(labels) ? 0.5 : within_band(labels);
  for (size_t level = 0; level < levels; level++) {
    zx_value getter = chart_get(u_at(groups, level), "getValue");
    size_t start = 0;
    for (size_t i = 0; i < n; i++) {
      zx_value v = u_at(values, i), label = zxv_call2(getter, v, zxv_number(i));
      if (!i || !zxv_equal(label, ticks[used - 1].value)) {
        start = i;
        if (boundary[i]) {
          ticks[boundary[i] - 1].skip = 1;
        }
        XTick *t = &ticks[used++];
        boundary[i] = used;
        t->level = level;
        t->value = label;
        t->text = zxv_to_string(label);
        t->at = x_band_place(scale, v) - (scale.step - scale.bandwidth) / 2 +
                part * scale.step;
      }
      ticks[used - 1].label_at = scale.step * (i - start + 1) * (label_part - part);
    }
  }
  if (axis->band) {
    if (used > 1) {
      ticks[1].skip = 1;
    }
    ticks[used].at = sign > 0 ? high : low;
    ticks[used].text = zxv_undefined();
    ticks[used++].level = levels - 1;
  }
  free(boundary);
  *count = used;
  return ticks;
}

static XTick *time_ticks(XAxis *axis, zx_value frequencies, size_t *count) {
  XScale scale = axis->scale;
  size_t n = chart_count(scale.values);
  XTick *ticks = chart_allocate(n, sizeof *ticks);
  for (size_t i = 1; i < n; i++) {
    zx_value prev = u_at(scale.values, i - 1), v = u_at(scale.values, i);
    for (size_t j = 0; j < chart_count(frequencies); j++) {
      zx_value frequency = u_at(frequencies, j), text;
      if (u_is(frequency, "years")) {
        zx_value year = zxv_method0(v, "getFullYear");
        if (zxv_equal(year, zxv_method0(prev, "getFullYear"))) {
          continue;
        }
        text = zxv_to_string(year);
      } else {
        if (!u_is_function(chart_get(frequency, "isTick")) ||
            !zxv_truth(zxv_call2(u_get(frequency, "isTick"), prev, v))) {
          continue;
        }
        text = zxv_call1(u_get(frequency, "format"), v);
      }
      XTick *t = &ticks[(*count)++];
      t->value = v;
      t->text = text;
      t->at = x_band_place(scale, v) + scale.bandwidth / 2;
      break;
    }
  }
  return ticks;
}

static XTick *ticks_of(XFrame *frame, XAxis *axis, int with_grid, size_t *count) {
  *count = 0;
  if (axis->band || axis->point) {
    zx_value groups = chart_get(axis->config, "groups"),
             times = chart_get(axis->config, "ordinalTimeTicks");
    if (!with_grid && chart_count(groups)) {
      return group_ticks(axis, groups, count);
    }
    if (zxv_is_array(times) && u_is_object(chart_at(axis->scale.values, 0))) {
      return time_ticks(axis, times, count);
    }
  }
  if (axis->band) {
    return band_ticks(frame, axis, with_grid, count);
  }
  if (axis->point) {
    return point_ticks(frame, axis, with_grid, count);
  }
  if (!u_is_finite(axis->low) || !u_is_finite(axis->high)) {
    return chart_allocate(1, sizeof(XTick));
  }
  zx_value chosen = chart_get(axis->config, "tickInterval");
  XTicks usual = axis->logarithmic ? x_log_ticks(axis->low, axis->high, axis->ticks)
                                   : x_ticks(axis->low, axis->high, axis->ticks);
  XSymTicks sym = {0};
  if (axis->scale.constant > 0 && !with_grid) {
    double density =
        axis->high > axis->low ? axis->ticks / (axis->high - axis->low) : 0;
    sym.limits[0] = symlog_limit(fmax(1, -axis->high), -axis->low, density);
    sym.limits[1] = (fmin(axis->high, 1) - fmax(axis->low, -1)) * density;
    sym.limits[2] = symlog_limit(fmax(1, axis->low), axis->high, density);
  }
  int symmetric = axis->scale.constant > 0 && !zxv_is_array(chosen);
  const size_t length = zxv_is_array(chosen) ? u_length(chosen)
                        : symmetric          ? symlog_ticks(axis, usual, &sym)
                                             : usual.count;
  XTick *ticks = chart_allocate(length, sizeof *ticks);
  for (size_t i = 0; i < length; i++) {
    const double value = zxv_is_array(chosen) ? u_at_number(chosen, i)
                         : symmetric          ? symlog_tick(&sym, i)
                                              : x_tick(usual, i);
    if (symmetric && *count && value == zxv_as_number(ticks[*count - 1].value)) {
      continue;
    }
    const double at = x_place(axis->scale, value);
    if (!inside(frame, axis->upright, at)) {
      continue;
    }
    XTick *tick = &ticks[(*count)++];
    tick->at = at;
    tick->value = zxv_number(value);
    if (!with_grid) {
      zx_value label;
      if (axis->logarithmic) {
        /* Dense log axes retain the minor ticks even when d3 suppresses
         * their text. A custom formatter still sees every value. */
        double limit = fmax(1, 10 * axis->ticks / chart_max(1, usual.count));
        label = log_label(value, limit);
      } else if (axis->scale.constant > 0) {
        label = symlog_label(axis, &sym, value);
      } else {
        label = x_tick_text(value, axis->low, axis->high, axis->ticks);
      }
      tick->text = written(axis, tick->value, label, "tick");
    }
  }
  return ticks;
}

/* Text that must fit. */

typedef struct XRoom {
  int upright;
  double width, height; /* Of the turned text. */
  double above, below;  /* From where it is anchored, on an upright axis. */
  double up;            /* The part of the height above that anchor. */
  XText style;
} XRoom;

static int fits(XRoom room, zx_value text) {
  double width, height;
  x_text_size(text, room.style.size, room.style.weight ? room.style.weight : 400,
              &width, &height);
  /* The theme of the original spaces its letters by a thirtieth of the size. */
  width += (u_length(text) ? u_length(text) - 1 : 0) * room.style.size * 0.03333;
  const double turn = room.style.angle * M_PI / 180;
  const double across = fabs(cos(turn)), along = fabs(sin(turn));
  if (width * across + height * along > room.width) {
    return 0;
  }
  if (!room.upright) {
    return width * along + height * across <= room.height;
  }
  const double tall = width * along + height * across;
  return tall * room.up <= room.above && tall * (1 - room.up) <= room.below;
}

/* As much of a text as fits, with an ellipsis, looked for by halves. */
static zx_value shortened(zx_value text, XRoom room) {
  if (fits(room, text)) {
    return text;
  }
  const size_t length = u_length(text);
  double by = 0.5, part = 0.5;
  size_t now = length, before;
  zx_value best = zxv_undefined();
  do {
    before = now;
    now = (size_t)floor((double)length * by);
    if (!now) {
      break;
    }
    size_t cut = now;
    if (u_code(text, cut - 1) >= 0xd800 && u_code(text, cut - 1) <= 0xdbff) {
      cut--; /* Not through a character of two units. */
    }
    zx_value some =
        zxv_method0(zxv_method2(text, "slice", zxv_number(0), zxv_number(cut)), "trim");
    part /= 2;
    if (fits(room, u_suffix(some, "\xe2\x80\xa6"))) {
      best = some;
      by += part;
    } else {
      by -= part;
    }
  } while (now > before ? now - before != 1 : before - now != 1);
  return u_is_undefined(best) || !u_length(best) ? zxv_string("")
                                                 : u_suffix(best, "\xe2\x80\xa6");
}

/* How far apart two labels of that size and angle have to be. */
static double least_distance(double width, double height, double angle) {
  double turn = fmod(fabs(angle), 180);
  turn = chart_min(turn, fabs(turn - 180));
  if (turn < 5) {
    return width;
  }
  if (turn > 85) {
    return height;
  }
  turn = turn * M_PI / 180;
  return turn < atan2(height, width) ? width / cos(turn) : height / sin(turn);
}

static zx_value crisp_line(const char *class_name, double x1, double y1, double x2,
                           double y2) {
  ChartProperty props[] = {{"x1", zxv_number(x1)},
                           {"y1", zxv_number(y1)},
                           {"x2", zxv_number(x2)},
                           {"y2", zxv_number(y2)},
                           {"stroke", zxv_string("currentColor")},
                           {"shape-rendering", zxv_string("crispEdges")},
                           {"className", zxv_string(class_name)}};
  return chart_element("line", props, CHART_COUNT(props), NULL, 0);
}

static zx_value group(const char *class_name, double x, double y, int moved,
                      zx_value children) {
  zx_value props = zxv_record("className", zxv_string(class_name));
  if (moved) {
    /* Each axis and tick translates along only one dimension. */
    u_set(props, "transform",
          x == 0 ? u_pixels("translate(0, ", y, ")")
                 : u_pixels("translate(", x, ", 0)"));
  }
  return u_element(zxv_string("g"), props, children);
}

/* Which side of its anchor turned text is on. */
static const char *anchor_for(double angle) {
  angle = fmod(fmod(angle, 360) + 360, 360);
  return angle <= 30 || angle >= 330 || (angle >= 150 && angle <= 210) ? "middle"
         : angle <= 180                                                ? "end"
                                                                       : "start";
}

static const char *baseline_for(double angle) {
  angle = fmod(fmod(angle, 360) + 360, 360);
  return angle <= 30 || angle >= 330    ? "hanging"
         : angle >= 150 && angle <= 210 ? "auto"
                                        : "central";
}

typedef struct XAxisLook {
  XText labels;
  int no_ticks;
  double tick, title; /* The length of a tick and the height of the title. */
  double label_room;
} XAxisLook;

static XText title_style(XAxis *axis) {
  XText style = {14, 400, 0, "middle", "text-after-edge", NULL, zxv_undefined()};
  if (axis->upright) {
    style.angle = axis->position == X_END ? 90 : -90;
    style.baseline = "text-before-edge";
  } else if (axis->position == X_END) {
    style.baseline = "text-before-edge";
  }
  return own_text(style, chart_get(axis->config, "labelStyle"));
}

static XAxisLook axis_look(XAxis *axis) {
  XAxisLook look = {0};
  zx_value own = chart_get(axis->config, "tickLabelStyle");
  const double side = axis->upright ? (axis->position == X_END ? -90 : 90)
                                    : (axis->position == X_END ? 180 : 0);
  const double angle = side - x_number(own, "angle", 0);
  look.labels = own_text((XText){12, 400, 0, anchor_for(angle), baseline_for(angle),
                                 "MuiChartsAxis-tickLabel", zxv_undefined()},
                         own);
  look.no_ticks = zxv_truth(chart_get(axis->config, "disableTicks"));
  look.tick = look.no_ticks ? 4 : x_number(axis->config, "tickSize", 6);
  zx_value title = chart_get(axis->config, "label");
  if (zxv_truth(title)) {
    XText style = title_style(axis);
    double width;
    x_text_size(title, style.size, style.weight, &width, &look.title);
    look.title += axis->upright ? 2 : 4;
  }
  look.label_room =
      chart_max(0, axis->size - look.title - look.tick - (axis->upright ? 2 : 3));
  return look;
}

/* The labels below or above a level axis. One that would touch the last is left out. */
static void level_labels(XFrame *frame, XAxis *axis, XAxisLook look, XTick *ticks,
                         size_t count, zx_value *texts) {
  zx_value chosen = chart_get(axis->config, "tickLabelInterval");
  const double gap = x_number(axis->config, "tickLabelMinGap", 4);
  const double way = axis->backwards ? -1 : 1;
  const double weight = look.labels.weight;
  zx_value anchor = anchor_of(look.labels);
  const double turn = fmod(fmod(look.labels.angle, 360) + 360, 360);
  double before = u_is(anchor, "start") ? CHART_INFINITY : u_is(anchor, "end") ? 1 : 2;
  double after = u_is(anchor, "start") ? 1 : u_is(anchor, "end") ? CHART_INFINITY : 2;
  if (turn > 90 && turn < 270) {
    const double other = before;
    before = after;
    after = other;
  }
  double limit = 0;
  int shown = 0;
  for (size_t i = 0; i < count; i++) {
    XTick tick = ticks[i];
    const double at = tick.at + tick.label_at;
    if (u_is_undefined(tick.text) || !u_length(tick.text)) {
      continue;
    }
    if (u_is_function(chosen)) {
      if (!zxv_truth(zxv_call2(chosen, tick.value, zxv_number(i)))) {
        continue;
      }
    } else {
      if (!inside(frame, 0, at)) {
        continue;
      }
      double width = 0, height = 0;
      zx_value lines = zxv_split(tick.text, zxv_string("\n"));
      for (size_t line = 0; line < u_length(lines); line++) {
        double one, tall;
        x_text_size(u_at(lines, line), look.labels.size, weight, &one, &tall);
        width = chart_max(width, one);
        height += tall;
      }
      const double half = least_distance(width, height, look.labels.angle) / 2;
      if (shown && way * (at - way * half) < way * limit + gap) {
        continue;
      }
      limit = at + way * half;
      shown = 1;
    }
    XRoom room = {0};
    room.width = chart_min(at * before, (frame->width - at) * after);
    room.height = look.label_room;
    room.style = look.labels;
    texts[i] = shortened(tick.text, room);
  }
}

static void upright_labels(XFrame *frame, XAxis *axis, XAxisLook look, XTick *ticks,
                           size_t count, zx_value *texts) {
  zx_value chosen = chart_get(axis->config, "tickLabelInterval");
  zx_value baseline = baseline_of(look.labels);
  for (size_t i = 0; i < count; i++) {
    XTick tick = ticks[i];
    if (u_is_undefined(tick.text) || !u_length(tick.text) ||
        (u_is_function(chosen) &&
         !zxv_truth(zxv_call2(chosen, tick.value, zxv_number(i))))) {
      continue;
    }
    XRoom room = {0};
    room.upright = 1;
    room.width = look.label_room;
    room.above = tick.at + tick.label_at;
    room.below = frame->height - room.above;
    room.up = u_is(baseline, "central") ? 0.5 : u_is(baseline, "hanging") ? 0 : 1;
    room.style = look.labels;
    texts[i] = shortened(tick.text, room);
  }
}

static void add_class(zx_value node, zx_value name) {
  if (zxv_truth(name)) {
    zx_value current = u_get(u_get(node, "props"), "className");
    u_attr(node, "className",
           zxv_truth(current) ? zxv_concat(u_suffix(current, " "), name) : name);
  }
}

static void copy_fields(zx_value target, zx_value source) {
  if (!u_is_object(source)) {
    return;
  }
  zx_value keys = zxv_keys(source);
  for (size_t i = 0; i < u_length(keys); i++) {
    zx_value key = u_at(keys, i);
    zxv_set(target, key, zxv_get(source, key));
  }
}

/* Component props override axis settings for this rendering only. They must
 * not change the space reserved by the container or a sibling's scale. */
static zx_value draw_axis(XFrame *frame, XAxis *axis, zx_value slots,
                          zx_value slot_props);

zx_value x_draw_axis(XFrame *frame, XAxis *axis, zx_value options) {
  XAxis local = *axis;
  if (!x_missing(chart_get(options, "position"))) {
    local.position = axis_position(options, axis->upright, 0);
  }
  if (local.position == X_NONE) {
    return zxv_undefined();
  }
  local.offset = x_number(options, "offset", axis->offset);
  local.config = zxv_object();
  copy_fields(local.config, axis->config);
  copy_fields(local.config, options);
  return draw_axis(frame, &local, chart_get(local.config, "slots"),
                   chart_get(local.config, "slotProps"));
}

typedef struct AxisPart {
  zx_value slot, props, class_name;
  int custom;
} AxisPart;

static AxisPart axis_part(zx_value slots, zx_value props, zx_value classes,
                          const char *part, const char *name) {
  AxisPart result = {chart_get(slots, part), chart_get(props, part),
                     chart_get(classes, name), 0};
  result.custom = u_is_function(result.slot) || u_is_object(result.props) ||
                  zxv_truth(result.class_name);
  return result;
}

static zx_value axis_rule(AxisPart part, zx_value line) {
  add_class(line, part.class_name);
  zx_value props = u_get(line, "props");
  copy_fields(props, part.props);
  return u_is_function(part.slot) ? zxv_call1(part.slot, props) : line;
}

static XText axis_text_style(XText style, AxisPart part) {
  zx_value own = chart_get(part.props, "style");
  if (u_is_object(own)) {
    zx_value merged = zxv_object();
    copy_fields(merged, style.style);
    copy_fields(merged, own);
    return own_text(style, merged);
  }
  return style;
}

static zx_value axis_text(AxisPart part, XText style, zx_value text, double x, double y,
                          zx_value css) {
  x = x_number(part.props, "x", x);
  y = x_number(part.props, "y", y);
  if (u_is_function(part.slot)) {
    zx_value props = zxv_record("x", zxv_number(x), "y", zxv_number(y), "text", text);
    zx_value own = zxv_record("fontSize", zxv_number(style.size), "textAnchor",
                              anchor_of(style), "dominantBaseline", baseline_of(style));
    copy_fields(own, style.style);
    copy_fields(props, part.props);
    u_set(props, "style", own);
    if (style.class_name) {
      zx_value name = zxv_string(style.class_name);
      if (zxv_truth(part.class_name)) {
        name = zxv_concat(u_suffix(name, " "), part.class_name);
      }
      zx_value extra = chart_get(part.props, "className");
      u_set(props, "className",
            zxv_truth(extra) ? zxv_concat(u_suffix(name, " "), extra) : name);
    }
    return zxv_call1(part.slot, props);
  }
  zx_value node = styled_text(style, text, x, y, css);
  add_class(node, part.class_name);
  if (u_is_object(part.props)) {
    zx_value keys = zxv_keys(part.props);
    for (size_t i = 0; i < u_length(keys); i++) {
      zx_value key = u_at(keys, i);
      if (u_is(key, "className")) {
        add_class(node, zxv_get(part.props, key));
      } else if (!u_is(key, "style")) {
        zxv_set(u_get(node, "props"), key, zxv_get(part.props, key));
      }
    }
  }
  return node;
}

static zx_value draw_axis(XFrame *frame, XAxis *axis, zx_value slots,
                          zx_value slot_props) {
  const int upright = axis->upright;
  /* Away from the plot. */
  const double way = upright == (axis->position == X_END) ? 1 : -1;
  zx_value classes = chart_get(axis->config, "classes");
  AxisPart rule = axis_part(slots, slot_props, classes, "axisLine", "line");
  AxisPart mark = axis_part(slots, slot_props, classes, "axisTick", "tick");
  AxisPart value = axis_part(slots, slot_props, classes, "axisTickLabel", "tickLabel");
  AxisPart label = axis_part(slots, slot_props, classes, "axisLabel", "label");
  zx_value container_class = chart_get(classes, "tickContainer");
  XAxisLook look = axis_look(axis);
  look.labels = axis_text_style(look.labels, value);
  zx_value css = zxv_undefined();
  zx_value nodes = zxv_array();
  if (!zxv_truth(chart_get(axis->config, "disableLine"))) {
    zx_value line =
        upright ? crisp_line("MuiChartsAxis-line", 0, frame->top, 0, frame->bottom)
                : crisp_line("MuiChartsAxis-line", frame->left, 0, frame->right, 0);
    if (upright) {
      u_attr(line, "stroke-linecap", zxv_string("square"));
    }
    u_push(nodes, rule.custom ? axis_rule(rule, line) : line);
  }
  size_t count;
  XTick *ticks = ticks_of(frame, axis, 0, &count);
  zx_value *texts = chart_allocate(count, sizeof *texts);
  for (size_t i = 0; i < count; i++) {
    texts[i] = zxv_undefined();
  }
  zx_value groups = chart_get(axis->config, "groups");
  if (chart_count(groups)) {
    for (size_t i = 0; i < count; i++) {
      texts[i] = ticks[i].text;
    }
  } else if (upright) {
    upright_labels(frame, axis, look, ticks, count, texts);
  } else {
    level_labels(frame, axis, look, ticks, count, texts);
  }
  for (size_t i = 0; i < count; i++) {
    XTick tick = ticks[i];
    zx_value parts = zxv_array();
    const int shown = inside(frame, upright, tick.at);
    if (upright && !shown) {
      continue;
    }
    zx_value config = chart_at(groups, tick.level);
    double length = x_number(config, "tickSize", look.tick * (2 * tick.level + 1));
    if (!look.no_ticks && shown && !tick.skip) {
      zx_value line = upright ? crisp_line("MuiChartsAxis-tick", 0, 0, way * length, 0)
                              : crisp_line("MuiChartsAxis-tick", 0, 0, 0, way * length);
      u_push(parts, mark.custom ? axis_rule(mark, line) : line);
    }
    if (!u_is_undefined(texts[i])) {
      const double away = way * (length + (upright ? 2 : 3));
      const double x = upright ? away : tick.label_at,
                   y = upright ? tick.label_at : away;
      XText style = look.labels;
      if (u_is_object(config)) {
        style = own_text(style, chart_get(config, "tickLabelStyle"));
        css = text_style(style);
      }
      if (u_is_undefined(css)) {
        css = text_style(look.labels);
      }
      u_push(parts, value.custom ? axis_text(value, style, texts[i], x, y, css)
                                 : styled_text(style, texts[i], x, y, css));
    }
    zx_value container = group("MuiChartsAxis-tickContainer", upright ? 0 : tick.at,
                               upright ? tick.at : 0, 1, parts);
    if (chart_count(groups)) {
      u_attr(container, "data-group-index", zxv_number(tick.level));
    }
    if (zxv_truth(container_class)) {
      add_class(container, container_class);
    }
    u_push(nodes, container);
  }
  free(texts);
  free(ticks);
  zx_value title = chart_get(axis->config, "label");
  if (zxv_truth(title)) {
    XText style = axis_text_style(title_style(axis), label);
    const double x = upright ? way * axis->size : (frame->left + frame->right) / 2;
    const double y = upright ? (frame->top + frame->bottom) / 2 : way * axis->size;
    zx_value title_class = label.class_name;
    label.class_name = zxv_undefined();
    zx_value text = axis_text(label, style, title, x, y, text_style(style));
    zx_value wrapper = group("MuiChartsAxis-label", 0, 0, 0, zxv_list(text));
    add_class(wrapper, title_class);
    u_push(nodes, wrapper);
  }
  zx_value node;
  if (upright) {
    const int right = axis->position == X_END;
    node = group(right ? "MuiChartsAxis-root MuiChartsAxis-directionY "
                         "MuiChartsAxis-right MuiChartsYAxis-root"
                       : "MuiChartsAxis-root MuiChartsAxis-directionY "
                         "MuiChartsAxis-left MuiChartsYAxis-root",
                 right ? frame->right + axis->offset : frame->left - axis->offset, 0, 1,
                 nodes);
  } else {
    const int top = axis->position == X_END;
    node = group(top ? "MuiChartsAxis-root MuiChartsAxis-directionX "
                       "MuiChartsAxis-top MuiChartsXAxis-root"
                     : "MuiChartsAxis-root MuiChartsAxis-directionX "
                       "MuiChartsAxis-bottom MuiChartsXAxis-root",
                 0, top ? frame->top - axis->offset : frame->bottom + axis->offset, 1,
                 nodes);
  }
  add_class(node, chart_get(classes, "root"));
  add_class(node, chart_get(classes, upright ? "directionY" : "directionX"));
  const int end = axis->position == X_END;
  add_class(node, chart_get(classes, upright ? (end ? "right" : "left")
                                             : (end ? "top" : "bottom")));
  add_class(node, chart_get(axis->config, "className"));
  x_style(u_get(node, "props"), axis->config, NULL);
  u_attr(node, "data-axis-id", axis->id);
  return node;
}

zx_value x_axes(XFrame *frame) {
  zx_value slots = chart_get(frame->props, "slots"),
           options = chart_get(frame->props, "slotProps");
  zx_value nodes = zxv_array();
  for (size_t i = 0; i < frame->x_count; i++) {
    if (frame->x[i].position != X_NONE) {
      u_push(nodes, draw_axis(frame, &frame->x[i], slots, options));
    }
  }
  for (size_t i = 0; i < frame->y_count; i++) {
    if (frame->y[i].position != X_NONE) {
      u_push(nodes, draw_axis(frame, &frame->y[i], slots, options));
    }
  }
  return nodes;
}

static void grid_lines(XFrame *frame, XAxis *axis, zx_value nodes) {
  size_t count;
  XTick *ticks = ticks_of(frame, axis, 1, &count);
  for (size_t i = 0; i < count; i++) {
    const double at = ticks[i].at;
    if (!inside(frame, axis->upright, at)) {
      continue;
    }
    u_push(nodes, axis->upright
                      ? crisp_line("MuiChartsGrid-line MuiChartsGrid-horizontalLine",
                                   frame->left, at, frame->right, at)
                      : crisp_line("MuiChartsGrid-line MuiChartsGrid-verticalLine", at,
                                   frame->top, at, frame->bottom));
  }
  free(ticks);
}

zx_value x_grid_with(XFrame *frame, int vertical, int horizontal) {
  zx_value nodes = zxv_array();
  if (vertical) {
    grid_lines(frame, &frame->x[0], nodes);
  }
  if (horizontal) {
    grid_lines(frame, &frame->y[0], nodes);
  }
  return group("MuiChartsGrid-root", 0, 0, 0, nodes);
}

zx_value x_grid(XFrame *frame) {
  zx_value wanted = chart_get(frame->props, "grid");
  return x_grid_with(frame, zxv_truth(chart_get(wanted, "vertical")),
                     zxv_truth(chart_get(wanted, "horizontal")));
}

/* What stands in a chart without values. */
static zx_value overlay_at(zx_value props, int empty, double x, double y) {
  const int loading = zxv_truth(chart_get(props, "loading"));
  if (!loading && !empty) {
    return zxv_undefined();
  }
  /* MUI 9.20 passes radar localeText to the surface, outside the provider. */
  zx_value locale = x_missing(chart_get(props, "radar"))
                        ? chart_get(props, "localeText")
                        : zxv_undefined();
  zx_value message =
      loading ? x_or(chart_get(locale, "loading"), zxv_string("Loading data…"))
              : x_or(chart_get(locale, "noData"), zxv_string("No data to display"));
  XText style = {14, 400, 0, "middle", "middle", "MuiChartsOverlay", zxv_undefined()};
  return x_text(style, message, x, y);
}

zx_value x_overlay(XFrame *frame, int empty) {
  return overlay_at(frame->props, empty, (frame->left + frame->right) / 2,
                    (frame->top + frame->bottom) / 2);
}

void x_polar_overlay(zx_value props, zx_value nodes, double x, double y) {
  zx_value series = chart_get(props, "series");
  int empty = 1;
  for (size_t i = 0; i < chart_count(series); i++) {
    if (chart_count(chart_get(u_at(series, i), "data"))) {
      empty = 0;
      break;
    }
  }
  zx_value overlay = overlay_at(props, empty, x, y);
  if (!x_missing(overlay)) {
    u_push(nodes, overlay);
  }
}

/* A path's bounding box includes unpainted space. Count signed crossings
 * for the SVG nonzero fill rule and measure distance to the stroke. */
int x_path_hit(zx_value points, double x, double y, int closed, double radius) {
  size_t n = u_length(points);
  if (n < 4) {
    return 0;
  }
  int winding = 0;
  double ax = u_at_number(points, n - 2), ay = u_at_number(points, n - 1);
  for (size_t i = 0; i < n; i += 2) {
    const double bx = u_at_number(points, i), by = u_at_number(points, i + 1);
    const double dx = bx - ax, dy = by - ay;
    if (closed && (ay > y) != (by > y) && x < ax + (y - ay) * dx / dy) {
      winding += by > ay ? 1 : -1;
    }
    if ((closed || i) && x >= fmin(ax, bx) - radius && x <= fmax(ax, bx) + radius) {
      const double length = dx * dx + dy * dy;
      const double t =
          length ? chart_max(0, chart_min(1, ((x - ax) * dx + (y - ay) * dy) / length))
                 : 0;
      const double ex = x - ax - t * dx, ey = y - ay - t * dy;
      if (ex * ex + ey * ey <= radius * radius) {
        return 1;
      }
    }
    ax = bx;
    ay = by;
  }
  return winding != 0;
}

static zx_value click_item(zx_value self, zx_value args) {
  zx_value callback = u_at(self, 0), event = u_at(args, 0), item = u_at(self, 1);
  return zxv_call2(callback, event, item);
}

/* Keep the source row even when a plot omits missing values. */
void x_item_click(zx_value props, zx_value callback, const char *type,
                  zx_value series_id, size_t index) {
  zx_value item = zxv_record("type", zxv_string(type), "seriesId", series_id,
                             "dataIndex", zxv_number(index));
  u_set(props, "onClick", zxv_bind(click_item, zxv_list(callback, item)));
  u_set(props, "cursor", zxv_string("pointer"));
}

zx_value x_series_id(zx_value series, size_t index) {
  return x_or(chart_get(series, "id"),
              u_number_suffix(zxv_string("auto-generated-id-"), (double)index, ""));
}

/* Evaluate the palette once per render for both plot and legend. The provider
 * defaults to light mode. A chart's surface props do not set provider mode. */
zx_value x_palette(zx_value props) {
  zx_value colors = chart_get(props, "colors");
  if (!u_is_function(colors)) {
    return props;
  }
  zx_value own = zxv_object();
  copy_fields(own, props);
  u_set(own, "colors", zxv_call1(colors, zxv_string("light")));
  return own;
}

/* The color of a series. The usual ones have a class too, which holds the variant for
 * dark themes. */
zx_value x_color(zx_value props, zx_value series, size_t index, zx_value *class_name) {
  static const char *const usual[] = {"#4254FB", "#FFB422", "#FA4F58", "#0DBEFF",
                                      "#22BF75", "#FA83B4", "#FF7511"};
  zx_value own = chart_get(series, "color"), colors = chart_get(props, "colors");
  *class_name = zxv_string("");
  if (!x_missing(own)) {
    return own;
  }
  if (chart_count(colors)) {
    return u_at(colors, index % chart_count(colors));
  }
  *class_name =
      u_number_suffix(zxv_string(" MuiCharts-color"), (double)(index % 7), "");
  return zxv_string(usual[index % 7]);
}

/* Bar fills and line marks use one scale. If it has no match, ask the series. */
zx_value x_axis_color(const XAxis *values, const XAxis *names, zx_value data,
                      size_t row, zx_value getter, zx_value color) {
  if (values->colors.count || names->colors.count) {
    zx_value mapped = values->colors.count
                          ? x_mapped(&values->colors, u_at(data, row))
                          : x_mapped(&names->colors, u_at(names->data, row));
    if (zxv_is_string(mapped)) {
      return mapped;
    }
  }
  return u_is_function(getter) ? x_item_color(getter, color, u_at(data, row), row)
                               : color;
}

zx_value x_item_color(zx_value getter, zx_value color, zx_value value, size_t index) {
  if (!u_is_function(getter)) {
    return color;
  }
  return zxv_call1(getter, zxv_record("value", value, "dataIndex", zxv_number(index)));
}

zx_value x_label(zx_value series, const char *place) {
  zx_value label = chart_get(series, "label");
  return u_is_function(label) ? zxv_call1(label, zxv_string(place)) : label;
}

/* Custom SVG children paint above the built-in plots and axes. */
zx_value x_svg_layer(zx_value props, zx_value nodes) {
  zx_value children = chart_get(props, "children");
  if (zxv_is_array(children)) {
    for (size_t i = 0; i < chart_count(children); i++) {
      u_push(nodes, u_at(children, i));
    }
  } else if (!x_missing(children)) {
    u_push(nodes, children);
  }
  zx_value svg = u_node("svg", "MuiChartsSvgLayer-root", nodes);
  zx_value id = chart_get(props, "id");
  if (!x_missing(id)) {
    u_attr(svg, "id", id);
  }
  return svg;
}

static zx_value x_legend_mark(zx_value type, zx_value color, zx_value class_name) {
  zx_value drawing, mark;
  if (u_is(type, "circle")) {
    zx_value circle = zxv_record(
        "className", zxv_concat(zxv_string("MuiChartsLabelMark-fill"), class_name), "r",
        zxv_number(7.5), "cx", zxv_number(7.5), "cy", zxv_number(7.5));
    u_set(circle, "fill", color);
    drawing = u_node("svg", "", u_element(zxv_string("circle"), circle, zxv_array()));
    u_attr(drawing, "viewBox", zxv_string("0 0 15 15"));
    mark = u_node("div", "MuiChartsLabelMark-root MuiChartsLabelMark-circle", drawing);
  } else if (u_is(type, "line") || u_is(type, "line+mark")) {
    int plain = u_is(type, "line");
    /* A line of the series color, which the theme of the original draws with. */
    zx_value path = zxv_record(
        "className", zxv_concat(zxv_string("MuiChartsLabelMark-fill"), class_name), "d",
        zxv_string(plain ? "M 2 4 L 14 4" : "M 1 8 L 15 8"), "stroke-width",
        zxv_number(plain ? 4 : 2), "stroke-linecap", zxv_string("round"),
        "vector-effect", zxv_string("non-scaling-stroke"));
    u_set(path, "stroke", color);
    drawing = u_node("svg", "", u_element(zxv_string("path"), path, zxv_array()));
    u_attr(drawing, "viewBox", zxv_string(plain ? "0 0 16 8" : "0 0 16 16"));
    u_attr(drawing, "preserveAspectRatio", zxv_string("none"));
    mark = u_node("div",
                  plain ? "MuiChartsLabelMark-root MuiChartsLabelMark-line"
                        : "MuiChartsLabelMark-root MuiChartsLabelMark-lineAndMark",
                  drawing);
  } else {
    zx_value rect = zxv_record(
        "className", zxv_concat(zxv_string("MuiChartsLabelMark-fill"), class_name),
        "width", zxv_number(13), "height", zxv_number(13));
    u_set(rect, "fill", color);
    drawing = u_node("svg", "", u_element(zxv_string("rect"), rect, zxv_array()));
    u_attr(drawing, "viewBox", zxv_string("0 0 13 13"));
    mark = u_node("div", "MuiChartsLabelMark-root MuiChartsLabelMark-square", drawing);
  }
  u_attr(mark, "aria-hidden", zxv_string("true"));
  return mark;
}

#include "x-tooltip.h"

static zx_value legend_props(zx_value props) {
  return chart_get(chart_get(props, "slotProps"), "legend");
}

/* Pie legend entries address a row. Scatter and radar entries address a series. */
static int visibility_matches(zx_value item, zx_value id, zx_value row) {
  return zxv_equal(chart_get(item, "seriesId"), id) &&
         (x_missing(row) || zxv_equal(chart_get(item, "dataIndex"), row));
}

int x_series_hidden(zx_value props, zx_value id) {
  zx_value items = chart_get(props, "hiddenItems");
  for (size_t i = 0; i < chart_count(items); i++) {
    if (visibility_matches(u_at(items, i), id, zxv_undefined())) {
      return 1;
    }
  }
  return 0;
}

static zx_value toggle_visibility(zx_value self, zx_value args) {
  zx_value type = u_at(self, 0), items = u_at(self, 1), setter = u_at(self, 2),
           change = u_at(self, 3);
  zx_value id = u_at(args, 0), row = u_at(args, 1), next = zxv_array();
  int found = 0;
  for (size_t i = 0; i < chart_count(items); i++) {
    zx_value item = u_at(items, i);
    if (visibility_matches(item, id, row)) {
      found = 1;
      continue;
    }
    zx_value entry = zxv_record("type", type, "seriesId", chart_get(item, "seriesId"));
    if (u_is(type, "pie")) {
      u_set(entry, "dataIndex", chart_get(item, "dataIndex"));
    }
    u_push(next, entry);
  }
  if (!found) {
    zx_value entry = zxv_record("type", type, "seriesId", id);
    if (!x_missing(row)) {
      u_set(entry, "dataIndex", row);
    }
    u_push(next, entry);
  }
  if (u_is_function(setter)) {
    zxv_call1(setter, next);
  }
  if (u_is_function(change)) {
    zxv_call1(change, next);
  }
  return zxv_undefined();
}

zx_value x_visibility(zx_value props, zx_value hooks, const char *type) {
  /* MUI 9.20 RadarChart forwards visibility props to ChartsSurface. Only
   * its legend changes visibility inside the radar provider. */
  const int radar = !strcmp(type, "radar");
  zx_value initial = radar ? zxv_undefined() : chart_get(props, "initialHiddenItems");
  zx_value state = zxv_call1(u_get(hooks, "state"), initial);
  zx_value controlled = radar ? zxv_undefined() : chart_get(props, "hiddenItems");
  zx_value items = x_or(controlled, u_at(state, 0));
  const int toggle =
      zxv_truth(chart_get(legend_props(props), "toggleVisibilityOnClick"));
  if (!toggle && !chart_count(items) && x_missing(chart_get(props, "hiddenItems"))) {
    return props;
  }
  zx_value own = zxv_object(), keys = zxv_keys(props);
  for (size_t i = 0; i < chart_count(keys); i++) {
    zx_value key = u_at(keys, i);
    zxv_set(own, key, zxv_get(props, key));
  }
  u_set(own, "hiddenItems", items);
  if (toggle) {
    zx_value setter = x_missing(controlled) ? u_at(state, 1) : zxv_undefined();
    u_set(own, "__toggleVisibility",
          zxv_bind(toggle_visibility,
                   zxv_list(zxv_string(type), items, setter,
                            radar ? zxv_undefined()
                                  : chart_get(props, "onHiddenItemsChange"))));
  }
  return own;
}

static zx_value legend_click(zx_value self, zx_value args) {
  zx_value click = u_at(self, 0), context = u_at(self, 1), toggle = u_at(self, 3);
  if (u_is_function(click)) {
    zxv_call3(click, u_at(args, 0), context, u_at(self, 2));
  }
  if (u_is_function(toggle)) {
    zxv_call2(toggle, chart_get(context, "seriesId"), chart_get(context, "dataIndex"));
  }
  return zxv_undefined();
}

/* The click index counts labelled entries. A slice also keeps its original
 * data index, even when earlier slices have no legend label. */
zx_value x_legend_entry(zx_value props, zx_value series_id, zx_value data_index,
                        size_t index, zx_value label, zx_value type, zx_value color,
                        zx_value class_name, int hidden) {
  zx_value options = legend_props(props), classes = chart_get(options, "classes");
  zx_value click = chart_get(options, "onItemClick");
  zx_value toggle = chart_get(props, "__toggleVisibility");
  int button = u_is_function(click) || u_is_function(toggle);
  if (x_missing(data_index)) {
    hidden = x_series_hidden(props, series_id);
  }
  zx_value mark = x_legend_mark(type, color, class_name);
  zx_value text = u_node("span", "MuiChartsLabel-root", label);
  const int custom = u_is_object(classes);
  zx_value entry = u_node(button ? "button" : "div",
                          custom ? "" : "MuiChartsLegend-series", zxv_list(mark, text));
  zx_value item = u_node("li", custom ? "" : "MuiChartsLegend-item", entry);
  add_class(mark,
            custom ? chart_get(classes, "mark") : zxv_string("MuiChartsLegend-mark"));
  add_class(text,
            custom ? chart_get(classes, "label") : zxv_string("MuiChartsLegend-label"));
  add_class(entry, chart_get(classes, "series"));
  if (hidden) {
    add_class(entry, custom ? chart_get(classes, "hidden")
                            : zxv_string("MuiChartsLegend-hidden"));
  }
  add_class(item, chart_get(classes, "item"));
  u_attr(item, "data-series", series_id);
  if (!x_missing(data_index)) {
    u_attr(item, "data-index", data_index);
  }
  if (button) {
    zx_value context =
        zxv_record("type", zxv_string("series"), "color", color, "label", label,
                   "seriesId", series_id, "dataIndex", data_index);
    u_attr(entry, "type", zxv_string("button"));
    u_attr(entry, "onClick",
           zxv_bind(legend_click, zxv_list(click, context, zxv_number(index), toggle)));
  }
  return item;
}

zx_value x_legend_list(zx_value props, zx_value items, int pie) {
  if (!u_length(items)) {
    return zxv_undefined();
  }
  zx_value options = legend_props(props), classes = chart_get(options, "classes"),
           direction = chart_get(options, "direction");
  /* Pie forwards direction before utility classes are resolved. Other charts
   * apply it later through the slot. A slot classes object replaces that map. */
  int vertical = x_missing(direction) ? pie : u_is(direction, "vertical");
  zx_value list =
      u_node("ul", u_is_object(classes) ? "" : "MuiChartsLegend-root", items);
  if (u_is_object(classes)) {
    add_class(list, chart_get(classes, "root"));
  } else {
    add_class(list, zxv_string(pie && vertical ? "MuiChartsLegend-vertical"
                                               : "MuiChartsLegend-horizontal"));
  }
  x_style(u_get(list, "props"), options,
          vertical ? "flex-direction:column;align-items:stretch" : NULL);
  add_class(list, chart_get(options, "className"));
  zx_value tab = chart_get(options, "tabIndex");
  if (!x_missing(tab)) {
    u_attr(list, "tabIndex", tab);
  }
  return list;
}

static zx_value legend(zx_value props, int lines) {
  zx_value series = chart_get(props, "series"), items = zxv_array();
  for (size_t i = 0; i < chart_count(series); i++) {
    zx_value label = x_label(u_at(series, i), "legend");
    if (!x_missing(label)) {
      zx_value config = u_at(series, i), class_name,
               color = x_color(props, config, i, &class_name);
      zx_value type = x_or(chart_get(config, "labelMarkType"),
                           zxv_string(lines ? "line+mark" : "square"));
      u_push(items, x_legend_entry(props, x_series_id(config, i), zxv_undefined(),
                                   u_length(items), label, type, color, class_name, 0));
    }
  }
  return x_legend_list(props, items, 0);
}

static zx_value square_legend(zx_value props) {
  return legend(props, 0);
}

static zx_value line_legend(zx_value props) {
  return legend(props, 1);
}

static zx_value slot_options(zx_value props, int is_legend, int pie) {
  const char *name = is_legend ? "legend" : "toolbar";
  zx_value options = chart_get(chart_get(props, "slotProps"), name);
  zx_value result = zxv_object();
  if (is_legend) {
    zx_value direction = x_or(chart_get(options, "direction"),
                              zxv_string(pie ? "vertical" : "horizontal"));
    u_set(result, "direction", direction);
    zx_value classes =
        zxv_record("root",
                   zxv_string(pie && u_is(direction, "vertical")
                                  ? "MuiChartsLegend-root MuiChartsLegend-vertical"
                                  : "MuiChartsLegend-root MuiChartsLegend-horizontal"),
                   "item", zxv_string("MuiChartsLegend-item"), "mark",
                   zxv_string("MuiChartsLegend-mark"), "label",
                   zxv_string("MuiChartsLegend-label"), "series",
                   zxv_string("MuiChartsLegend-series"), "hidden",
                   zxv_string("MuiChartsLegend-hidden"));
    u_set(result, "classes", classes);
  }
  if (u_is_object(options)) {
    zx_value keys = zxv_keys(options);
    for (size_t i = 0; i < chart_count(keys); i++) {
      zx_value key = u_at(keys, i);
      if (!is_legend || !u_is(key, "position")) {
        zxv_set(result, key, zxv_get(options, key));
      }
    }
  }
  return result;
}

static zx_value pixels_or_all(zx_value props, const char *name) {
  zx_value size = chart_get(props, name);
  return zxv_is_number(size) ? u_pixels("", u_value_number(size), "px")
                             : zxv_string("100%");
}

/* The chart around what DRAW returns. */
static zx_value sized(zx_value self, zx_value args) {
  zx_value place = u_at(args, 0), known = u_at(self, 0);
  if (u_is_object(known) && u_num(known, "width") == u_num(place, "width") &&
      u_num(known, "height") == u_num(place, "height")) {
    return zxv_boolean(0);
  }
  zxv_call1(u_at(self, 1), place);
  return zxv_boolean(1);
}

static zx_value item_visible(zx_value props, zx_value args) {
  return zxv_boolean(!x_series_hidden(props, chart_get(u_at(args, 0), "seriesId")));
}

/* As in the MUI X 9.20 provider, initialize IDs and colors before grouping.
 * Processed order controls both the plot and the legend. Radar has a separate
 * provider that initializes its public API and owns its series configuration. */
static zx_value process_series(zx_value props, zx_value kind) {
  if (u_is(kind, "radar")) {
    zx_value api = chart_get(props, "apiRef");
    if (u_is_object(api) && x_missing(chart_get(api, "current"))) {
      u_set(api, "current", zxv_object());
    }
    return props;
  }
  zx_value configs = chart_get(props, "seriesConfig");
  if (x_missing(configs) || x_missing(kind)) {
    return props;
  }
  zx_value config = zxv_get(configs, kind), source = chart_get(props, "series");
  if (x_missing(config) || !chart_count(source)) {
    return props;
  }
  zx_value colors = chart_get(props, "colors"),
           defaults = chart_get(config, "getSeriesWithDefaultValues");
  if (x_missing(colors)) {
    colors = zxv_array();
    for (size_t i = 0; i < 7; i++) {
      zx_value cls;
      u_push(colors, x_color(props, zxv_undefined(), i, &cls));
    }
  }
  zx_value series = zxv_object(), order = zxv_array();
  for (size_t i = 0; i < chart_count(source); i++) {
    zx_value entry = zxv_record("type", kind);
    copy_fields(entry, u_at(source, i));
    if (u_is_function(defaults)) {
      entry = zxv_call(defaults,
                       zxv_list(entry, zxv_number(i), colors, zxv_string("light")));
    }
    zx_value id = x_series_id(entry, i);
    zxv_set(series, zxv_to_string(id), entry);
    u_push(order, id);
  }
  zx_value group = zxv_record("series", series, "seriesOrder", order),
           processor = chart_get(config, "seriesProcessor");
  if (u_is_function(processor)) {
    group = x_or(zxv_call3(processor, group, chart_get(props, "dataset"),
                           zxv_bind(item_visible, props)),
                 group);
  }
  series = chart_get(group, "series");
  order = chart_get(group, "seriesOrder");
  zx_value out = zxv_array(), own = zxv_object();
  for (size_t i = 0; i < chart_count(order); i++) {
    u_push(out, zxv_get(series, zxv_to_string(u_at(order, i))));
  }
  copy_fields(own, props);
  u_set(own, "series", out);
  return own;
}

/* Track the pointer separately from the selected mark. A pointer may move
 * within a mark, and a brush can hide the tooltip without losing selection. */
enum { POINTER_MOVE, POINTER_LEAVE, POINTER_DOWN, POINTER_UP, POINTER_CANCEL };

static zx_value chart_pointer(zx_value self, zx_value args) {
  zx_value props = u_at(self, 0), event = u_at(args, 0), previous = u_at(self, 1),
           state = u_at(self, 2), last = u_at(state, 0);
  int action = (int)u_at_number(self, 3);
  zx_value result =
      u_is_function(previous) ? zxv_call1(previous, event) : zxv_undefined();
  if (action == POINTER_LEAVE || action == POINTER_CANCEL) {
    zxv_call1(u_at(state, 1), zxv_null());
    return result;
  }
  zx_value box = chart_bounds(u_at(self, 4));
  double x = u_num(event, "clientX") - x_number(box, "x", 0),
         y = u_num(event, "clientY") - x_number(box, "y", 0);
  int held = zxv_truth(chart_get(last, "held")),
      dragging = zxv_truth(chart_get(last, "dragging"));
  if (action == POINTER_UP && dragging && u_is(u_at(self, 5), "scatter") &&
      u_is_function(chart_get(props, "__setItemHover"))) {
    x_hover_change(props, zxv_null());
  }
  int down = action == POINTER_DOWN || (action == POINTER_MOVE && held);
  int drag = action == POINTER_MOVE && held &&
             (dragging || x != u_num(last, "x") || y != u_num(last, "y"));
  zxv_call1(u_at(state, 1),
            zxv_record("x", zxv_number(x), "y", zxv_number(y), "held",
                       zxv_boolean(down), "dragging", zxv_boolean(drag)));
  return result;
}

static void pointer_events(zx_value props, zx_value layers, zx_value state, zx_value id,
                           zx_value kind, int brush) {
  if (!chart_count(layers)) {
    return;
  }
  zx_value svg = u_at(layers, 0);
  const char *names[] = {"onPointerMove", "onPointerLeave", "onPointerDown",
                         "onPointerUp", "onPointerCancel"};
  for (int i = 0; i < (brush ? 5 : 2); i++) {
    zx_value previous = chart_get(u_get(svg, "props"), names[i]);
    if (!brush && !u_is_function(previous)) {
      continue;
    }
    u_attr(svg, names[i],
           zxv_bind(chart_pointer,
                    zxv_list(props, previous, state, zxv_number(i), id, kind)));
  }
}

zx_value x_chart_custom(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                        const char *root, XLegend default_legend, int pie) {
  props = process_series(x_palette(props), kind);
  zx_value pointer = zxv_call1(u_get(hooks, "state"), zxv_null()),
           config = chart_get(props, "brushConfig");
  int brush = zxv_truth(chart_get(config, "enabled")),
      dragging = brush && zxv_truth(chart_get(u_at(pointer, 0), "dragging"));
  if (dragging &&
      zxv_truth(x_or(chart_get(config, "preventHighlight"), zxv_boolean(1)))) {
    zx_value own = zxv_object();
    copy_fields(own, props);
    u_set(own, "highlightedAxis", zxv_null());
    props = own;
  }
  if (!x_missing(u_at(pointer, 0)) ||
      u_is(chart_get(chart_get(chart_get(props, "slotProps"), "tooltip"), "anchor"),
           "node")) {
    zx_value own = zxv_object();
    copy_fields(own, props);
    u_set(own, "__pointer", u_at(pointer, 0));
    props = own;
  }
  zx_value own_id = zxv_call0(u_get(hooks, "id"));
  zx_value id = x_or(chart_get(props, "id"), own_id);
  zx_value size = zxv_call1(u_get(hooks, "state"), zxv_null());
  zx_value style = zxv_concat(zxv_string("width:"), pixels_or_all(props, "width"));
  style = zxv_concat(u_suffix(style, ";height:"), pixels_or_all(props, "height"));
  zx_value state = zxv_call1(u_get(hooks, "state"), zxv_null());
  zx_value focus = zxv_undefined();
  if (!x_missing(kind) && !zxv_truth(chart_get(props, "disableKeyboardNavigation"))) {
    zx_value current = u_at(state, 0);
    focus = zxv_record("current", current, "kind", kind, "id",
                       chart_id(id, "-keyboard"), "set", u_at(state, 1));
    if (focus_visible(current)) {
      u_set(focus, "visible", current);
    }
    if (!zxv_truth(chart_get(props, "loading"))) {
      zx_value own = zxv_object();
      copy_fields(own, props);
      u_set(own, "__keyboard", focus);
      props = own;
    }
  }
  if (pie) {
    zx_value item = chart_get(props, "tooltipItem");
    if (u_is_undefined(item)) {
      item = chart_get(props, "__itemHover");
    }
    if (!x_missing(item)) {
      if (x_missing(focus)) {
        focus = zxv_object();
      }
      u_set(focus, "tipItem", item);
    }
  }
  zx_value layers = draw(zxv_list(props, id, u_at(size, 0), focus), zxv_undefined());
  zx_value indicator = chart_get(focus, "indicator");
  if (!x_missing(indicator) && chart_count(layers)) {
    u_push(u_get(u_at(layers, 0), "children"), indicator);
  }
  chart_keyboard(props, state, kind, id, layers, focus);
  pointer_events(props, layers, pointer, id, kind, brush);
  zx_value tooltip =
      dragging && zxv_truth(x_or(chart_get(config, "preventTooltip"), zxv_boolean(1)))
          ? zxv_undefined()
          : x_tooltip(props, kind, chart_get(focus, "tipSlice"));
  if (!x_missing(tooltip)) {
    u_push(layers, tooltip);
  }
  zx_value surface =
      u_node("div", "MuiChartsLayerContainer-root MuiChartsSurface-root", layers);
  u_attr(surface, "onLayout", zxv_bind(sized, size));
  if (x_missing(chart_get(props, "id"))) {
    u_attr(surface, "id", id);
  }
  u_attr(surface, "style", style);
  u_attr(surface, "role", zxv_string("none"));
  if (!x_missing(chart_get(props, "title"))) {
    u_attr(surface, "aria-label", chart_get(props, "title"));
  }
  zx_value children = zxv_array(), about = chart_get(props, "desc");
  zx_value slots = chart_get(props, "slots"), toolbar = chart_get(slots, "toolbar");
  if (zxv_truth(chart_get(props, "showToolbar")) && u_is_function(toolbar)) {
    u_push(children, zxv_call1(toolbar, slot_options(props, 0, 0)));
  }
  if (!zxv_truth(chart_get(props, "hideLegend"))) {
    zx_value custom = chart_get(slots, "legend");
    zx_value names = u_is_function(custom)
                         ? zxv_call1(custom, slot_options(props, 1, pie))
                         : default_legend(props);
    if (!u_is_undefined(names)) {
      u_push(children, names);
    }
  }
  if (zxv_truth(about)) {
    zx_value text = u_node("span", "MuiCharts-description", about);
    zx_value about_id = chart_id(id, "-desc");
    u_attr(text, "id", about_id);
    u_attr(surface, "aria-describedby", about_id);
    u_push(children, text);
  }
  u_push(children, surface);
  zx_value own = chart_get(props, "className");
  zx_value class_name = zxv_string(root);
  if (!x_missing(own)) {
    class_name = zxv_concat(u_suffix(class_name, " "), own);
  }
  zx_value wrapper = zxv_record("className", class_name);
  x_style(wrapper, props,
          zxv_is_number(chart_get(props, "height")) ? NULL : "height:100%");
  return u_element(zxv_string("div"), wrapper, children);
}

zx_value x_chart_marks(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                       const char *root, int lines) {
  return x_chart_custom(props, hooks, kind, draw, root,
                        lines ? line_legend : square_legend, 0);
}

zx_value x_chart(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                 const char *root) {
  return x_chart_custom(props, hooks, kind, draw, root, square_legend, 0);
}
