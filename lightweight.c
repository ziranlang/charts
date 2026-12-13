#include "lightweight.h"

zx_value lw_constants(void) {
  zx_value styles = zxv_record("Solid", zxv_number(0), "Dotted", zxv_number(1),
                               "Dashed", zxv_number(2));
  return zxv_record("styles", styles, "modes", zxv_record("Normal", zxv_number(0)),
                    "colors", zxv_record("Solid", zxv_string("solid")));
}

static void merge_options(zx_value options, zx_value patch) {
  if (!u_is_object(patch)) {
    return;
  }
  zx_value keys = zxv_keys(patch);
  for (size_t i = 0; i < u_length(keys); i++) {
    zx_value key = u_at(keys, i), value = zxv_get(patch, key);
    if (u_is_object(value)) {
      zx_value target = zxv_get(options, key);
      if (!u_is_object(target)) {
        target = zxv_object();
        zxv_set(options, key, target);
      }
      merge_options(target, value);
    } else {
      zxv_set(options, key, value);
    }
  }
}

/* Each input is ordered, but indicators, holidays and whitespace bars need not
 * have identical calendars. Merge once per data batch, then use direct slots
 * for painting, hit tests and autoscaling throughout pans and zooms. */
static zx_value merge_times(zx_value times, zx_value data) {
  size_t i = 0, n = u_length(times), m = u_length(data);
  zx_value result = zxv_array();
  for (size_t j = 0; j < m; j++) {
    zx_value t = u_get(u_at(data, j), "time");
    if ((!zxv_is_string(t) && (!zxv_is_number(t) || !u_is_finite(zxv_as_number(t)))) ||
        (j && zxv_less_equal(t, u_get(u_at(data, j - 1), "time")))) {
      chart_error("Chart times must be unique and increasing");
    }
    while (i < n && zxv_less_equal(u_at(times, i), t)) {
      zx_value prior = u_at(times, i++);
      if (!zxv_equal(prior, t)) {
        u_push(result, prior);
      }
    }
    u_push(result, t);
  }
  while (i < n) {
    u_push(result, u_at(times, i++));
  }
  return result;
}

static void calendar(zx_value chart) {
  if (!lw_flag(chart, "dataDirty")) {
    return;
  }
  zx_value all = u_get(chart, "series"), times = zxv_array();
  for (size_t i = 0; i < u_length(all); i++) {
    times = merge_times(times, u_get(u_at(all, i), "data"));
  }
  u_set(chart, "times", times);
  for (size_t i = 0; i < u_length(all); i++) {
    zx_value series = u_at(all, i), data = u_get(series, "data"), slots = zxv_array();
    size_t row = 0;
    for (size_t j = 0; j < u_length(times) && row < u_length(data); j++) {
      zx_value item = u_at(data, row);
      if (zxv_equal(u_get(item, "time"), u_at(times, j))) {
        zxv_set(slots, zxv_number(j), item);
        row++;
      }
    }
    u_set(series, "slots", slots);
  }
  u_set(chart, "dataDirty", zxv_boolean(0));
}

static size_t lower_bound(zx_value times, zx_value time) {
  size_t lo = 0, hi = u_length(times);
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (zxv_less_equal(time, u_at(times, mid))) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return lo;
}

int lw_index(zx_value chart, zx_value time) {
  zx_value times = u_get(chart, "times");
  size_t i = lower_bound(times, time);
  return i < u_length(times) && zxv_equal(u_at(times, i), time) ? (int)i : -1;
}

zx_value lw_row(zx_value series, size_t index) {
  return chart_at(u_get(series, "slots"), index);
}

static zx_value bound_value(zx_value info, zx_value args) {
  (void)args;
  return info;
}

