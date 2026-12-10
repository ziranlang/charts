#include "chart.h"

#include <math.h>
#include <stdlib.h>

static size_t slot_count(double slots) {
  if (!isfinite(slots) || slots >= (double)SIZE_MAX) {
    zx_error("invalid chart slot count");
  }
  return (size_t)ceil(fmax(0, slots));
}

static ZxValue rectangle(ZxRuntime *r, double x, double y, double width,
                         double height) {
  ZxUiProperty properties[] = {{"x", zx_number(x)},
                               {"y", zx_number(y)},
                               {"width", zx_number(width)},
                               {"height", zx_number(height)}};
  return chart_object(r, properties, 4);
}

double chart_y(double value, double minimum, double maximum, double height) {
  double range = maximum > minimum ? maximum - minimum : 1;
  return height * (1 - fmax(0, fmin(1, (value - minimum) / range)));
}

double chart_nearest_mark(ZxRuntime *r, ZxValue geometry, double x, double y,
                          int bars) {
  ZxValue marks = chart_get(r, geometry, "marks");
  double nearest = -1, distance = 0;
  for (size_t i = 0; i < chart_count(marks); i++) {
    ZxValue mark = chart_at(marks, i);
    double center =
        bars ? chart_number(r, mark, "x") + chart_number(r, mark, "width") / 2
             : chart_number(r, mark, "cx");
    double dx = center - x, dy = bars ? 0 : chart_number(r, mark, "cy") - y;
    double next = 4 * dx * dx + dy * dy;
    if (nearest < 0 || next < distance) {
      nearest = chart_number(r, mark, "index");
      distance = next;
    }
  }
  return nearest;
}

ZxValue chart_geometry(ZxRuntime *r, ZxValue points, ZxValue bands, double slots,
                       ZxValue mode, double minimum, double maximum, double width,
                       double height) {
  double count = fmax(1, slots), cell = width / count;
  size_t cells = slot_count(count), band_count = chart_count(bands);
  size_t *counts = chart_allocate(cells, sizeof(*counts));
  size_t *placed = chart_allocate(cells, sizeof(*placed));
  ZxValue *marks = chart_allocate(chart_count(points), sizeof(*marks));
  ZxValue *ranges = chart_allocate(band_count, 2 * sizeof(*ranges));
  ZxValue *separators = chart_allocate(band_count, sizeof(*separators));
  size_t mark_count = 0, range_count = 0, separator_count = 0;
  ChartText line = {0};
  int bars = chart_is(mode, "bars"), spread = chart_is(mode, "spread");
  int lines = chart_is(mode, "line");

  for (size_t i = 0; i < chart_count(points); i++) {
    size_t slot = chart_slot(chart_number(r, chart_at(points, i), "slot"), cells);
    if (slot < cells) {
      counts[slot]++;
    }
  }
  for (size_t i = 0; i < chart_count(points); i++) {
    ZxValue point = chart_at(points, i);
    size_t slot = chart_slot(chart_number(r, point, "slot"), cells);
    if (slot == cells) {
      continue;
    }
    double cx = cell * (slot + 0.5);
    if (lines) {
      cx = width * slot / fmax(1, count - 1);
    } else if (spread) {
      cx = cell * (slot + (placed[slot] + 1.0) / (counts[slot] + 1.0));
    }
    double cy = chart_y(chart_number(r, point, "value"), minimum, maximum, height);
    double share = cell / counts[slot];
    double x = cell * slot + share * placed[slot] + 1;
    double bar_height = fmax(2, height - cy);
    ZxValue mark = rectangle(r, bars ? x : cx - 4, bars ? height - bar_height : cy - 4,
                             bars ? fmax(1, share - 2) : 8, bars ? bar_height : 8);
    zx_set(r, mark, zx_utf8(r, "index"), zx_number(i));
    zx_set(r, mark, zx_utf8(r, "cx"), zx_number(cx));
    zx_set(r, mark, zx_utf8(r, "cy"), zx_number(cy));
    marks[mark_count++] = mark;
    placed[slot]++;
    if (line.length) {
      chart_append(&line, " ");
    }
    chart_append_point(&line, cx, ",", cy);
  }
  for (size_t i = 0; i < band_count; i++) {
    ZxValue band = chart_at(bands, i);
    double start = fmax(0, chart_number(r, band, "from"));
    double end = i + 1 < band_count
                     ? fmin(count, chart_number(r, chart_at(bands, i + 1), "from"))
                     : count;
    if (i && start > 0 && start < count) {
      separators[separator_count++] = zx_number(start * cell);
    }
    int has_low = zx_truth(chart_get(r, band, "hasLow"));
    int has_high = zx_truth(chart_get(r, band, "hasHigh"));
    if (end <= start || (!has_low && !has_high)) {
      continue;
    }
    double low = chart_y(chart_number(r, band, "low"), minimum, maximum, height);
    double high = chart_y(chart_number(r, band, "high"), minimum, maximum, height);
    double range_x = start * cell, range_width = (end - start) * cell;
    if (zx_truth(chart_get(r, band, "wraps"))) {
      ranges[range_count++] = rectangle(r, range_x, 0, range_width, low);
      ranges[range_count++] = rectangle(r, range_x, high, range_width, height - high);
    } else {
      double top = has_high ? high : 0, bottom = has_low ? low : height;
      if (bottom > top) {
        ranges[range_count++] = rectangle(r, range_x, top, range_width, bottom - top);
      }
    }
  }
  ZxUiProperty properties[] = {{"marks", zx_array(r, marks, mark_count)},
                               {"bands", zx_array(r, ranges, range_count)},
                               {"separators", zx_array(r, separators, separator_count)},
                               {"line", chart_finish(r, &line)}};
  free(counts);
  free(placed);
  free(marks);
  free(ranges);
  free(separators);
  return chart_object(r, properties, 4);
}

