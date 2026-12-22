#include "chart.h"

#include <math.h>
#include <stdlib.h>

static size_t slot_count(double slots) {
  if (!u_is_finite(slots) || slots >= (double)CHART_SIZE_LIMIT) {
    chart_error("invalid chart slot count");
  }
  return (size_t)ceil(chart_max(0, slots));
}

static zx_value rectangle(double x, double y, double width, double height) {
  ChartProperty properties[] = {{"x", zxv_number(x)},
                                {"y", zxv_number(y)},
                                {"width", zxv_number(width)},
                                {"height", zxv_number(height)}};
  return chart_object(properties, 4);
}

double chart_y(double value, double minimum, double maximum, double height) {
  double range = maximum > minimum ? maximum - minimum : 1;
  return height * (1 - chart_max(0, chart_min(1, (value - minimum) / range)));
}

double chart_nearest_mark(zx_value geometry, double x, double y, int bars) {
  zx_value marks = chart_get(geometry, "marks");
  double nearest = -1, distance = 0;
  for (size_t i = 0; i < chart_count(marks); i++) {
    zx_value mark = chart_at(marks, i);
    double center = bars ? chart_number(mark, "x") + chart_number(mark, "width") / 2
                         : chart_number(mark, "cx");
    double dx = center - x, dy = bars ? 0 : chart_number(mark, "cy") - y;
    double next = 4 * dx * dx + dy * dy;
    if (nearest < 0 || next < distance) {
      nearest = chart_number(mark, "index");
      distance = next;
    }
  }
  return nearest;
}

zx_value chart_geometry(zx_value points, zx_value bands, double slots, zx_value mode,
                        double minimum, double maximum, double width, double height) {
  double count = chart_max(1, slots), cell = width / count;
  size_t cells = slot_count(count), band_count = chart_count(bands);
  size_t *counts = chart_allocate(cells, sizeof(*counts));
  size_t *placed = chart_allocate(cells, sizeof(*placed));
  zx_value *marks = chart_allocate(chart_count(points), sizeof(*marks));
  zx_value *ranges = chart_allocate(band_count, 2 * sizeof(*ranges));
  zx_value *separators = chart_allocate(band_count, sizeof(*separators));
  size_t mark_count = 0, range_count = 0, separator_count = 0;
  ChartText line = {zxv_undefined(), 0};
  int bars = chart_is(mode, "bars"), spread = chart_is(mode, "spread");
  int lines = chart_is(mode, "line");

  for (size_t i = 0; i < chart_count(points); i++) {
    size_t slot = chart_slot(chart_number(chart_at(points, i), "slot"), cells);
    if (slot < cells) {
      counts[slot]++;
    }
  }
  for (size_t i = 0; i < chart_count(points); i++) {
    zx_value point = chart_at(points, i);
    size_t slot = chart_slot(chart_number(point, "slot"), cells);
    if (slot == cells) {
      continue;
    }
    double cx = cell * (slot + 0.5);
    if (lines) {
      cx = count > 1 ? width * slot / (count - 1) : width / 2;
    } else if (spread) {
      cx = cell * (slot + (placed[slot] + 1.0) / (counts[slot] + 1.0));
    }
    double cy = chart_y(chart_number(point, "value"), minimum, maximum, height);
    double share = cell / counts[slot];
    double x = cell * slot + share * placed[slot] + 1;
    double bar_height = chart_max(2, height - cy);
    zx_value mark =
        rectangle(bars ? x : cx - 4, bars ? height - bar_height : cy - 4,
                  bars ? chart_max(1, share - 2) : 8, bars ? bar_height : 8);
    u_set(mark, "index", zxv_number(i));
    u_set(mark, "cx", zxv_number(cx));
    u_set(mark, "cy", zxv_number(cy));
    marks[mark_count++] = mark;
    placed[slot]++;
    if (line.length) {
      chart_append(&line, " ");
    }
    chart_append_point(&line, cx, ",", cy);
  }
  for (size_t i = 0; i < band_count; i++) {
    zx_value band = chart_at(bands, i);
    double start = chart_max(0, chart_number(band, "from"));
    double end = i + 1 < band_count
                     ? chart_min(count, chart_number(chart_at(bands, i + 1), "from"))
                     : count;
    if (i && start > 0 && start < count) {
      separators[separator_count++] = zxv_number(start * cell);
    }
    int has_low = zxv_truth(chart_get(band, "hasLow"));
    int has_high = zxv_truth(chart_get(band, "hasHigh"));
    if (end <= start || (!has_low && !has_high)) {
      continue;
    }
    double low = chart_y(chart_number(band, "low"), minimum, maximum, height);
    double high = chart_y(chart_number(band, "high"), minimum, maximum, height);
    double range_x = start * cell, range_width = (end - start) * cell;
    if (zxv_truth(chart_get(band, "wraps"))) {
      ranges[range_count++] = rectangle(range_x, 0, range_width, low);
      ranges[range_count++] = rectangle(range_x, high, range_width, height - high);
    } else {
      double top = has_high ? high : 0, bottom = has_low ? low : height;
      if (bottom > top) {
        ranges[range_count++] = rectangle(range_x, top, range_width, bottom - top);
      }
    }
  }
  ChartProperty properties[] = {{"marks", u_array(marks, mark_count)},
                                {"bands", u_array(ranges, range_count)},
                                {"separators", u_array(separators, separator_count)},
                                {"line", chart_finish(&line)}};
  free(counts);
  free(placed);
  free(marks);
  free(ranges);
  free(separators);
  return chart_object(properties, 4);
}

