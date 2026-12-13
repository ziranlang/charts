#include "lightweight.h"

zx_value zx_time_format_utc(zx_value milliseconds);

static void attr(zx_value node, const char *key, zx_value value) {
  zxv_method2(node, "setAttribute", zxv_string(key), zxv_to_string(value));
}

static void number_attr(zx_value node, const char *key, double value) {
  attr(node, key, zxv_number(value));
}

static zx_value element(zx_value parent, const char *tag) {
  zx_value node =
      zxv_method2(u_get(parent, "ownerDocument"), "createElementNS",
                  zxv_string("http://www.w3.org/2000/svg"), zxv_string(tag));
  zxv_method1(parent, "appendChild", node);
  return node;
}

static zx_value color(zx_value options, const char *key, const char *initial) {
  return lw_option(options, key, zxv_string(initial));
}

static void stroke(zx_value node, zx_value paint, double width, int style) {
  attr(node, "stroke", paint);
  number_attr(node, "stroke-width", width);
  if (style) {
    attr(node, "stroke-dasharray", zxv_string(style == 1 ? "1 3" : "6 4"));
  }
}

static zx_value line(zx_value parent, double x1, double y1, double x2, double y2,
                     zx_value paint) {
  zx_value node = element(parent, "line");
  number_attr(node, "x1", x1);
  number_attr(node, "x2", x2);
  number_attr(node, "y1", y1);
  number_attr(node, "y2", y2);
  attr(node, "stroke", paint);
  return node;
}

static zx_value label(zx_value parent, double x, double y, zx_value text,
                      const char *anchor) {
  zx_value node = element(parent, "text");
  number_attr(node, "x", x);
  number_attr(node, "y", y);
  attr(node, "text-anchor", zxv_string(anchor));
  u_set(node, "textContent", text);
  return node;
}

static zx_value path(zx_value parent, zx_value data, zx_value fill) {
  zx_value node = element(parent, "path");
  attr(node, "d", data);
  attr(node, "fill", fill);
  return node;
}

static zx_value price_text(zx_value chart, zx_value scale, double value) {
  zx_value options = u_get(chart, "options"),
           format =
               chart_get(chart_get(u_get(scale, "first"), "options"), "priceFormat");
  zx_value formatter = chart_get(format, "formatter");
  if (!u_is_function(formatter)) {
    formatter = chart_get(u_get(options, "localization"), "priceFormatter");
  }
  if (u_is_function(formatter)) {
    return zxv_call1(formatter, zxv_number(value));
  }
  if (u_is(chart_get(format, "type"), "volume")) {
    double unit = fabs(value) >= 1e9   ? 1e9
                  : fabs(value) >= 1e6 ? 1e6
                  : fabs(value) >= 1e3 ? 1e3
                                       : 1;
    return u_suffix(
        zxv_method1(zxv_number(value / unit), "toFixed", zxv_number(unit > 1 ? 1 : 0)),
        unit == 1e9   ? "B"
        : unit == 1e6 ? "M"
        : unit == 1e3 ? "K"
                      : "");
  }
  return zxv_method1(zxv_number(value), "toFixed", zxv_number(2));
}

static zx_value time_text(zx_value chart, zx_value time) {
  if (zxv_is_string(time)) {
    return time;
  }
  zx_value utc = zx_time_format_utc(zxv_number(zxv_as_number(time) * 1000));
  zx_value options = u_get(u_get(chart, "options"), "timeScale");
  if (zxv_truth(chart_get(options, "timeVisible"))) {
    return zxv_method2(
        utc, "slice", zxv_number(11),
        zxv_number(zxv_truth(chart_get(options, "secondsVisible")) ? 19 : 16));
  }
  return zxv_method2(utc, "slice", zxv_number(0), zxv_number(10));
}