typedef struct {
  double total, first, last;
  size_t count;
} ChartDay;

ZxValue chart_average_line(ZxRuntime *r, ZxValue points, ZxValue geometry, double slots,
                           double minimum, double maximum, double height) {
  size_t count = slot_count(slots);
  ChartDay *days = chart_allocate(count, sizeof(*days));
  ZxValue marks = chart_get(r, geometry, "marks");
  for (size_t i = 0; i < chart_count(marks); i++) {
    ZxValue mark = chart_at(marks, i);
    ZxValue point = chart_at(
        points, chart_slot(chart_number(r, mark, "index"), chart_count(points)));
    size_t slot = chart_slot(chart_number(r, point, "slot"), count);
    if (slot == count) {
      continue;
    }
    ChartDay *day = &days[slot];
    double x = chart_number(r, mark, "cx");
    if (!day->count) {
      day->first = x;
    }
    day->last = x;
    day->total += chart_number(r, point, "value");
    day->count++;
  }
  // A daily mean spans the first and last samples, then links to the next occupied day.
  ChartText line = {0};
  for (size_t i = 0; i < count; i++) {
    ChartDay *day = &days[i];
    if (!day->count) {
      continue;
    }
    double y = chart_y(floor(day->total / day->count), minimum, maximum, height);
    if (line.length) {
      chart_append(&line, " ");
    }
    chart_append_point(&line, day->first, ",", y);
    chart_append(&line, " ");
    chart_append_point(&line, day->last, ",", y);
  }
  free(days);
  return chart_finish(r, &line);
}

// Retraced edges join closed rectangles into one SVG fill.
static void append_rectangle(ZxRuntime *r, ChartText *text, ZxValue rectangle) {
  double x = chart_number(r, rectangle, "x"), y = chart_number(r, rectangle, "y");
  double width = chart_number(r, rectangle, "width"),
         height = chart_number(r, rectangle, "height");
  if (width <= 0 || height <= 0) {
    return;
  }
  chart_append(text, text->length ? " 0,0 " : "0,0 ");
  chart_append_point(text, x, ",", y);
  chart_append(text, " ");
  chart_append_point(text, x + width, ",", y);
  chart_append(text, " ");
  chart_append_point(text, x + width, ",", y + height);
  chart_append(text, " ");
  chart_append_point(text, x, ",", y + height);
  chart_append(text, " ");
  chart_append_point(text, x, ",", y);
  chart_append(text, " 0,0");
}