static void extend_range(zx_value chart, zx_value series) {
  zx_value options = u_get(series, "options"), kind = u_get(series, "kind"),
           scale = u_get(series, "scale");
  int candle = u_is(kind, "Candlestick");
  double low = CHART_INFINITY, high = -CHART_INFINITY;
  size_t end = u_num(chart, "end");
  for (size_t i = u_num(chart, "start"); i < end; i++) {
    zx_value row = lw_row(series, i);
    if (!u_is_object(row)) {
      continue;
    }
    double a = chart_number(row, candle ? "low" : "value"),
           b = candle ? chart_number(row, "high") : a;
    if (u_is_finite(a) && u_is_finite(b)) {
      low = chart_min(low, a);
      high = chart_max(high, b);
    }
  }
  if (low <= high && (u_is(kind, "Histogram") || u_is(kind, "Baseline"))) {
    double base = lw_number(u_get(options, "baseValue"), "price", 0);
    low = chart_min(low, base);
    high = chart_max(high, base);
  }
  zx_value provider = u_get(options, "autoscaleInfoProvider");
  if (u_is_function(provider)) {
    zx_value info =
        low <= high ? zxv_record("priceRange", zxv_record("minValue", zxv_number(low),
                                                          "maxValue", zxv_number(high)))
                    : zxv_null();
    zx_value range =
        chart_get(zxv_call1(provider, zxv_bind(bound_value, info)), "priceRange");
    low = chart_number(range, "minValue");
    high = chart_number(range, "maxValue");
  }
  if (low <= high) {
    u_number(scale, "low", chart_min(u_num(scale, "low"), low));
    u_number(scale, "high", chart_max(u_num(scale, "high"), high));
  }
}

static void size_scale(zx_value scale, double height) {
  zx_value margins = u_get(u_get(scale, "options"), "scaleMargins"),
           range = u_get(scale, "fixed");
  double low = lw_number(range, "from", u_num(scale, "low")),
         high = lw_number(range, "to", u_num(scale, "high"));
  u_set(scale, "ready", zxv_boolean(low <= high));
  if (low > high) {
    return;
  }
  if (low == high) {
    double pad = chart_max(0.01, fabs(low) * 0.01);
    low -= pad;
    high += pad;
  }
  double top = lw_number(margins, "top", 0.12),
         bottom = lw_number(margins, "bottom", 0.12);
  u_number(scale, "top", height * top);
  u_number(scale, "height", height * (1 - top - bottom));
  u_number(scale, "low", low);
  u_number(scale, "high", high);
}

static void layout(zx_value chart) {
  if (!lw_flag(chart, "dirty") || lw_flag(chart, "removed")) {
    return;
  }
  calendar(chart);
  zx_value options = u_get(chart, "options"), host = u_get(chart, "host"),
           all = u_get(chart, "series"), panes = u_get(chart, "panes"),
           scales = u_get(chart, "scales");
  double width = lw_number(options, "width", u_num(host, "clientWidth")),
         height = lw_number(options, "height", u_num(host, "clientHeight"));
  double axis = lw_number(u_get(options, "rightPriceScale"), "minimumWidth", 64);
  double plot = chart_max(0, width - axis), available = chart_max(0, height - 24);
  u_number(chart, "width", width);
  u_number(chart, "height", height);
  u_number(chart, "plot", plot);
  u_number(chart, "available", available);
  double count = u_length(u_get(chart, "times"));
  zx_value range = u_get(chart, "range");
  double from = lw_number(range, "from", 0),
         to = lw_number(range, "to", chart_max(count - 1, 0));
  u_number(chart, "from", from);
  u_number(chart, "to", to);
  u_number(chart, "step", plot / (to - from + 1));
  u_number(chart, "start", chart_min(count, chart_max(0, floor(from))));
  u_number(chart, "end", chart_min(count, chart_max(0, ceil(to) + 1)));
  double total = 0, offset = 0;
  for (size_t i = 0; i < u_length(panes); i++) {
    total += u_num(u_at(panes, i), "stretch");
  }
  for (size_t i = 0; i < u_length(panes); i++) {
    zx_value pane = u_at(panes, i);
    double size = available * u_num(pane, "stretch") / total;
    u_number(pane, "y", offset);
    u_number(pane, "height", size);
    offset += size;
  }
  for (size_t i = 0; i < u_length(scales); i++) {
    u_number(u_at(scales, i), "low", CHART_INFINITY);
    u_number(u_at(scales, i), "high", -CHART_INFINITY);
  }
  for (size_t i = 0; i < u_length(all); i++) {
    extend_range(chart, u_at(all, i));
  }
  for (size_t i = 0; i < u_length(scales); i++) {
    zx_value scale = u_at(scales, i);
    size_scale(scale, u_num(u_get(scale, "pane"), "height"));
  }
  u_set(chart, "dirty", zxv_boolean(0));
}

