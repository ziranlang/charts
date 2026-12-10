#include "chart.h"

#include <math.h>
#include <stdlib.h>

double chart_series_x(ZxRuntime *r, ZxValue point, double width) {
  return trunc(fmax(0, fmin(1, chart_number(r, point, "x"))) * width);
}

double chart_series_y(ZxRuntime *r, ZxValue series, ZxValue point, double height) {
  double minimum = chart_number(r, series, "minimum");
  double maximum = chart_number(r, series, "maximum");
  double range = maximum > minimum ? maximum - minimum : 1;
  double value = fmax(0, fmin(range, chart_number(r, point, "value") - minimum));
  return height - trunc(height * value / range);
}

typedef struct {
  ZxValue color;
  double width;
  ChartText path;
} SeriesGroup;

ZxValue chart_series_strokes(ZxRuntime *r, ZxValue rows, double width, double height) {
  size_t capacity = chart_count(rows), group_count = 0;
  SeriesGroup *groups = chart_allocate(capacity, sizeof(*groups));
  for (size_t i = 0; i < capacity; i++) {
    ZxValue row = chart_at(rows, i), points = chart_get(r, row, "points");
    size_t length = chart_count(points);
    if (!length) {
      continue;
    }
    ZxValue color = chart_get(r, row, "color");
    double weight = length == 1 ? 5 : 1;
    size_t group = 0;
    while (group < group_count && (groups[group].width != weight ||
                                   !chart_equal(groups[group].color, color))) {
      group++;
    }
    if (group == group_count) {
      groups[group].color = color;
      groups[group].width = weight;
      group_count++;
    }
    ChartText *path = &groups[group].path;
    for (size_t j = 0; j < length; j++) {
      ZxValue point = chart_at(points, j);
      chart_append(path, j ? " L" : " M");
      chart_append_point(path, chart_series_x(r, point, width), " ",
                         chart_series_y(r, row, point, height));
    }
    if (length == 1) {
      ZxValue point = chart_at(points, 0);
      chart_append(path, " L");
      chart_append_point(path, chart_series_x(r, point, width), " ",
                         chart_series_y(r, row, point, height));
    }
  }
  ZxValue *strokes = chart_allocate(group_count, sizeof(*strokes));
  for (size_t i = 0; i < group_count; i++) {
    ZxUiProperty properties[] = {{"color", groups[i].color},
                                 {"path", chart_finish(r, &groups[i].path)},
                                 {"width", zx_number(groups[i].width)}};
    strokes[i] = chart_object(r, properties, 3);
  }
  ZxValue result = zx_array(r, strokes, group_count);
  free(strokes);
  free(groups);
  return result;
}

static double segment_distance(double x, double y, double x1, double y1, double x2,
                               double y2) {
  double dx = x2 - x1, dy = y2 - y1, length = dx * dx + dy * dy;
  double amount =
      length > 0 ? fmax(0, fmin(1, ((x - x1) * dx + (y - y1) * dy) / length)) : 0;
  double near_x = x1 + amount * dx, near_y = y1 + amount * dy;
  return (x - near_x) * (x - near_x) + (y - near_y) * (y - near_y);
}

ZxValue chart_selection(ZxRuntime *r, ZxValue id, double index) {
  ZxUiProperty properties[] = {{"id", id}, {"index", zx_number(index)}};
  return chart_object(r, properties, 2);
}

ZxValue chart_nearest_series(ZxRuntime *r, ZxValue rows, ZxValue selected, double x,
                             double y, double width, double height, double radius) {
  size_t length = chart_count(rows), start = 0;
  ZxValue selected_id = chart_get(r, selected, "id");
  ZxValue picked_id = zx_utf8(r, "");
  double distance = radius * radius, picked = -1;
  for (size_t i = 0; i < length; i++) {
    if (chart_equal(chart_get(r, chart_at(rows, i), "id"), selected_id)) {
      start = (i + 1) % length;
    }
  }
  for (size_t offset = 0; offset < length; offset++) {
    ZxValue row = chart_at(rows, (start + offset) % length);
    ZxValue points = chart_get(r, row, "points"), id = chart_get(r, row, "id");
    double previous_x = 0, previous_y = 0;
    for (size_t i = 0; i < chart_count(points); i++) {
      ZxValue point = chart_at(points, i);
      double px = chart_series_x(r, point, width),
             py = chart_series_y(r, row, point, height);
      double point_distance = segment_distance(x, y, px, py, px, py);
      if (point_distance <= distance) {
        distance = point_distance;
        picked_id = id;
        picked = i;
      }
      if (i) {
        double near = segment_distance(x, y, previous_x, previous_y, px, py);
        if (near < distance) {
          double previous =
              segment_distance(x, y, previous_x, previous_y, previous_x, previous_y);
          distance = near;
          picked_id = id;
          picked = previous < point_distance ? i - 1 : i;
        }
      }
      previous_x = px;
      previous_y = py;
    }
  }
  return chart_selection(r, picked_id, picked);
}

