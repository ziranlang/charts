#include "chart.h"

#include <math.h>
#include <stdlib.h>

double chart_series_x(zx_value point, double width) {
  return u_trunc(chart_max(0, chart_min(1, chart_number(point, "x"))) * width);
}

double chart_series_y(zx_value series, zx_value point, double height) {
  double minimum = chart_number(series, "minimum");
  double maximum = chart_number(series, "maximum");
  double range = maximum > minimum ? maximum - minimum : 1;
  double value = chart_max(0, chart_min(range, chart_number(point, "value") - minimum));
  return height - u_trunc(height * value / range);
}

typedef struct {
  zx_value color;
  double width;
  ChartText path;
} SeriesGroup;

zx_value chart_series_strokes(zx_value rows, double width, double height) {
  size_t capacity = chart_count(rows), group_count = 0;
  SeriesGroup *groups = chart_allocate(capacity, sizeof(*groups));
  for (size_t i = 0; i < capacity; i++) {
    zx_value row = chart_at(rows, i), points = chart_get(row, "points");
    size_t length = chart_count(points);
    if (!length) {
      continue;
    }
    zx_value color = chart_get(row, "color");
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
      zx_value point = chart_at(points, j);
      chart_append(path, j ? " L" : " M");
      chart_append_point(path, chart_series_x(point, width), " ",
                         chart_series_y(row, point, height));
    }
    if (length == 1) {
      zx_value point = chart_at(points, 0);
      chart_append(path, " L");
      chart_append_point(path, chart_series_x(point, width), " ",
                         chart_series_y(row, point, height));
    }
  }
  zx_value *strokes = chart_allocate(group_count, sizeof(*strokes));
  for (size_t i = 0; i < group_count; i++) {
    ChartProperty properties[] = {{"color", groups[i].color},
                                  {"path", chart_finish(&groups[i].path)},
                                  {"width", zxv_number(groups[i].width)}};
    strokes[i] = chart_object(properties, 3);
  }
  zx_value result = u_array(strokes, group_count);
  free(strokes);
  free(groups);
  return result;
}

double chart_segment_distance(double x, double y, double x1, double y1, double x2,
                              double y2) {
  double dx = x2 - x1, dy = y2 - y1, length = dx * dx + dy * dy;
  double amount =
      length > 0 ? chart_max(0, chart_min(1, ((x - x1) * dx + (y - y1) * dy) / length))
                 : 0;
  double near_x = x1 + amount * dx, near_y = y1 + amount * dy;
  return (x - near_x) * (x - near_x) + (y - near_y) * (y - near_y);
}

zx_value chart_selection(zx_value id, double index) {
  ChartProperty properties[] = {{"id", id}, {"index", zxv_number(index)}};
  return chart_object(properties, 2);
}

zx_value chart_nearest_series(zx_value rows, zx_value selected, double x, double y,
                              double width, double height, double radius) {
  size_t length = chart_count(rows), start = 0;
  zx_value selected_id = chart_get(selected, "id");
  zx_value picked_id = zxv_string("");
  double distance = radius * radius, picked = -1;
  for (size_t i = 0; i < length; i++) {
    if (chart_equal(chart_get(chart_at(rows, i), "id"), selected_id)) {
      start = (i + 1) % length;
    }
  }
  for (size_t offset = 0; offset < length; offset++) {
    zx_value row = chart_at(rows, (start + offset) % length);
    zx_value points = chart_get(row, "points"), id = chart_get(row, "id");
    double previous_x = 0, previous_y = 0;
    for (size_t i = 0; i < chart_count(points); i++) {
      zx_value point = chart_at(points, i);
      double px = chart_series_x(point, width), py = chart_series_y(row, point, height);
      double point_distance = chart_segment_distance(x, y, px, py, px, py);
      if (point_distance <= distance) {
        distance = point_distance;
        picked_id = id;
        picked = i;
      }
      if (i) {
        double near = chart_segment_distance(x, y, previous_x, previous_y, px, py);
        if (near < distance) {
          double previous = chart_segment_distance(x, y, previous_x, previous_y,
                                                   previous_x, previous_y);
          distance = near;
          picked_id = id;
          picked = previous < point_distance ? i - 1 : i;
        }
      }
      previous_x = px;
      previous_y = py;
    }
  }
  return chart_selection(picked_id, picked);
}

double chart_series_selection(zx_value rows, zx_value selection) {
  zx_value id = chart_get(selection, "id");
  double index = chart_number(selection, "index");
  for (size_t i = 0; i < chart_count(rows); i++) {
    zx_value row = chart_at(rows, i);
    if (chart_equal(chart_get(row, "id"), id) && index >= 0 &&
        index < (double)chart_count(chart_get(row, "points"))) {
      return (ptrdiff_t)i;
    }
  }
  return -1;
}

zx_value chart_series_key(zx_value rows, zx_value selection, zx_value key) {
  ptrdiff_t at = chart_series_selection(rows, selection);
  size_t length = chart_count(rows);
  double index = at < 0 ? 0 : chart_number(selection, "index");
  if (at < 0) {
    for (size_t i = 0; i < length; i++) {
      if (chart_count(chart_get(chart_at(rows, i), "points"))) {
        at = (ptrdiff_t)i;
        break;
      }
    }
  }
  if (at < 0) {
    return chart_selection(zxv_string(""), -1);
  }
  int down = chart_is(key, "ArrowDown");
  if (down || chart_is(key, "ArrowUp")) {
    for (size_t i = 1; i <= length; i++) {
      size_t next = ((size_t)at + (down ? i : length - i)) % length;
      if (chart_count(chart_get(chart_at(rows, next), "points"))) {
        at = (ptrdiff_t)next;
        break;
      }
    }
  } else if (chart_is(key, "ArrowLeft")) {
    index--;
  } else if (chart_is(key, "ArrowRight") &&
             chart_equal(chart_get(selection, "id"),
                         chart_get(chart_at(rows, at), "id"))) {
    index++;
  } else if (chart_is(key, "Home")) {
    index = 0;
  } else if (chart_is(key, "End")) {
    index = (double)chart_count(chart_get(chart_at(rows, at), "points")) - 1;
  }
  zx_value row = chart_at(rows, at);
  double last = (double)chart_count(chart_get(row, "points")) - 1;
  return chart_selection(chart_get(row, "id"), chart_max(0, chart_min(last, index)));
}