static void notify(zx_value listeners, zx_value value) {
  size_t count = u_length(listeners);
  for (size_t i = 0; i < count; i++) {
    zxv_call1(u_at(listeners, i), value);
  }
}

static zx_value redraw(zx_value chart, zx_value args) {
  (void)args;
  u_set(chart, "queued", zxv_boolean(0));
  if (lw_flag(chart, "removed")) {
    return zxv_undefined();
  }
  layout(chart);
  lw_paint(chart);
  return zxv_undefined();
}

static void invalidate(zx_value chart) {
  u_set(chart, "dirty", zxv_boolean(1));
  if (!lw_flag(chart, "queued") && !lw_flag(chart, "removed")) {
    u_set(chart, "queued", zxv_boolean(1));
    zxv_method1(u_get(chart, "window"), "queueMicrotask", zxv_bind(redraw, chart));
  }
}

static void change_range(zx_value chart, zx_value range) {
  u_set(chart, "range", range);
  invalidate(chart);
  zx_value listeners = u_get(chart, "ranges");
  if (u_length(listeners)) {
    layout(chart);
    notify(listeners,
           u_length(u_get(chart, "times"))
               ? zxv_record("from", u_get(chart, "from"), "to", u_get(chart, "to"))
               : zxv_null());
  }
}

static zx_value logical_range(double from, double to) {
  if (!u_is_finite(from) || !u_is_finite(to) || to < from || from >= CHART_SIZE_LIMIT) {
    chart_error("Invalid visible range");
  }
  return zxv_record("from", zxv_number(from), "to", zxv_number(to));
}

static zx_value set_range(zx_value chart, zx_value args) {
  calendar(chart);
  zx_value times = u_get(chart, "times"), range = u_at(args, 0);
  int count = (int)u_length(times);
  if (count) {
    double from = chart_min(count - 1, lower_bound(times, u_get(range, "from")));
    zx_value last = u_get(range, "to");
    int to = lower_bound(times, last);
    if (to >= count || !zxv_equal(u_at(times, to), last)) {
      to--;
    }
    change_range(chart, logical_range(from, chart_max(from, to)));
  }
  return zxv_undefined();
}

static zx_value set_logical(zx_value chart, zx_value args) {
  zx_value range = u_at(args, 0);
  change_range(chart,
               logical_range(chart_number(range, "from"), chart_number(range, "to")));
  return zxv_undefined();
}

static zx_value fit(zx_value chart, zx_value args) {
  (void)args;
  change_range(chart, zxv_undefined());
  return zxv_undefined();
}

static zx_value time_x(zx_value chart, zx_value args) {
  layout(chart);
  int i = lw_index(chart, u_at(args, 0));
  return i < 0 ? zxv_null() : zxv_number(lw_x(chart, i));
}

static zx_value plot_width(zx_value chart, zx_value args) {
  (void)args;
  layout(chart);
  return u_get(chart, "plot");
}

static zx_value subscribe(zx_value listeners, zx_value args) {
  u_push(listeners, u_at(args, 0));
  return zxv_undefined();
}

static zx_value apply_options(zx_value item, zx_value args) {
  merge_options(u_get(item, "options"), u_at(args, 0));
  invalidate(lw_option(item, "chart", item));
  return zxv_undefined();
}

static zx_value set_price_range(zx_value scale, zx_value args) {
  u_set(scale, "fixed", u_at(args, 0));
  invalidate(u_get(scale, "chart"));
  return zxv_undefined();
}

static zx_value make_scale(zx_value chart, zx_value pane) {
  zx_value scale = zxv_record("chart", chart, "pane", pane, "options", zxv_object());
  u_set(scale, "applyOptions", zxv_bind(apply_options, scale));
  u_set(scale, "setVisibleRange", zxv_bind(set_price_range, scale));
  u_push(u_get(chart, "scales"), scale);
  return scale;
}

static zx_value pane_height(zx_value pane, zx_value args) {
  (void)args;
  layout(u_get(pane, "chart"));
  return u_get(pane, "height");
}

static zx_value stretch(zx_value pane, zx_value args) {
  double factor = u_at_number(args, 0);
  if (factor <= 0) {
    chart_error("Pane stretch must be positive");
  }
  u_number(pane, "stretch", factor);
  invalidate(u_get(pane, "chart"));
  return zxv_undefined();
}