ptrdiff_t chart_series_selection(ZxRuntime *r, ZxValue rows, ZxValue selection) {
  ZxValue id = chart_get(r, selection, "id");
  double index = chart_number(r, selection, "index");
  for (size_t i = 0; i < chart_count(rows); i++) {
    ZxValue row = chart_at(rows, i);
    if (chart_equal(chart_get(r, row, "id"), id) && index >= 0 &&
        index < (double)chart_count(chart_get(r, row, "points"))) {
      return (ptrdiff_t)i;
    }
  }
  return -1;
}

ZxValue chart_series_key(ZxRuntime *r, ZxValue rows, ZxValue selection, ZxValue key) {
  ptrdiff_t at = chart_series_selection(r, rows, selection);
  size_t length = chart_count(rows);
  double index = at < 0 ? 0 : chart_number(r, selection, "index");
  if (at < 0) {
    for (size_t i = 0; i < length; i++) {
      if (chart_count(chart_get(r, chart_at(rows, i), "points"))) {
        at = (ptrdiff_t)i;
        break;
      }
    }
  }
  if (at < 0) {
    return chart_selection(r, zx_utf8(r, ""), -1);
  }
  int down = chart_is(key, "ArrowDown");
  if (down || chart_is(key, "ArrowUp")) {
    for (size_t i = 1; i <= length; i++) {
      size_t next = ((size_t)at + (down ? i : length - i)) % length;
      if (chart_count(chart_get(r, chart_at(rows, next), "points"))) {
        at = (ptrdiff_t)next;
        break;
      }
    }
  } else if (chart_is(key, "ArrowLeft")) {
    index--;
  } else if (chart_is(key, "ArrowRight") &&
             chart_equal(chart_get(r, selection, "id"),
                         chart_get(r, chart_at(rows, at), "id"))) {
    index++;
  } else if (chart_is(key, "Home")) {
    index = 0;
  } else if (chart_is(key, "End")) {
    index = (double)chart_count(chart_get(r, chart_at(rows, at), "points")) - 1;
  }
  ZxValue row = chart_at(rows, at);
  double last = (double)chart_count(chart_get(r, row, "points")) - 1;
  return chart_selection(r, chart_get(r, row, "id"), fmax(0, fmin(last, index)));
}

static ZxValue native_x(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)self;
  double width = zx_check_number(args, count, 1, "charts.seriesX");
  return zx_number(chart_series_x(r, args[0], width));
}

static ZxValue native_y(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)self;
  double height = zx_check_number(args, count, 2, "charts.seriesY");
  return zx_number(chart_series_y(r, args[0], args[1], height));
}

static ZxValue native_strokes(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  (void)self;
  double width = zx_check_number(args, count, 1, "charts.seriesStrokes");
  double height = zx_check_number(args, count, 2, "charts.seriesStrokes");
  return chart_series_strokes(r, args[0], width, height);
}

static ZxValue native_distance(ZxRuntime *r, ZxValue self, const ZxValue *args,
                               size_t count) {
  (void)r;
  (void)self;
  const char *name = "charts.segmentDistance";
  return zx_number(segment_distance(
      zx_check_number(args, count, 0, name), zx_check_number(args, count, 1, name),
      zx_check_number(args, count, 2, name), zx_check_number(args, count, 3, name),
      zx_check_number(args, count, 4, name), zx_check_number(args, count, 5, name)));
}

static ZxValue native_nearest(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  (void)self;
  const char *name = "charts.nearestSeries";
  double x = zx_check_number(args, count, 2, name);
  return chart_nearest_series(
      r, args[0], args[1], x, zx_check_number(args, count, 3, name),
      zx_check_number(args, count, 4, name), zx_check_number(args, count, 5, name),
      zx_check_number(args, count, 6, name));
}

static ZxValue native_selection(ZxRuntime *r, ZxValue self, const ZxValue *args,
                                size_t count) {
  (void)self;
  if (count < 2) {
    zx_error("charts.seriesSelection needs two arguments");
  }
  return zx_number(chart_series_selection(r, args[0], args[1]));
}

static ZxValue native_key(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count) {
  (void)self;
  if (count < 3) {
    zx_error("charts.seriesKey needs three arguments");
  }
  return chart_series_key(r, args[0], args[1], args[2]);
}

void zx_charts_series_register(ZxRuntime *runtime) {
  zx_register_native(runtime, "charts.seriesX", native_x);
  zx_register_native(runtime, "charts.seriesY", native_y);
  zx_register_native(runtime, "charts.seriesStrokes", native_strokes);
  zx_register_native(runtime, "charts.segmentDistance", native_distance);
  zx_register_native(runtime, "charts.nearestSeries", native_nearest);
  zx_register_native(runtime, "charts.seriesSelection", native_selection);
  zx_register_native(runtime, "charts.seriesKey", native_key);
}