typedef struct {
  double total, first, last;
  size_t count;
} ChartDay;

zx_value chart_average_line(zx_value points, zx_value geometry, double slots,
                            double minimum, double maximum, double height) {
  size_t count = slot_count(slots);
  ChartDay *days = chart_allocate(count, sizeof(*days));
  zx_value marks = chart_get(geometry, "marks");
  for (size_t i = 0; i < chart_count(marks); i++) {
    zx_value mark = chart_at(marks, i);
    zx_value point =
        chart_at(points, chart_slot(chart_number(mark, "index"), chart_count(points)));
    size_t slot = chart_slot(chart_number(point, "slot"), count);
    if (slot == count) {
      continue;
    }
    ChartDay *day = &days[slot];
    double x = chart_number(mark, "cx");
    if (!day->count) {
      day->first = x;
    }
    day->last = x;
    day->total += chart_number(point, "value");
    day->count++;
  }
  // A daily mean spans the first and last samples, then links to the next occupied day.
  ChartText line = {zxv_undefined(), 0};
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
  return chart_finish(&line);
}

// Retraced edges join closed rectangles into one SVG fill.
static void append_rectangle(ChartText *text, zx_value rectangle) {
  double x = chart_number(rectangle, "x"), y = chart_number(rectangle, "y");
  double width = chart_number(rectangle, "width"),
         height = chart_number(rectangle, "height");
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

zx_value chart_rectangle_points(zx_value rectangles) {
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < chart_count(rectangles); i++) {
    append_rectangle(&text, chart_at(rectangles, i));
  }
  return chart_finish(&text);
}

zx_value chart_bar_points(zx_value geometry, zx_value points, int good) {
  ChartText text = {zxv_undefined(), 0};
  zx_value marks = chart_get(geometry, "marks");
  for (size_t i = 0; i < chart_count(marks); i++) {
    zx_value mark = chart_at(marks, i);
    size_t index = chart_slot(chart_number(mark, "index"), chart_count(points));
    if ((chart_number(chart_at(points, index), "good") != 0) == good) {
      append_rectangle(&text, mark);
    }
  }
  return chart_finish(&text);
}

zx_value chart_grid_points(zx_value separators, double height) {
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < chart_count(separators); i++) {
    double x = u_value_number(chart_at(separators, i));
    if (text.length) {
      chart_append(&text, " ");
    }
    chart_append_point(&text, x, ",", height);
    chart_append(&text, " ");
    chart_append_point(&text, x, ",", 0);
    chart_append(&text, " ");
    chart_append_point(&text, x, ",", height);
  }
  return chart_finish(&text);
}

double chart_pick_mark(zx_value geometry, double x, double y, zx_value bars) {
  return chart_nearest_mark(geometry, x, y, zxv_truth(bars));
}

zx_value chart_colored_bars(zx_value geometry, zx_value points, zx_value good) {
  return chart_bar_points(geometry, points, zxv_truth(good));
}