static zx_value get_pane(zx_value chart, size_t index) {
  zx_value panes = u_get(chart, "panes");
  while (u_length(panes) <= index) {
    zx_value pane = zxv_record("chart", chart, "stretch", zxv_number(1));
    u_set(pane, "getHeight", zxv_bind(pane_height, pane));
    u_set(pane, "setStretchFactor", zxv_bind(stretch, pane));
    u_set(pane, "scale", make_scale(chart, pane));
    u_push(panes, pane);
  }
  return u_at(panes, index);
}

static zx_value set_data(zx_value series, zx_value args) {
  zx_value chart = u_get(series, "chart");
  u_set(series, "data", u_at(args, 0));
  u_set(chart, "dataDirty", zxv_boolean(1));
  invalidate(chart);
  return zxv_undefined();
}

static zx_value price_y(zx_value series, zx_value args) {
  layout(u_get(series, "chart"));
  zx_value scale = u_get(series, "scale");
  return lw_flag(scale, "ready") ? zxv_number(lw_y(scale, u_at_number(args, 0)))
                                 : zxv_null();
}

static zx_value add_price_line(zx_value series, zx_value args) {
  zx_value line = zxv_object();
  merge_options(line, u_at(args, 0));
  u_push(u_get(series, "lines"), line);
  invalidate(u_get(series, "chart"));
  return line;
}

static zx_value remove_price_line(zx_value series, zx_value args) {
  zx_value lines = u_get(series, "lines");
  for (size_t i = 0; i < u_length(lines); i++) {
    if (zxv_equal(u_at(lines, i), u_at(args, 0))) {
      zxv_method2(lines, "splice", zxv_number(i), zxv_number(1));
      invalidate(u_get(series, "chart"));
      break;
    }
  }
  return zxv_undefined();
}

void lw_markers(zx_value series, zx_value markers) {
  for (size_t i = 0; i < u_length(markers); i++) {
    u_push(u_get(series, "markers"), u_at(markers, i));
  }
  invalidate(u_get(series, "chart"));
}

static zx_value add_series(zx_value chart, zx_value args) {
  zx_value kind = u_at(args, 0), options = zxv_object();
  merge_options(options, chart_at(args, 1));
  double index = u_length(args) > 2 ? u_at_number(args, 2) : 0;
  if (index < 0 || index != floor(index) || index >= CHART_SIZE_LIMIT) {
    chart_error("Invalid pane index");
  }
  zx_value pane = get_pane(chart, (size_t)index);
  zx_value scale = u_is(u_get(options, "priceScaleId"), "") ? make_scale(chart, pane)
                                                            : u_get(pane, "scale");
  zx_value series =
      zxv_record("kind", kind, "chart", chart, "options", options, "data", zxv_array());
  u_set(series, "scale", scale);
  u_set(series, "pane", pane);
  u_set(series, "lines", zxv_array());
  u_set(series, "markers", zxv_array());
  u_set(series, "setData", zxv_bind(set_data, series));
  u_set(series, "applyOptions", zxv_bind(apply_options, series));
  u_set(series, "priceScale", zxv_bind(bound_value, scale));
  u_set(series, "priceToCoordinate", zxv_bind(price_y, series));
  u_set(series, "createPriceLine", zxv_bind(add_price_line, series));
  u_set(series, "removePriceLine", zxv_bind(remove_price_line, series));
  if (u_is_undefined(u_get(scale, "first"))) {
    u_set(scale, "first", series);
  }
  u_push(u_get(chart, "series"), series);
  invalidate(chart);
  return series;
}

/* Freeze each event's series data. A later setData or pointer move must not
 * change the rows returned by a previously delivered event. */
static zx_value event_row(zx_value pairs, zx_value args) {
  for (size_t i = 0; i < u_length(pairs); i += 2) {
    if (zxv_equal(u_at(pairs, i), u_at(args, 0))) {
      return u_at(pairs, i + 1);
    }
  }
  return zxv_undefined();
}