static void axes(zx_value chart, zx_value svg) {
  zx_value options = u_get(chart, "options"), grid = u_get(options, "grid"),
           panes = u_get(chart, "panes");
  zx_value vert = color(chart_get(grid, "vertLines"), "color", "#e2e8f0"),
           horz = color(chart_get(grid, "horzLines"), "color", "#e2e8f0");
  zx_value separator =
      lw_option(chart_get(u_get(options, "layout"), "panes"), "separatorColor", horz);
  double width = u_num(chart, "plot"), height = u_num(chart, "available");
  line(svg, width, 0, width, height,
       lw_option(u_get(options, "rightPriceScale"), "borderColor", vert));
  line(svg, 0, height, width, height,
       lw_option(u_get(options, "timeScale"), "borderColor", horz));
  for (size_t i = 0; i < u_length(panes); i++) {
    zx_value pane = u_at(panes, i), scale = u_get(pane, "scale");
    double y = u_num(pane, "y"), h = u_num(pane, "height");
    if (i) {
      line(svg, 0, y, u_num(chart, "width"), y, separator);
    }
    if (!lw_flag(scale, "ready")) {
      continue;
    }
    int ticks = chart_max(1, floor(h / 48));
    for (int j = 0; j < ticks; j++) {
      double fraction = (j + 0.5) / ticks;
      double value = u_num(scale, "high") -
                     fraction * (u_num(scale, "high") - u_num(scale, "low"));
      double py = y + lw_y(scale, value);
      line(svg, 0, py, width, py, horz);
      label(svg, width + 5, py + 4, price_text(chart, scale, value), "start");
    }
  }
  int stride = chart_max(1, ceil(92 / u_num(chart, "step")));
  size_t end = u_num(chart, "end");
  for (size_t i = u_num(chart, "start"); i < end; i += stride) {
    double x = lw_x(chart, i);
    if (x < 0 || x > width) {
      continue;
    }
    line(svg, x, 0, x, height, vert);
    label(svg, chart_min(width - 32, chart_max(32, x)), height + 16,
          time_text(chart, u_at(u_get(chart, "times"), i)), "middle");
  }
}

/* Use one path per paint for candles and volume. The number of DOM nodes
 * stays bounded by the palette even for a multi-year history. */
static void bars(zx_value chart, zx_value group, zx_value series) {
  zx_value scale = u_get(series, "scale"), options = u_get(series, "options"),
           palette = zxv_array(), paths = zxv_array();
  int candle = u_is(u_get(series, "kind"), "Candlestick");
  double step = u_num(chart, "step"),
         width = candle ? chart_candle_body_width(step, 1) : chart_max(1, step * 0.8);
  size_t end = u_num(chart, "end");
  for (size_t i = u_num(chart, "start"); i < end; i++) {
    zx_value row = lw_row(series, i);
    double close = chart_number(row, candle ? "close" : "value"),
           open = candle ? chart_number(row, "open") : 0;
    if (!u_is_finite(close) || !u_is_finite(open)) {
      continue;
    }
    int up = close >= open;
    zx_value paint =
        candle
            ? color(options, up ? "upColor" : "downColor", up ? "#26a69a" : "#ef5350")
            : lw_option(row, "color", color(options, "color", "#26a69a"));
    double x = lw_x(chart, i), a = lw_y(scale, open), b = lw_y(scale, close);
    for (int wick = candle; wick >= 0; wick--) {
      zx_value ink =
          wick ? lw_option(options, up ? "wickUpColor" : "wickDownColor", paint)
               : paint;
      double weight = wick ? 1 : width;
      size_t k = 0;
      while (k < u_length(palette) &&
             (!zxv_equal(u_get(u_at(palette, k), "paint"), ink) ||
              u_num(u_at(palette, k), "width") != weight)) {
        k++;
      }
      if (k == u_length(palette)) {
        u_push(palette, zxv_record("paint", ink, "width", zxv_number(weight)));
        u_push(paths, zxv_array());
      }
      double start = wick ? lw_y(scale, chart_number(row, "high")) : chart_min(a, b);
      double bottom = wick ? lw_y(scale, chart_number(row, "low")) : chart_max(a, b);
      if (!wick && candle) {
        bottom = chart_max(start + 1, bottom);
      }
      zx_value parts = u_at(paths, k);
      u_push(parts, zxv_string("M"));
      u_push(parts, zxv_number(x));
      u_push(parts, zxv_string(" "));
      u_push(parts, zxv_number(start));
      u_push(parts, zxv_string("V"));
      u_push(parts, zxv_number(bottom));
    }
  }
  for (size_t i = 0; i < u_length(paths); i++) {
    zx_value style = u_at(palette, i),
             data = zxv_method1(u_at(paths, i), "join", zxv_string(""));
    stroke(path(group, data, zxv_string("none")), u_get(style, "paint"),
           u_num(style, "width"), 0);
  }
}

