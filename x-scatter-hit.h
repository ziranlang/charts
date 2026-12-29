#ifndef ZIRAN_CHARTS_X_SCATTER_HIT_H
#define ZIRAN_CHARTS_X_SCATTER_HIT_H

#include "chart.h"
#include <math.h>

/* Store projected coordinates in ZX values so callbacks retain only the
 * visible points, independently of the lifetime of the layout frame. */
static zx_value scatter_hits(double width, double height, size_t count) {
  /* Aim for a few marks per cell. Keep tiny plots and small datasets in
   * one cell, and bound the number of cells even on very large surfaces. */
  double step = fmax(16, fmax(width, height) / 64);
  if (count < 64) {
    step = fmax(width, height);
  }
  step = fmax(1, step);
  size_t cols = (size_t)ceil(width / step), rows = (size_t)ceil(height / step);
  zx_value cells = zxv_array();
  for (size_t i = 0; i < cols * rows; i++) {
    u_push(cells, zxv_undefined());
  }
  return zxv_list(cells, zxv_number(step), zxv_number(cols), zxv_number(rows),
                  zxv_number(0));
}

static int scatter_cell(double coordinate, double step, int count) {
  return (int)fmin(count - 1, fmax(0, floor(coordinate / step)));
}

static void scatter_add(zx_value hits, double x, double y, double radius, zx_value id,
                        size_t row, size_t series) {
  const double step = u_at_number(hits, 1);
  const int cols = u_int(hits, 2), rows = u_int(hits, 3);
  int index = scatter_cell(x, step, cols) + cols * scatter_cell(y, step, rows);
  zx_value cells = u_at(hits, 0), points = u_at(cells, index);
  if (u_is_undefined(points)) {
    points = zxv_array();
    zxv_set(cells, zxv_number(index), points);
  }
  if (radius > u_at_number(hits, 4)) {
    zxv_set(hits, zxv_number(4), zxv_number(radius));
  }
  u_push(points, zxv_list(zxv_number(x), zxv_number(y), zxv_number(radius), id,
                          zxv_number(row), zxv_number(series)));
}

typedef struct ScatterPick {
  zx_value point;
  double center, edge;
} ScatterPick;

static int scatter_before(zx_value point, zx_value other) {
  double series = u_at_number(point, 5), previous = u_at_number(other, 5);
  return series == previous ? u_at_number(point, 4) < u_at_number(other, 4)
                            : series < previous;
}

static void scatter_candidates(ScatterPick *best, zx_value points, double x, double y,
                               double limit, int item) {
  const size_t n = u_length(points);
  for (size_t i = 0; i < n; i++) {
    zx_value point = u_at(points, i);
    double dx = u_at_number(point, 0) - x, dy = u_at_number(point, 1) - y;
    double squared = dx * dx + dy * dy;
    if (squared > limit * limit) {
      continue;
    }
    double center = sqrt(squared), edge = center - u_at_number(point, 2);
    if (item && edge > 0) {
      continue;
    }
    /* A containing bubble wins by nearest center. Otherwise compare
     * distances to the edges, so a larger bubble can be closer. */
    int closer =
        edge <= 0 ? (best->edge > 0 || center < best->center) : edge < best->edge;
    int tied =
        edge <= 0 ? best->edge <= 0 && center == best->center : edge == best->edge;
    if (closer || (tied && scatter_before(point, best->point))) {
      best->point = point;
      best->edge = edge;
      best->center = center;
    }
  }
}

static zx_value scatter_nearest(zx_value hits, double x, double y, zx_value radius) {
  ScatterPick best = {zxv_undefined(), CHART_INFINITY, CHART_INFINITY};
  double limit = zxv_is_number(radius) ? fabs(zxv_as_number(radius)) : CHART_INFINITY;
  const double step = u_at_number(hits, 1), largest = u_at_number(hits, 4);
  const int cols = u_int(hits, 2), rows = u_int(hits, 3), item = u_is(radius, "item");
  const int cx = scatter_cell(x, step, cols), cy = scatter_cell(y, step, rows);
  zx_value cells = u_at(hits, 0);
  /* Expand around the pointer until the remaining cells cannot improve
   * the result. A large bubble may win even from a more distant cell. */
  const double reach = fmin(limit, item ? largest : CHART_INFINITY);
  for (int ring = 0; ring < cols || ring < rows; ring++) {
    const int left = cx - ring, right = cx + ring, top = cy - ring, bottom = cy + ring;
    for (int j = top < 0 ? 0 : top; j <= bottom && j < rows; j++) {
      for (int i = left < 0 ? 0 : left; i <= right && i < cols; i++) {
        if (j != top && j != bottom && i != left && i != right) {
          continue;
        }
        scatter_candidates(&best, u_at(cells, i + j * cols), x, y, limit, item);
      }
    }
    const double remaining =
        fmin(reach, best.edge <= 0 ? best.center : best.edge + largest);
    if ((left <= 0 || x - left * step > remaining) &&
        (right >= cols - 1 || (right + 1) * step - x > remaining) &&
        (top <= 0 || y - top * step > remaining) &&
        (bottom >= rows - 1 || (bottom + 1) * step - y > remaining)) {
      break;
    }
  }
  return best.point;
}
#endif