static void cursor(zx_value chart, int index, double y, zx_value source, int click) {
  zx_value all = u_get(chart, "series"), pairs = zxv_array(), time = zxv_undefined();
  if (index >= 0 && (size_t)index < u_length(u_get(chart, "times"))) {
    time = u_at(u_get(chart, "times"), index);
    for (size_t i = 0; i < u_length(all); i++) {
      zx_value series = u_at(all, i), row = lw_row(series, index);
      if (u_is_object(row) &&
          (zxv_is_number(u_get(row, "value")) || zxv_is_number(u_get(row, "open")))) {
        u_push(pairs, series);
        u_push(pairs, row);
      }
    }
  }
  if (u_is_undefined(time)) {
    index = -1;
  }
  u_set(chart, "cursor", time);
  u_number(chart, "cursorY", y);
  lw_crosshair(chart, index, y);
  zx_value event = zxv_record("time", time, "sourceEvent", source, "seriesData",
                              zxv_record("get", zxv_bind(event_row, pairs)));
  notify(u_get(chart, click ? "clicks" : "moves"), event);
}

static zx_value position(zx_value chart, zx_value args) {
  layout(chart);
  zx_value series = u_at(args, 2), scale = u_get(series, "scale");
  if (lw_flag(scale, "ready")) {
    cursor(chart, lw_index(chart, u_at(args, 1)),
           u_num(u_get(series, "pane"), "y") + lw_y(scale, u_at_number(args, 0)),
           zxv_undefined(), 0);
  }
  return zxv_undefined();
}

static void move_range(zx_value chart, double from, double span) {
  double count = u_length(u_get(chart, "times"));
  span = chart_min(count, chart_max(1, span));
  from = chart_min(count - span, chart_max(0, from));
  change_range(chart, logical_range(from, from + span - 1));
}

static zx_value pointer(zx_value chart, zx_value args) {
  zx_value event = u_at(args, 0), type = u_get(event, "type"),
           svg = u_get(chart, "svg");
  layout(chart);
  double step = u_num(chart, "step"), from = u_num(chart, "from"),
         span = u_num(chart, "to") - from + 1;
  if (step <= 0 || !u_length(u_get(chart, "times"))) {
    return zxv_undefined();
  }
  zx_value rect = zxv_method0(svg, "getBoundingClientRect");
  double x = u_num(event, "clientX") - u_num(rect, "left"),
         y = u_num(event, "clientY") - u_num(rect, "top");
  if (u_is(type, "pointerdown")) {
    u_number(chart, "drag", x);
    u_number(chart, "origin", from);
    u_set(chart, "panned", zxv_boolean(0));
    if (u_is_function(u_get(svg, "setPointerCapture")) && u_num(event, "buttons") > 0) {
      zxv_method1(svg, "setPointerCapture", u_get(event, "pointerId"));
    }
  } else if (u_is(type, "pointerup") || u_is(type, "pointercancel")) {
    u_set(chart, "drag", zxv_undefined());
  } else if (u_is(type, "pointerleave")) {
    cursor(chart, -1, 0, event, 0);
  } else if (u_is(type, "wheel")) {
    zxv_method0(event, "preventDefault");
    double factor = u_num(event, "deltaY") > 0 ? 1.25 : 0.8;
    double next =
        chart_min(u_length(u_get(chart, "times")), chart_max(1, span * factor));
    move_range(chart, from + (span - next) * x / u_num(chart, "plot"), next);
  } else {
    int click = u_is(type, "click");
    if (click && lw_flag(chart, "panned")) {
      return zxv_undefined();
    }
    if (!click && zxv_is_number(u_get(chart, "drag"))) {
      double dx = u_num(chart, "drag") - x;
      if (fabs(dx) > 2) {
        u_set(chart, "panned", zxv_boolean(1));
      }
      if (lw_flag(chart, "panned")) {
        move_range(chart, u_num(chart, "origin") + dx / step, span);
      }
      return zxv_undefined();
    }
    int i =
        x >= 0 && x < u_num(chart, "plot") && y >= 0 && y < u_num(chart, "available")
            ? (int)floor(from + x / step)
            : -1;
    cursor(chart, i, y, event, click);
  }
  return zxv_undefined();
}

static zx_value resized(zx_value chart, zx_value args) {
  (void)args;
  if (!lw_flag(chart, "removed")) {
    zx_value host = u_get(chart, "host");
    if (u_num(chart, "width") != u_num(host, "clientWidth") ||
        u_num(chart, "height") != u_num(host, "clientHeight")) {
      invalidate(chart);
    }
  }
  return zxv_undefined();
}