static zx_value gradient(zx_value parent, zx_value options, double height, double split,
                         int fill) {
  zx_value node = element(parent, "linearGradient"),
           doc = u_get(parent, "ownerDocument");
  int id = 0;
  while (zxv_truth(
      zxv_method1(doc, "getElementById", u_pixels("chart-gradient-", id, "")))) {
    id++;
  }
  attr(node, "id", u_pixels("chart-gradient-", id, ""));
  attr(node, "gradientUnits", zxv_string("userSpaceOnUse"));
  number_attr(node, "x1", 0);
  number_attr(node, "x2", 0);
  number_attr(node, "y1", 0);
  number_attr(node, "y2", height);
  const char *fills[] = {"topFillColor1", "topFillColor2", "bottomFillColor1",
                         "bottomFillColor2"};
  for (int i = 0; i < 4; i++) {
    zx_value stop = element(node, "stop");
    number_attr(stop, "offset", i == 0 ? 0 : i == 3 ? 1 : split);
    attr(stop, "stop-color",
         color(options,
               fill    ? fills[i]
               : i < 2 ? "topLineColor"
                       : "bottomLineColor",
               i < 2 ? "#26a69a" : "#ef5350"));
  }
  return u_pixels("url(#chart-gradient-", id, ")");
}

static void curve(zx_value chart, zx_value group, zx_value series) {
  zx_value scale = u_get(series, "scale"), options = u_get(series, "options"),
           parts = zxv_array();
  size_t end = u_num(chart, "end");
  double first = 0, last = 0;
  for (size_t i = u_num(chart, "start"); i < end; i++) {
    double value = chart_number(lw_row(series, i), "value");
    if (!u_is_finite(value)) {
      continue;
    }
    last = lw_x(chart, i);
    if (!u_length(parts)) {
      first = last;
    }
    u_push(parts, zxv_string(u_length(parts) ? "L" : "M"));
    u_push(parts, zxv_number(last));
    u_push(parts, zxv_string(" "));
    u_push(parts, zxv_number(lw_y(scale, value)));
  }
  if (!u_length(parts)) {
    return;
  }
  zx_value data = zxv_method1(parts, "join", zxv_string("")),
           ink = color(options, "color", "#2962ff");
  if (u_is(u_get(series, "kind"), "Baseline")) {
    double h = u_num(u_get(series, "pane"), "height"),
           base = lw_y(scale, lw_number(u_get(options, "baseValue"), "price", 0));
    double split = chart_max(0, chart_min(1, base / h));
    zx_value area =
        u_number_suffix(u_number_suffix(u_suffix(data, "V"), base, "H"), first, "Z");
    path(group, area, gradient(group, options, h, split, 1));
    ink = gradient(group, options, h, split, 0);
  }
  stroke(path(group, data, zxv_string("none")), ink, lw_number(options, "lineWidth", 2),
         u_num(options, "lineStyle"));
}

static void annotations(zx_value chart, zx_value group, zx_value series) {
  zx_value scale = u_get(series, "scale"), lines = u_get(series, "lines"),
           markers = u_get(series, "markers");
  double width = u_num(chart, "plot"), height = u_num(u_get(series, "pane"), "height");
  zx_value options = u_get(series, "options"), kind = u_get(series, "kind"),
           data = u_get(series, "data");
  if (u_length(data) && zxv_equal(scale, u_get(u_get(series, "pane"), "scale"))) {
    zx_value last = u_at(data, u_length(data) - 1);
    int candle = u_is(kind, "Candlestick");
    double value = chart_number(last, candle ? "close" : "value");
    if (u_is_finite(value)) {
      double y = lw_y(scale, value);
      int up = value >= chart_number(last, "open");
      zx_value paint =
          candle
              ? color(options, up ? "upColor" : "downColor", up ? "#26a69a" : "#ef5350")
              : lw_option(last, "color", color(options, "color", "#2962ff"));
      if (y >= 0 && y <= height) {
        if (zxv_truth(lw_option(options, "priceLineVisible", zxv_boolean(1)))) {
          stroke(line(group, 0, y, width, y, paint), paint, 1, 2);
        }
        if (zxv_truth(lw_option(options, "lastValueVisible", zxv_boolean(1)))) {
          attr(label(u_get(chart, "svg"), width + 5,
                     u_num(u_get(series, "pane"), "y") + y + 4,
                     price_text(chart, scale, value), "start"),
               "fill", paint);
        }
      }
    }
  }
  for (size_t i = 0; i < u_length(lines); i++) {
    zx_value item = u_at(lines, i), ink = u_get(item, "color"),
             title = u_get(item, "title");
    double value = u_num(item, "price"), y = lw_y(scale, value);
    if (y < 0 || y > height) {
      continue;
    }
    stroke(line(group, 0, y, width, y, ink), ink, lw_number(item, "lineWidth", 1),
           u_num(item, "lineStyle"));
    if (zxv_truth(title)) {
      attr(label(group, width - 4, y - 3, title, "end"), "fill", ink);
    }
    if (zxv_truth(lw_option(item, "axisLabelVisible", zxv_boolean(1)))) {
      attr(label(u_get(chart, "svg"), width + 5,
                 u_num(u_get(series, "pane"), "y") + y + 4,
                 price_text(chart, scale, value), "start"),
           "fill", ink);
    }
  }
  for (size_t i = 0; i < u_length(markers); i++) {
    zx_value item = u_at(markers, i), ink = u_get(item, "color"),
             shape = u_get(item, "shape");
    int index = lw_index(chart, u_get(item, "time"));
    if (index < 0) {
      continue;
    }
    zx_value row = lw_row(series, index);
    int below = u_is(u_get(item, "position"), "belowBar");
    double value = lw_number(row, below ? "low" : "high", chart_number(row, "value"));
    if (!u_is_finite(value)) {
      continue;
    }
    double x = lw_x(chart, index), r = 4 * lw_number(item, "size", 1),
           y = lw_y(scale, value) + (below ? 1 : -1) * (r + 4);
    if (u_is(shape, "circle")) {
      zx_value mark = element(group, "circle");
      number_attr(mark, "cx", x);
      number_attr(mark, "cy", y);
      number_attr(mark, "r", r);
      attr(mark, "fill", ink);
    } else {
      zx_value arrow = path(group, zxv_string("M0 -6L5 0H2V5H-2V0H-5Z"), ink);
      attr(arrow, "transform",
           u_number_suffix(u_pixels("translate(", x, " "), y,
                           u_is(shape, "arrowDown") ? ") rotate(180)" : ")"));
    }
    if (lw_flag(item, "text")) {
      attr(label(group, chart_max(14, chart_min(width - 14, x)),
                 below ? chart_min(height - 2, y + r + 12) : chart_max(10, y - r - 4),
                 u_get(item, "text"), "middle"),
           "fill", ink);
    }
  }
}