ZxValue chart_rectangle_points(ZxRuntime *r, ZxValue rectangles) {
  ChartText text = {0};
  for (size_t i = 0; i < chart_count(rectangles); i++) {
    append_rectangle(r, &text, chart_at(rectangles, i));
  }
  return chart_finish(r, &text);
}

ZxValue chart_bar_points(ZxRuntime *r, ZxValue geometry, ZxValue points, int good) {
  ChartText text = {0};
  ZxValue marks = chart_get(r, geometry, "marks");
  for (size_t i = 0; i < chart_count(marks); i++) {
    ZxValue mark = chart_at(marks, i);
    size_t index = chart_slot(chart_number(r, mark, "index"), chart_count(points));
    if ((chart_number(r, chart_at(points, index), "good") != 0) == good) {
      append_rectangle(r, &text, mark);
    }
  }
  return chart_finish(r, &text);
}

ZxValue chart_grid_points(ZxRuntime *r, ZxValue separators, double height) {
  ChartText text = {0};
  for (size_t i = 0; i < chart_count(separators); i++) {
    double x = chart_at(separators, i).number;
    if (text.length) {
      chart_append(&text, " ");
    }
    chart_append_point(&text, x, ",", height);
    chart_append(&text, " ");
    chart_append_point(&text, x, ",", 0);
    chart_append(&text, " ");
    chart_append_point(&text, x, ",", height);
  }
  return chart_finish(r, &text);
}

static ZxValue native_y(ZxRuntime *r, ZxValue self, const ZxValue *args, size_t count) {
  (void)r;
  (void)self;
  const char *name = "charts.chartY";
  return zx_number(chart_y(
      zx_check_number(args, count, 0, name), zx_check_number(args, count, 1, name),
      zx_check_number(args, count, 2, name), zx_check_number(args, count, 3, name)));
}

static ZxValue native_geometry(ZxRuntime *r, ZxValue self, const ZxValue *args,
                               size_t count) {
  (void)self;
  const char *name = "charts.chartGeometry";
  double height = zx_check_number(args, count, 7, name);
  return chart_geometry(r, args[0], args[1], zx_check_number(args, count, 2, name),
                        args[3], zx_check_number(args, count, 4, name),
                        zx_check_number(args, count, 5, name),
                        zx_check_number(args, count, 6, name), height);
}

static ZxValue native_nearest(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  (void)self;
  const char *name = "charts.nearestMark";
  double x = zx_check_number(args, count, 1, name);
  double y = zx_check_number(args, count, 2, name);
  return zx_number(
      chart_nearest_mark(r, args[0], x, y, count > 3 && zx_truth(args[3])));
}

static ZxValue native_average(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  (void)self;
  const char *name = "charts.averageLine";
  double slots = zx_check_number(args, count, 2, name);
  return chart_average_line(
      r, args[0], args[1], slots, zx_check_number(args, count, 3, name),
      zx_check_number(args, count, 4, name), zx_check_number(args, count, 5, name));
}

static ZxValue native_rectangles(ZxRuntime *r, ZxValue self, const ZxValue *args,
                                 size_t count) {
  (void)self;
  return chart_rectangle_points(r, count ? args[0] : zx_void());
}

static ZxValue native_bars(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  (void)self;
  return chart_bar_points(r, count ? args[0] : zx_void(),
                          count > 1 ? args[1] : zx_void(),
                          count > 2 && zx_truth(args[2]));
}

static ZxValue native_grid(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count) {
  (void)self;
  double height = zx_check_number(args, count, 1, "charts.gridPoints");
  return chart_grid_points(r, args[0], height);
}

void zx_charts_geometry_register(ZxRuntime *runtime) {
  zx_register_native(runtime, "charts.chartY", native_y);
  zx_register_native(runtime, "charts.chartGeometry", native_geometry);
  zx_register_native(runtime, "charts.nearestMark", native_nearest);
  zx_register_native(runtime, "charts.averageLine", native_average);
  zx_register_native(runtime, "charts.rectanglePoints", native_rectangles);
  zx_register_native(runtime, "charts.barPoints", native_bars);
  zx_register_native(runtime, "charts.gridPoints", native_grid);
}