static void input_listeners(zx_value chart, int attach) {
  const char *events[] = {"pointerdown",  "pointermove", "pointerup", "pointercancel",
                          "pointerleave", "click",       "wheel"};
  for (size_t i = 0; i < u_count(events); i++) {
    zx_value svg = u_get(chart, "svg"), name = zxv_string(events[i]),
             handler = u_get(chart, "pointer");
    if (attach) {
      zxv_method2(svg, "addEventListener", name, handler);
    } else {
      zxv_method2(svg, "removeEventListener", name, handler);
    }
  }
}

static zx_value remove_chart(zx_value chart, zx_value args) {
  (void)args;
  if (!lw_flag(chart, "removed")) {
    u_set(chart, "removed", zxv_boolean(1));
    input_listeners(chart, 0);
    if (lw_flag(chart, "observer")) {
      zxv_method0(u_get(chart, "observer"), "disconnect");
    }
    if (lw_flag(chart, "resize")) {
      zxv_method2(u_get(chart, "window"), "removeEventListener", zxv_string("resize"),
                  u_get(chart, "resize"));
    }
    zxv_method0(u_get(chart, "svg"), "remove");
    u_set(chart, "moves", zxv_array());
    u_set(chart, "clicks", zxv_array());
    u_set(chart, "ranges", zxv_array());
  }
  return zxv_undefined();
}

zx_value lw_create_chart(zx_value host, zx_value options) {
  zx_value doc = u_get(host, "ownerDocument"), window = u_get(doc, "defaultView");
  zx_value svg =
      zxv_method2(doc, "createElementNS", zxv_string("http://www.w3.org/2000/svg"),
                  zxv_string("svg"));
  zx_value chart =
      zxv_record("host", host, "window", window, "svg", svg, "options", zxv_object());
  merge_options(u_get(chart, "options"), options);
  u_set(chart, "series", zxv_array());
  u_set(chart, "times", zxv_array());
  u_set(chart, "panes", zxv_array());
  u_set(chart, "scales", zxv_array());
  u_set(chart, "moves", zxv_array());
  u_set(chart, "clicks", zxv_array());
  u_set(chart, "ranges", zxv_array());
  zx_value time = zxv_object();
  u_set(time, "width", zxv_bind(plot_width, chart));
  u_set(time, "timeToCoordinate", zxv_bind(time_x, chart));
  u_set(time, "setVisibleRange", zxv_bind(set_range, chart));
  u_set(time, "setVisibleLogicalRange", zxv_bind(set_logical, chart));
  u_set(time, "fitContent", zxv_bind(fit, chart));
  u_set(time, "subscribeVisibleLogicalRangeChange",
        zxv_bind(subscribe, u_get(chart, "ranges")));
  zx_value primary = get_pane(chart, 0);
  u_set(chart, "pointer", zxv_bind(pointer, chart));
  input_listeners(chart, 1);
  zxv_method1(host, "appendChild", svg);
  if (zxv_truth(chart_get(options, "autoSize"))) {
    zx_value resize = zxv_bind(resized, chart),
             constructor = u_get(window, "ResizeObserver");
    u_set(chart, "resize", resize);
    zxv_method2(window, "addEventListener", zxv_string("resize"), resize);
    if (u_is_function(constructor)) {
      zx_value observer = zxv_method2(u_get(window, "Reflect"), "construct",
                                      constructor, zxv_list(resize));
      zxv_method1(observer, "observe", host);
      u_set(chart, "observer", observer);
    }
  }
  invalidate(chart);
  zx_value api = zxv_object();
  u_set(api, "addSeries", zxv_bind(add_series, chart));
  u_set(api, "applyOptions", zxv_bind(apply_options, chart));
  u_set(api, "panes", zxv_bind(bound_value, u_get(chart, "panes")));
  u_set(api, "priceScale", zxv_bind(bound_value, u_get(primary, "scale")));
  u_set(api, "timeScale", zxv_bind(bound_value, time));
  u_set(api, "subscribeCrosshairMove", zxv_bind(subscribe, u_get(chart, "moves")));
  u_set(api, "subscribeClick", zxv_bind(subscribe, u_get(chart, "clicks")));
  u_set(api, "setCrosshairPosition", zxv_bind(position, chart));
  u_set(api, "remove", zxv_bind(remove_chart, chart));
  return api;
}