void lw_crosshair(zx_value chart, double index, double y) {
  zx_value group = u_get(chart, "crosshair");
  if (!zxv_truth(group)) {
    return;
  }
  u_set(group, "textContent", zxv_string(""));
  double x = lw_x(chart, index), width = u_num(chart, "plot"),
         height = u_num(chart, "available");
  if (index < 0 || x < 0 || x > width || y < 0 || y > height) {
    return;
  }
  zx_value ink =
      color(u_get(u_get(chart, "options"), "layout"), "textColor", "#64748b");
  stroke(line(group, x, 0, x, height, ink), ink, 1, 2);
  stroke(line(group, 0, y, width, y, ink), ink, 1, 2);
}

void lw_paint(zx_value chart) {
  zx_value svg = u_get(chart, "svg"), options = u_get(chart, "options"),
           layout = u_get(options, "layout"), series = u_get(chart, "series");
  u_set(svg, "textContent", zxv_string(""));
  number_attr(svg, "width", u_num(chart, "width"));
  number_attr(svg, "height", u_num(chart, "height"));
  attr(svg, "style",
       zxv_string("display:block;touch-action:none;user-select:none;cursor:crosshair"));
  attr(svg, "font-family", color(layout, "fontFamily", "system-ui"));
  number_attr(svg, "font-size", 11);
  attr(svg, "fill", color(layout, "textColor", "#475569"));
  if (u_num(chart, "plot") <= 0 || u_num(chart, "available") <= 0) {
    return;
  }
  zx_value bg = element(svg, "rect");
  attr(bg, "width", zxv_string("100%"));
  attr(bg, "height", zxv_string("100%"));
  attr(bg, "fill", color(chart_get(layout, "background"), "color", "transparent"));
  axes(chart, svg);
  for (size_t i = 0; i < u_length(series); i++) {
    zx_value item = u_at(series, i), pane = u_get(item, "pane"),
             kind = u_get(item, "kind");
    if (!lw_flag(u_get(item, "scale"), "ready")) {
      continue;
    }
    zx_value group = element(svg, "svg");
    number_attr(group, "y", u_num(pane, "y"));
    number_attr(group, "height", u_num(pane, "height"));
    number_attr(group, "width", u_num(chart, "plot"));
    attr(group, "overflow", zxv_string("hidden"));
    attr(group, "data-series", kind);
    if (u_is(kind, "Line") || u_is(kind, "Baseline")) {
      curve(chart, group, item);
    } else {
      bars(chart, group, item);
    }
    annotations(chart, group, item);
  }
  zx_value group = element(svg, "g");
  attr(group, "pointer-events", zxv_string("none"));
  u_set(chart, "crosshair", group);
  if (!u_is_undefined(u_get(chart, "cursor"))) {
    lw_crosshair(chart, lw_index(chart, u_get(chart, "cursor")),
                 u_num(chart, "cursorY"));
  }
}
