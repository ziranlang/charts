#include "x-stack.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* LineChart of MUI X Charts, its areas and marks, and the charts that compose
 * their plots, which is how the original puts columns and a line together. */

typedef struct XDot {
  double x, y;
} XDot;

/* Where a level axis puts the value of one row. */
static double level_place(XAxis *axis, size_t index) {
  if (index >= chart_count(axis->data)) {
    return 0.0 / 0.0;
  }
  if (axis->band || axis->point) {
    const double at = x_category_row(&axis->scale, axis->data, index);
    return axis->band ? at + axis->scale.bandwidth / 2 : at;
  }
  zx_value value = u_at(axis->data, index);
  if (!zxv_is_number(value)) {
    return 0.0 / 0.0;
  }
  return x_place(axis->scale, zxv_as_number(value));
}

/* Whether the series paints an area under the line, which the original decides
 * by the presence of `area` alone, even when it is false. */
static int with_area(zx_value config) {
  return !u_is_undefined(chart_get(config, "area"));
}

/* Whether the series fills the ground under its line, which only a true
 * `area` gives. */
static int fills_area(zx_value config) {
  return zxv_truth(chart_get(config, "area"));
}

/* The number an area of the series stands on. */
static double area_base(XSeries *series, XFrame *frame, XAxis *values, size_t index) {
  zx_value given = chart_get(series->config, "baseline");
  double at;
  if (zxv_is_number(given)) {
    at = x_place(values->scale, zxv_as_number(given));
  } else if (u_is(given, "max")) {
    at = x_place(values->scale, values->high);
  } else if (u_is(given, "min")) {
    at = x_place(values->scale, values->low);
  } else {
    /* The bottom of its own place in the stack, which is zero without one. */
    double base = series->start[index];
    at = x_place(values->scale, values->logarithmic && base <= 0 ? values->low : base);
  }
  (void)frame;
  return at;
}

/* What the value axes of a chart need for its lines: the top of every place in
 * its stack, and the bottom too when the line paints an area. */
void x_measure_lines(XStacks *stacks, XFrame *frame) {
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    if (!x_is_line(series->config)) {
      continue;
    }
    series->x = x_find_axis(frame, 0, chart_get(series->config, "xAxisId"));
    series->y = x_find_axis(frame, 1, chart_get(series->config, "yAxisId"));
    XAxis *values = &frame->y[series->y], *names = &frame->x[series->x];
    if (values->band || values->point) {
      chart_error("MUI X Charts: lines need a value axis with numbers");
    }
    XSeries domain = x_domain_series(series, values);
    series = &domain;
    /* An area takes its bottom along, except when a name of an end says which
     * end it stands on, which the original leaves out of its domain. */
    const int wide = with_area(series->config) &&
                     !zxv_is_string(chart_get(series->config, "baseline"));
    /* MUI excludes explicit nulls but its implicit trailing rows enter
     * the domain at the stack level, or at zero beyond this group. */
    if (series->length && series->length < stacks->length && !names->logarithmic) {
      x_extend(values, 0, 0);
    }
    for (size_t j = 0; j < series->length; j++) {
      double value;
      if (j < series->count && !x_value(series, j, &value)) {
        continue;
      }
      if ((values->logarithmic && !(series->end[j] > 0)) ||
          (names->logarithmic &&
           (j >= chart_count(names->data) || !(u_at_number(names->data, j) > 0)))) {
        continue;
      }
      const double bottom = series->start[j];
      if (wide && u_is_finite(bottom)) {
        x_extend(values, chart_min(bottom, series->end[j]),
                 fmax(bottom, series->end[j]));
      } else {
        x_extend(values, series->end[j], series->end[j]);
      }
    }
    /* A level axis of numbers takes its ends from its own data. */
    if (!names->band && !names->point && !names->measured_data) {
      names->measured_data = 1;
      const size_t length = chart_count(names->data);
      for (size_t j = 0; j < length; j++) {
        zx_value at = u_at(names->data, j);
        if (zxv_is_number(at)) {
          const double number = zxv_as_number(at);
          x_extend(names, number, number);
        }
      }
    }
  }
}

/* Curves, which d3 draws and the original names one of. */

enum {
  CURVE_MONOTONE_X,
  CURVE_MONOTONE_Y,
  CURVE_LINEAR,
  CURVE_NATURAL,
  CURVE_CATMULL_ROM,
  CURVE_STEP,
  CURVE_STEP_BEFORE,
  CURVE_STEP_AFTER,
  CURVE_BUMP_X,
  CURVE_BUMP_Y
};

static int curve_kind(zx_value config) {
  zx_value curve = chart_get(config, "curve");
  if (u_is(curve, "linear")) {
    return CURVE_LINEAR;
  }
  if (u_is(curve, "monotoneY")) {
    return CURVE_MONOTONE_Y;
  }
  if (u_is(curve, "natural")) {
    return CURVE_NATURAL;
  }
  if (u_is(curve, "catmullRom")) {
    return CURVE_CATMULL_ROM;
  }
  if (u_is(curve, "step")) {
    return CURVE_STEP;
  }
  if (u_is(curve, "stepBefore")) {
    return CURVE_STEP_BEFORE;
  }
  if (u_is(curve, "stepAfter")) {
    return CURVE_STEP_AFTER;
  }
  if (u_is(curve, "bumpX")) {
    return CURVE_BUMP_X;
  }
  if (u_is(curve, "bumpY")) {
    return CURVE_BUMP_Y;
  }
  return CURVE_MONOTONE_X;
}

/* Only interactive plots retain their flattened subpaths for hit testing. */
typedef struct XLinePath {
  ChartText svg;
  zx_value runs, points;
} XLinePath;

typedef struct XPlots {
  zx_value hits;
  zx_value *outlines;
} XPlots;

static void vertex(zx_value points, double x, double y) {
  u_push(points, zxv_number(x));
  u_push(points, zxv_number(y));
}

/* Subdivide until both controls are within a fraction of a pixel of the
 * corresponding positions on a straight segment. */
static void flatten(zx_value points, XDot a, XDot b, XDot c, XDot d, int depth) {
  if (depth >= 12 ||
      (fabs(3 * b.x - 2 * a.x - d.x) <= 0.25 && fabs(3 * b.y - 2 * a.y - d.y) <= 0.25 &&
       fabs(3 * c.x - a.x - 2 * d.x) <= 0.25 &&
       fabs(3 * c.y - a.y - 2 * d.y) <= 0.25)) {
    vertex(points, d.x, d.y);
    return;
  }
  XDot ab = {(a.x + b.x) / 2, (a.y + b.y) / 2}, bc = {(b.x + c.x) / 2, (b.y + c.y) / 2},
       cd = {(c.x + d.x) / 2, (c.y + d.y) / 2};
  XDot left = {(ab.x + bc.x) / 2, (ab.y + bc.y) / 2},
       right = {(bc.x + cd.x) / 2, (bc.y + cd.y) / 2};
  XDot middle = {(left.x + right.x) / 2, (left.y + right.y) / 2};
  flatten(points, a, ab, left, middle, depth + 1);
  flatten(points, middle, right, cd, d, depth + 1);
}

static void bejen(XLinePath *path, double x1, double y1, double x2, double y2, double x,
                  double y) {
  if (!u_is_undefined(path->runs)) {
    size_t n = u_length(path->points);
    XDot a = {u_at_number(path->points, n - 2), u_at_number(path->points, n - 1)};
    flatten(path->points, a, (XDot){x1, y1}, (XDot){x2, y2}, (XDot){x, y}, 0);
  }
  chart_append(&path->svg, "C");
  chart_append_point(&path->svg, x1, ",", y1);
  chart_append(&path->svg, ",");
  chart_append_point(&path->svg, x2, ",", y2);
  chart_append(&path->svg, ",");
  chart_append_point(&path->svg, x, ",", y);
}

static void linjen(XLinePath *path, double x, double y) {
  if (!u_is_undefined(path->runs)) {
    vertex(path->points, x, y);
  }
  chart_append(&path->svg, "L");
  chart_append_point(&path->svg, x, ",", y);
}

static double way_of(double value) {
  return value < 0 ? -1 : 1;
}

/* The slopes of Steffen's monotone interpolation, which d3 draws with. The
 * curves that hold their sides keep them in the two values they are given. */
static double slope3(const XDot *left, const XDot *middle, const XDot *right,
                     int upright) {
  const double ax = upright ? left->y : left->x, ay = upright ? left->x : left->y;
  const double bx = upright ? middle->y : middle->x,
               by = upright ? middle->x : middle->y;
  const double cx = upright ? right->y : right->x, cy = upright ? right->x : right->y;
  const double h0 = bx - ax, h1 = cx - bx;
  const double s0 = h0 ? (by - ay) / h0 : (by - ay) / (h1 < 0 && -0.0),
               s1 = h1 ? (cy - by) / h1 : (cy - by) / (h0 < 0 && -0.0);
  const double p = (s0 * h1 + s1 * h0) / (h0 + h1);
  /* A slope that falls apart draws straight, as the original's does. */
  const double slope =
      (way_of(s0) + way_of(s1)) * fmin(fmin(fabs(s0), fabs(s1)), 0.5 * fabs(p));
  return slope == slope ? slope : 0;
}

/* The slope of one end, counted in the order the original counts it. */
static double slope2(const XDot *from, const XDot *to, double t, int upright) {
  const double h = upright ? to->y - from->y : to->x - from->x;
  const double s = upright ? (3 * (to->x - from->x) / h - t) / 2
                           : (3 * (to->y - from->y) / h - t) / 2;
  return h ? s : t;
}

/* One cubic of the Hermite kind, from a slope at each of its ends. */
static void hermite(XLinePath *path, const XDot *from, const XDot *to, double t0,
                    double t1, int upright) {
  const double dx = (upright ? to->y - from->y : to->x - from->x) / 3;
  if (upright) {
    bejen(path, from->x + dx * t0, from->y + dx, to->x - dx * t1, to->y - dx, to->x,
          to->y);
  } else {
    bejen(path, from->x + dx, from->y + dx * t0, to->x - dx, to->y - dx * t1, to->x,
          to->y);
  }
}

/* d3's curveMonotoneX, and its upright sibling, over one run of points. */
static void monotone(XLinePath *path, const XDot *points, size_t count, int upright) {
  if (count < 2) {
    return;
  }
  if (count == 2) {
    linjen(path, points[1].x, points[1].y);
    return;
  }
  double *t = chart_allocate(count, sizeof *t);
  for (size_t i = 1; i + 1 < count; i++) {
    t[i] = slope3(&points[i - 1], &points[i], &points[i + 1], upright);
  }
  hermite(path, &points[0], &points[1], slope2(&points[0], &points[1], t[1], upright),
          t[1], upright);
  for (size_t i = 2; i + 1 < count; i++) {
    hermite(path, &points[i - 1], &points[i], t[i - 1], t[i], upright);
  }
  hermite(path, &points[count - 2], &points[count - 1], t[count - 2],
          slope2(&points[count - 2], &points[count - 1], t[count - 2], upright),
          upright);
  free(t);
}

/* d3's curveNatural, which a cubic with free ends draws. */
static void natural(XLinePath *path, const XDot *points, size_t count) {
  const size_t n = count - 1;
  const double *sides[2];
  double *xs = chart_allocate(count, sizeof *xs),
         *ys = chart_allocate(count, sizeof *ys);
  for (size_t i = 0; i < count; i++) {
    xs[i] = points[i].x;
    ys[i] = points[i].y;
  }
  sides[0] = xs;
  sides[1] = ys;
  double *first[2], *second[2];
  for (int side = 0; side < 2; side++) {
    const double *v = sides[side];
    double *aa = chart_allocate(n, sizeof *aa), *bb = chart_allocate(n, sizeof *bb),
           *rr = chart_allocate(n, sizeof *rr);
    aa[0] = 0;
    bb[0] = 2;
    rr[0] = v[0] + 2 * v[1];
    for (size_t i = 1; i + 1 < n; i++) {
      aa[i] = 1;
      bb[i] = 4;
      rr[i] = 4 * v[i] + 2 * v[i + 1];
    }
    aa[n - 1] = 2;
    bb[n - 1] = 7;
    rr[n - 1] = 8 * v[n - 1] + v[n];
    for (size_t i = 1; i < n; i++) {
      const double m = aa[i] / bb[i - 1];
      bb[i] -= m;
      rr[i] -= m * rr[i - 1];
    }
    aa[n - 1] = rr[n - 1] / bb[n - 1];
    for (size_t i = n - 1; i-- > 0;) {
      aa[i] = (rr[i] - aa[i + 1]) / bb[i];
    }
    bb[n - 1] = (v[n] + aa[n - 1]) / 2;
    for (size_t i = 0; i + 1 < n; i++) {
      bb[i] = 2 * v[i + 1] - aa[i + 1];
    }
    first[side] = aa;
    second[side] = bb;
    free(rr);
  }
  for (size_t i = 0; i + 1 < count; i++) {
    bejen(path, first[0][i], first[1][i], second[0][i], second[1][i], points[i + 1].x,
          points[i + 1].y);
  }
  free(xs);
  free(ys);
  free(first[0]);
  free(first[1]);
  free(second[0]);
  free(second[1]);
}

static double length_of(const XDot *from, const XDot *to, double alpha) {
  const double along =
      (to->x - from->x) * (to->x - from->x) + (to->y - from->y) * (to->y - from->y);
  return pow(along, alpha / 2);
}

/* d3's curveCatmullRom, whose alpha is one half here. */
static void catmull_rom(XLinePath *path, const XDot *points, size_t count) {
  const double alpha = 0.5;
  for (size_t i = 0; i + 1 < count; i++) {
    const XDot *from = &points[i], *to = &points[i + 1];
    const double l01 = i > 0 ? length_of(&points[i - 1], from, alpha) : 0;
    const double l12 = length_of(from, to, alpha);
    const double l23 = i + 2 < count ? length_of(to, &points[i + 2], alpha) : 0;
    double x1 = from->x, y1 = from->y, x2 = to->x, y2 = to->y;
    if (l01 > 1e-12) {
      const double a = 2 * l01 * l01 + 3 * l01 * l12 + l12 * l12;
      const double whole = 3 * l01 * (l01 + l12);
      x1 = (x1 * a - points[i - 1].x * l12 * l12 + to->x * l01 * l01) / whole;
      y1 = (y1 * a - points[i - 1].y * l12 * l12 + to->y * l01 * l01) / whole;
    }
    if (l23 > 1e-12) {
      const double b = 2 * l23 * l23 + 3 * l23 * l12 + l12 * l12;
      const double whole = 3 * l23 * (l23 + l12);
      x2 = (x2 * b + from->x * l23 * l23 - points[i + 2].x * l12 * l12) / whole;
      y2 = (y2 * b + from->y * l23 * l23 - points[i + 2].y * l12 * l12) / whole;
    }
    bejen(path, x1, y1, x2, y2, to->x, to->y);
  }
}

/* The curves of a step, which stand still between their points. BEFORE draws
 * the step before the point it reaches, AFTER the one after it. The middle one
 * closes over its last point, as the curve of the original ends. */
static void steps(XLinePath *path, const XDot *points, size_t count, double t) {
  for (size_t i = 1; i < count; i++) {
    if (t == 0) {
      linjen(path, points[i - 1].x, points[i].y);
      linjen(path, points[i].x, points[i].y);
      continue;
    }
    const double at = points[i - 1].x * (1 - t) + points[i].x * t;
    linjen(path, at, points[i - 1].y);
    linjen(path, at, points[i].y);
  }
  if (0 < t && t < 1) {
    linjen(path, points[count - 1].x, points[count - 1].y);
  }
}

/* One curve of d3 over a run of points. FIRST says whether it opens the path. */
static void curve(XLinePath *path, const XDot *points, size_t count, int kind,
                  int first) {
  if (!count) {
    return;
  }
  if (first) {
    if (!u_is_undefined(path->runs)) {
      path->points = zxv_array();
      u_push(path->runs, path->points);
      vertex(path->points, points[0].x, points[0].y);
    }
    chart_append(&path->svg, "M");
    chart_append_point(&path->svg, points[0].x, ",", points[0].y);
  } else {
    linjen(path, points[0].x, points[0].y);
  }
  if (count == 1) {
    return;
  }
  switch (kind) {
  case CURVE_LINEAR:
    for (size_t i = 1; i < count; i++) {
      linjen(path, points[i].x, points[i].y);
    }
    return;
  case CURVE_MONOTONE_X:
  case CURVE_MONOTONE_Y:
    monotone(path, points, count, kind == CURVE_MONOTONE_Y);
    return;
  case CURVE_NATURAL:
    natural(path, points, count);
    return;
  case CURVE_CATMULL_ROM:
    catmull_rom(path, points, count);
    return;
  case CURVE_STEP:
    steps(path, points, count, 0.5);
    return;
  case CURVE_STEP_BEFORE:
    steps(path, points, count, first ? 0 : 1);
    return;
  case CURVE_STEP_AFTER:
    steps(path, points, count, first ? 1 : 0);
    return;
  case CURVE_BUMP_Y:
    for (size_t i = 1; i < count; i++) {
      const double middle = (points[i - 1].y + points[i].y) / 2;
      bejen(path, points[i - 1].x, middle, points[i].x, middle, points[i].x,
            points[i].y);
    }
    return;
  case CURVE_BUMP_X:
    for (size_t i = 1; i < count; i++) {
      const double middle = (points[i - 1].x + points[i].x) / 2;
      bejen(path, middle, points[i - 1].y, middle, points[i].y, points[i].x,
            points[i].y);
    }
    return;
  }
}

/* The points of one series: where its values are, and where its area stands. */
typedef struct XRun {
  XDot *points, *bases;
  size_t *rows; /* The row of each point, so a missing one breaks the run. */
  size_t count;
  int missing_base; /* A valid line point may have an invalid area baseline. */
} XRun;

static void run_free(XRun *run) {
  free(run->points);
  free(run->bases);
  free(run->rows);
}

/* The points of one series, at the places their values give, which the clip
 * of the original holds inside the plot without moving them. */
static void points_of(XSeries *series, XFrame *frame, XAxis *names, XAxis *values,
                      int area, XRun *run) {
  const size_t full = series->count;
  run->points = chart_allocate(full ? full : 1, sizeof *run->points);
  run->bases = chart_allocate(full ? full : 1, sizeof *run->bases);
  run->rows = chart_allocate(full ? full : 1, sizeof *run->rows);
  run->count = 0;
  run->missing_base = 0;
  for (size_t i = 0; i < full; i++) {
    double value;
    const double along = level_place(names, i);
    if (!x_value(series, i, &value) || along != along) {
      continue;
    }
    const double top = x_place(values->scale, series->end[i]);
    const double base = area ? area_base(series, frame, values, i) : 0;
    if (!u_is_finite(top)) {
      continue;
    }
    if (!u_is_finite(base)) {
      run->missing_base = 1;
      continue;
    }
    run->points[run->count] = (XDot){along, top};
    run->bases[run->count] = (XDot){along, base};
    run->rows[run->count] = i;
    run->count++;
  }
}

/* Whether a curve of a step stands still between its points, which the
 * original draws a half step past the ends on an axis of categories. */
static int stretches(int kind, XAxis *names, zx_value config) {
  const int step =
      kind == CURVE_STEP || kind == CURVE_STEP_BEFORE || kind == CURVE_STEP_AFTER;
  return step && (names->band || names->point) &&
         !zxv_truth(chart_get(config, "strictStepCurve"));
}

/* Ordinary runs borrow the source points. Only expanded category steps need
 * a new point at either end. */
static XDot *expanded(const XDot *points, size_t count, double step) {
  XDot *wide = chart_allocate(count + 2, sizeof *wide);
  wide[0] = (XDot){points[0].x - step / 2, points[0].y};
  for (size_t i = 0; i < count; i++) {
    wide[i + 1] = points[i];
  }
  wide[count + 1] = (XDot){points[count - 1].x + step / 2, points[count - 1].y};
  return wide;
}

/* One path of the curve of a series over its runs, which a missing value puts
 * apart unless the gaps are bridged. */
static void path_of(XLinePath *path, XAxis *names, XRun *run, int kind, int bridged,
                    int wide) {
  size_t at = 0;
  while (at < run->count) {
    size_t end = at + 1;
    while (end < run->count && (bridged || run->rows[end] == run->rows[end - 1] + 1)) {
      end++;
    }
    XDot *extra = wide ? expanded(run->points + at, end - at, names->scale.step) : NULL;
    curve(path, wide ? extra : run->points + at, end - at + (wide ? 2 : 0), kind, 1);
    free(extra);
    /* A run of one closes over its own point, as the curve of the original
     * ends. */
    if (!wide && end - at == 1) {
      chart_append(&path->svg, "Z");
    }
    at = end;
  }
}

/* Keep the axis data, including missing series rows, after the frame is closed.
 * The path picks the series. Its horizontal scale picks the source row. */
static zx_value path_at(zx_value hits, double x, double y) {
  zx_value self = zxv_undefined();
  for (size_t i = u_length(hits); i && u_is_undefined(self); i--) {
    zx_value hit = u_at(hits, i - 1), runs = u_at(hit, 2);
    int area = zxv_truth(u_at(hit, 5));
    for (size_t j = 0; j < u_length(runs); j++) {
      if (x_path_hit(u_at(runs, j), x, y, area, area ? 0 : 1)) {
        self = hit;
        break;
      }
    }
  }
  return self;
}

/* Mark centers are stored in paint order, with their original rows. A mark
 * takes precedence over its stroke, which in turn covers the filled area. */
static zx_value mark_at(zx_value sets, double x, double y) {
  for (size_t i = u_length(sets); i; i--) {
    zx_value set = u_at(sets, i - 1), points = u_at(set, 1), outline = u_at(set, 2);
    size_t end = u_length(points) / 3;
    /* The largest fixed symbol with its stroke fits within nine pixels.
     * Skip the suffix outside that window, retaining reverse paint order. */
    int order = u_int(set, 3);
    if (order) {
      size_t lo = 0;
      while (lo < end) {
        size_t mid = lo + (end - lo) / 2;
        if (order * (u_at_number(points, 3 * mid) - x) > 9) {
          end = mid;
        } else {
          lo = mid + 1;
        }
      }
    }
    for (size_t j = end; j; j--) {
      size_t offset = (j - 1) * 3;
      double dx = x - u_at_number(points, offset);
      if (order * dx > 9) {
        break;
      }
      if (fabs(dx) > 9) {
        continue;
      }
      double dy = y - u_at_number(points, offset + 1);
      if (x_missing(outline) ? dx * dx + dy * dy <= 36
                             : x_path_hit(outline, dx, dy, 1, 1)) {
        return zxv_record("type", zxv_string("line"), "seriesId", u_at(set, 0),
                          "dataIndex", u_at(points, offset + 2));
      }
    }
  }
  return zxv_undefined();
}

static zx_value line_pick(zx_value sets, zx_value args) {
  double x = u_at_number(args, 0), y = u_at_number(args, 1);
  zx_value item = mark_at(u_at(sets, 0), x, y);
  if (!x_missing(item)) {
    return item;
  }
  zx_value hit = path_at(u_at(sets, 1), x, y);
  return x_missing(hit) ? zxv_null() : zxv_record("seriesId", u_at(hit, 1));
}

static zx_value line_hover(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), box = chart_bounds(u_at(self, 1));
  double x = u_num(event, "clientX") - x_number(box, "x", 0),
         y = u_num(event, "clientY") - x_number(box, "y", 0);
  zx_value item = mark_at(u_at(self, 2), x, y);
  if (x_missing(item) && x >= u_at_number(self, 4) && x <= u_at_number(self, 5) &&
      y >= u_at_number(self, 6) && y <= u_at_number(self, 7)) {
    zx_value hit = path_at(u_at(self, 3), x, y);
    item = x_missing(hit)
               ? zxv_null()
               : zxv_record("type", zxv_string("line"), "seriesId", u_at(hit, 1));
  }
  return x_hover_change(u_at(self, 0), x_or(item, zxv_null()));
}

static zx_value line_leave(zx_value props, zx_value args) {
  (void)args;
  return x_hover_change(props, zxv_null());
}

static zx_value click_path(zx_value state, zx_value args) {
  zx_value event = u_at(args, 0), box = chart_bounds(u_at(state, 1));
  const double x = u_num(event, "clientX") - x_number(box, "x", 0);
  const double y = u_num(event, "clientY") - x_number(box, "y", 0);
  zx_value self = path_at(u_at(state, 0), x, y);
  if (u_is_undefined(self) || !u_is_function(u_at(self, 0))) {
    return zxv_undefined();
  }
  zx_value data = u_at(self, 3), axis = u_at(self, 4);
  const double from = u_num(axis, "from"), to = u_num(axis, "to");
  const size_t count = chart_count(data);
  size_t row = count;
  if (!u_is_undefined(u_get(axis, "step"))) {
    const double step = u_num(axis, "step");
    const double index = step > 0 ? floor((x - from) / step + u_num(axis, "shift")) : 0;
    if (index >= 0 && index < count) {
      row =
          zxv_truth(u_get(axis, "reverse")) ? count - 1 - (size_t)index : (size_t)index;
    }
  } else if (from != to) {
    const double t = (x - from) / (to - from);
    int nearest = x_numeric_row(axis, t);
    if (nearest >= 0) {
      row = (size_t)nearest;
    }
  }
  if (row == count) {
    return zxv_undefined();
  }
  zx_value item = zxv_record("type", zxv_string("line"), "seriesId", u_at(self, 1),
                             "dataIndex", zxv_number(row));
  return zxv_call2(u_at(self, 0), event, item);
}

static void path_click(zx_value drawn, XFrame *frame, XAxis *names, zx_value id,
                       XPlots *plots, zx_value runs, int area) {
  zx_value click = chart_get(frame->props, area ? "onAreaClick" : "onLineClick");
  if (u_is_undefined(runs)) {
    u_set(drawn, "cursor", zxv_string("unset"));
    return;
  }
  XScale scale = names->scale;
  zx_value axis =
      zxv_record("from", zxv_number(scale.from), "to", zxv_number(scale.to));
  if (names->band || names->point) {
    u_number(axis, "step", scale.step);
    u_number(axis, "shift", scale.bandwidth == 0 ? 0.5 : 0);
    u_set(axis, "reverse", zxv_boolean(names->backwards));
  } else {
    u_number(axis, "low", scale.low);
    u_number(axis, "high", scale.high);
    u_set(axis, "log", zxv_boolean(scale.logarithmic));
    u_number(axis, "constant", scale.constant);
    u_set(axis, "data", names->data);
  }
  u_push(plots->hits, zxv_list(click, id, runs, names->data, axis, zxv_boolean(area)));
  u_set(drawn, "cursor", zxv_string(u_is_function(click) ? "pointer" : "unset"));
  if (u_is_function(click)) {
    u_set(drawn, "onClick", zxv_bind(click_path, zxv_list(plots->hits, frame->id)));
  }
}

/* The areas of a chart, each under its line and in a clip of its own. The
 * members of a stack are drawn from the top down, as the original does. */
static zx_value area_plot(XFrame *frame, XStacks *stacks, XPlots *plots) {
  zx_value nodes = zxv_array();
  for (size_t group = 0; group < stacks->groups; group++) {
    for (size_t i = stacks->count; i-- > 0;) {
      XSeries *series = &stacks->series[i];
      if (series->group != group || !x_is_line(series->config) ||
          !fills_area(series->config) || !series->count) {
        continue;
      }
      XAxis *names = &frame->x[series->x], *values = &frame->y[series->y];
      XRun run;
      points_of(series, frame, names, values, 1, &run);
      const int kind = curve_kind(series->config);
      XLinePath path = {{zxv_undefined(), 0},
                        plots && !u_is_undefined(plots->hits) ? zxv_array()
                                                              : zxv_undefined(),
                        zxv_undefined()};
      ChartText outline = {zxv_undefined(), 0};
      const int reuse = plots && plots->outlines && !run.missing_base;
      size_t at = 0;
      const int bridged = zxv_truth(chart_get(series->config, "connectNulls"));
      const int wide = stretches(kind, names, series->config);
      while (at < run.count) {
        size_t end = at + 1;
        while (end < run.count && (bridged || run.rows[end] == run.rows[end - 1] + 1)) {
          end++;
        }
        XDot *points = run.points + at, *bases = run.bases + at;
        if (wide) {
          points = expanded(points, end - at, names->scale.step);
          bases = expanded(bases, end - at, names->scale.step);
        }
        if (reuse) {
          XLinePath top = {{zxv_undefined(), 0}, zxv_undefined(), zxv_undefined()};
          curve(&top, points, end - at + (wide ? 2 : 0), kind, 1);
          zx_value edge = chart_finish(&top.svg);
          chart_append_value(&path.svg, edge);
          chart_append_value(&outline, edge);
          if (!wide && end - at == 1) {
            chart_append(&outline, "Z");
          }
        } else {
          curve(&path, points, end - at + (wide ? 2 : 0), kind, 1);
        }
        /* Down to the bottom at the last point, and back along it, which the
         * curve draws over the bottom points the other way around. Its first
         * one opens with the line that the curve makes itself. */
        XDot *back = chart_allocate(end - at + (wide ? 2 : 0), sizeof *back);
        const size_t whole = end - at + (wide ? 2 : 0);
        for (size_t step = 0; step < whole; step++) {
          back[step] = bases[whole - 1 - step];
        }
        curve(&path, back, whole, kind, 0);
        free(back);
        if (wide) {
          free(points);
          free(bases);
        }
        chart_append(&path.svg, "Z");
        at = end;
      }
      if (reuse) {
        plots->outlines[i] = chart_finish(&outline);
      }
      run_free(&run);
      zx_value class_name,
          color = x_color(frame->props, series->config, series->index, &class_name);
      /* The original holds a clip over the plot, whose outside the points
       * already leave out. */
      zx_value paint = x_gradient_paint(frame, names, values);
      zx_value drawn =
          zxv_record("fill", x_or(paint, color), "stroke", zxv_string("none"));
      if (x_missing(paint)) {
        u_set(drawn, "filter", zxv_string("brightness(120%)"));
      }
      u_set(drawn, "data-series", series->id);
      u_set(drawn, "d", chart_finish(&path.svg));
      x_emphasis_attrs(drawn, x_emphasis(&frame->highlight, i, -1), 0.3, 140);
      if (!series->hidden) {
        path_click(drawn, frame, names, series->id, plots, path.runs, 1);
      }
      u_set(drawn, "data-series-id", series->id);
      u_set(drawn, "className", zxv_string("MuiLineChart-area"));
      u_push(nodes,
             u_element(zxv_string("g"), zxv_object(),
                       zxv_list(u_element(zxv_string("path"), drawn, zxv_array()))));
    }
  }
  return u_node("g", "MuiLineChart-areaPlot", nodes);
}

/* The lines of a chart, each in a clip of its own. */
static zx_value line_plot(XFrame *frame, XStacks *stacks, XPlots *plots) {
  zx_value nodes = zxv_array();
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    if (!x_is_line(series->config) || !series->count) {
      continue;
    }
    XAxis *names = &frame->x[series->x], *values = &frame->y[series->y];
    XLinePath path = {{zxv_undefined(), 0},
                      plots && !u_is_undefined(plots->hits) ? zxv_array()
                                                            : zxv_undefined(),
                      zxv_undefined()};
    zx_value stroke = plots && plots->outlines ? plots->outlines[i] : zxv_undefined();
    if (u_is_undefined(stroke)) {
      XRun run;
      points_of(series, frame, names, values, 0, &run);
      const int kind = curve_kind(series->config);
      const int bridged = zxv_truth(chart_get(series->config, "connectNulls"));

      path_of(&path, names, &run, kind, bridged,
              stretches(kind, names, series->config));
      run_free(&run);
      stroke = chart_finish(&path.svg);
    }
    zx_value class_name,
        color = x_color(frame->props, series->config, series->index, &class_name);
    /* The clip of the original holds its line inside the plot, whose outside
     * the points already leave out. */
    zx_value drawn =
        zxv_record("stroke", x_or(x_gradient_paint(frame, names, values), color),
                   "stroke-width", zxv_number(2), "stroke-linejoin",
                   zxv_string("round"), "fill", zxv_string("none"));
    u_set(drawn, "data-series", series->id);
    u_set(drawn, "d", stroke);
    x_emphasis_attrs(drawn, x_emphasis(&frame->highlight, i, -1), 0.3, 120);
    if (series->hidden) {
      u_number(drawn, "stroke-opacity", 0);
    } else {
      path_click(drawn, frame, names, series->id, plots, path.runs, 0);
    }
    u_set(drawn, "data-series-id", series->id);
    u_set(drawn, "className", zxv_string("MuiLineChart-line"));
    u_push(nodes,
           u_element(zxv_string("g"), zxv_object(),
                     zxv_list(u_element(zxv_string("path"), drawn, zxv_array()))));
  }
  return u_node("g", "MuiLineChart-linePlot", nodes);
}

/* The fixed symbols below contain only absolute M/L coordinates except
 * for the square. Decode one outline per interactive series. */
static zx_value mark_outline(const char *shape) {
  if (!*shape) {
    return zxv_undefined();
  }
  zx_value points = zxv_array();
  if (!strcmp(shape, "M-4,-4h8v8h-8Z")) {
    vertex(points, -4, -4);
    vertex(points, 4, -4);
    vertex(points, 4, 4);
    vertex(points, -4, 4);
    return points;
  }
  while (*shape && *shape != 'Z') {
    shape++;
    int negative = *shape == '-';
    if (negative) {
      shape++;
    }
    double n = 0;
    while (*shape >= '0' && *shape <= '9') {
      n = n * 10 + (*shape++ - '0');
    }
    if (*shape == '.') {
      shape++;
      double place = 0.1;
      while (*shape >= '0' && *shape <= '9') {
        n += place * (*shape++ - '0');
        place *= 0.1;
      }
    }
    u_push(points, zxv_number(negative ? -n : n));
  }
  return points;
}

static const char *mark_shape(XSeries *series, size_t i) {
  /* The outline of each shape, in the order the original turns its names
   * around: a circle, a square, a diamond, a cross, a star, a triangle and a
   * wye. The circle is one element of its own. */
  static const char *const shapes[] = {
      "",
      "M-4,-4h8v8h-8Z",
      "M0,-7.445L4.298,0L0,7.445L-4.298,0Z",
      "M-5.367,-1.789L-1.789,-1.789L-1.789,-5.367L1.789,-5.367L1.789,-1.789L"
      "5.367,-1.789L5.367,1.789L1.789,1.789L1.789,5.367L-1.789,5.367L-1.789,"
      "1.789L-5.367,1.789Z",
      "M0,-7.551L1.695,-2.333L7.181,-2.333L2.743,0.891L4.438,6.109L0,2.884L"
      "-4.438,6.109L-2.743,0.891L-7.181,-2.333L-1.695,-2.333Z",
      "M0,-7.019L6.079,3.51L-6.079,3.51Z",
      "M2.159,1.246L2.159,5.564L-2.159,5.564L-2.159,1.246L-5.898,-0.912L"
      "-3.739,-4.652L0,-2.493L3.739,-4.652L5.898,-0.912Z"};
  static const char *const usual[] = {"circle", "square",   "diamond", "cross",
                                      "star",   "triangle", "wye"};
  zx_value shape = chart_get(series->config, "shape");
  /* Without a shape of its own, a series takes the one at its place, which
   * the original turns around its seven usual shapes. */
  const char *drawn = NULL;
  for (size_t s = 0; s < 7; s++) {
    if (!x_missing(shape) ? u_is(shape, usual[s]) : s == i % 7) {
      drawn = shapes[s];
      break;
    }
  }
  return drawn ? drawn : "";
}

static void line_highlights(XFrame *frame, XStacks *stacks, zx_value nodes) {
  const int disabled = zxv_truth(chart_get(frame->props, "disableLineItemHighlight"));
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    if (series->hidden || !series->count || !x_is_line(series->config)) {
      continue;
    }
    XAxis *names = &frame->x[series->x], *values = &frame->y[series->y];
    size_t selected = names->selected;
    if (selected && zxv_truth(x_or(chart_get(series->config, "disableHighlight"),
                                   zxv_boolean(disabled)))) {
      selected = 0;
    }
    if (!selected) {
      zx_value mark = chart_get(series->config, "showMark");
      int first = u_is(mark, "start");
      if (!first && !u_is(mark, "end")) {
        continue;
      }
      for (size_t j = 0; j < series->count; j++) {
        size_t index = first ? j : series->count - 1 - j;
        if (!x_missing(u_at(series->data, index))) {
          selected = index + 1;
          break;
        }
      }
    }
    if (!selected || selected > series->count ||
        x_missing(u_at(series->data, selected - 1))) {
      continue;
    }
    size_t row = selected - 1;
    double x = level_place(names, row), y = x_place(values->scale, series->end[row]);
    if (!(x >= frame->left - 1 && x <= frame->right && y >= frame->top - 1 &&
          y <= frame->bottom)) {
      continue;
    }
    zx_value unused,
        color = x_color(frame->props, series->config, series->index, &unused);
    color = x_axis_color(values, names, series->data, row,
                         chart_get(series->config, "colorGetter"), color);
    const char *shape = mark_shape(series, i);
    zx_value node =
        u_node(*shape ? "path" : "circle", "MuiLineChart-highlight", zxv_array());
    if (*shape) {
      u_attr(node, "d", zxv_string(shape));
    } else {
      u_attr(node, "cx", zxv_number(0));
      u_attr(node, "cy", zxv_number(0));
      u_attr(node, "r", zxv_number(5));
    }
    ChartText place = {zxv_undefined(), 0};
    chart_append(&place, "translate(");
    chart_append_point(&place, x, " ", y);
    chart_append(&place, ")");
    u_attr(node, "transform", chart_finish(&place));
    u_attr(node, "fill", color);
    u_attr(node, "pointer-events", zxv_string("none"));
    u_push(nodes, node);
  }
}

/* The marks of a chart, one at every value that asks for one. */
static zx_value mark_plot(XFrame *frame, XStacks *stacks, zx_value sets,
                          zx_value focus) {
  zx_value current = chart_get(focus, "current");
  zx_value plots = zxv_array();
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    zx_value shown = chart_get(series->config, "showMark");
    if (!x_is_line(series->config) || !series->count || u_is(shown, "start") ||
        u_is(shown, "end") || !zxv_truth(shown)) {
      continue;
    }
    const char *drawn = mark_shape(series, i);
    const int round = drawn == NULL || !*drawn;
    XAxis *names = &frame->x[series->x], *values = &frame->y[series->y];
    zx_value class_name,
        color = x_color(frame->props, series->config, series->index, &class_name);
    XRun run;
    points_of(series, frame, names, values, 0, &run);
    zx_value getter = chart_get(series->config, "colorGetter");
    int state = x_emphasis(&frame->highlight, i, -1);
    zx_value click = chart_get(frame->props, "onMarkClick");
    zx_value marks = zxv_array();
    int ascending = 1, descending = 1;
    double previous = 0;
    zx_value centers = zxv_undefined();
    if (!x_missing(sets) && !series->hidden) {
      centers = zxv_array();
    }
    for (size_t j = 0; j < run.count; j++) {
      if (run.points[j].x < frame->left - 1 || run.points[j].x > frame->right ||
          run.points[j].y < frame->top - 1 || run.points[j].y > frame->bottom) {
        continue;
      }
      size_t row = run.rows[j];
      if (u_is_function(shown)) {
        zx_value point = zxv_record(
            "x", zxv_number(run.points[j].x), "y", zxv_number(run.points[j].y), "index",
            zxv_number(row), "position", chart_at(names->data, row), "value",
            zxv_number(series->end[row]));
        if (!zxv_truth(zxv_call1(shown, point))) {
          continue;
        }
      }
      if (!x_missing(current) && i == (size_t)u_int(current, 0) &&
          row == (size_t)u_int(current, 1) && !series->hidden) {
        u_set(focus, "mark", zxv_boolean(1));
      }
      if (!x_missing(centers)) {
        if (u_length(centers)) {
          ascending &= previous <= run.points[j].x;
          descending &= previous >= run.points[j].x;
        }
        previous = run.points[j].x;
        vertex(centers, run.points[j].x, run.points[j].y);
        u_push(centers, zxv_number(row));
      }
      zx_value stroke = x_axis_color(values, names, series->data, row, getter, color);
      zx_value mark;
      if (round) {
        mark = zxv_record("cx", zxv_number(run.points[j].x), "cy",
                          zxv_number(run.points[j].y), "r", zxv_number(5), "fill",
                          zxv_string("#fff"), "stroke-width", zxv_number(2), "cursor",
                          zxv_string("unset"));
        u_set(mark, "stroke", stroke);
        u_set(mark, "className", zxv_string("MuiLineChart-mark"));
      } else {
        ChartText place = {zxv_undefined(), 0};
        chart_append(&place, "translate(");
        chart_append_point(&place, run.points[j].x, " ", run.points[j].y);
        chart_append(&place, ")");
        mark = zxv_record("transform", chart_finish(&place), "d", zxv_string(drawn),
                          "cursor", zxv_string("unset"), "stroke-width", zxv_number(2));
        u_set(mark, "className", zxv_string("MuiLineChart-mark"));
        u_set(mark, "stroke", stroke);
      }
      if (series->hidden) {
        u_number(mark, "stroke-opacity", 0);
        u_number(mark, "fill-opacity", 0);
      } else if (u_is_function(click)) {
        x_item_click(mark, click, "line", series->id, row);
      }
      x_emphasis_attrs(mark, state, 1, 0);
      u_set(mark, "data-series-id", series->id);
      u_set(mark, "data-series", series->id);
      u_set(mark, "data-index", zxv_number(run.rows[j]));
      mark = u_element(zxv_string(round ? "circle" : "path"), mark, zxv_array());
      u_push(marks, mark);
    }
    if (!x_missing(centers) && u_length(centers)) {
      int order = ascending ? 1 : descending ? -1 : 0;
      u_push(sets,
             zxv_list(series->id, centers, mark_outline(drawn), zxv_number(order)));
    }
    run_free(&run);
    u_push(plots,
           u_element(zxv_string("g"), zxv_record("data-series", series->id), marks));
  }
  zx_value plot = u_node("g", "MuiLineChart-markPlot", plots);
  return u_node("g", "", zxv_list(plot));
}

/* The plots that a composed chart names among its children draw themselves on
 * the axes of the whole chart, which the container passes them. The frame
 * measures the bars and the lines together, so both stand on the same axes. */
static zx_value plot_frame(zx_value props, int points,
                           zx_value (*part)(XFrame *, XStacks *)) {
  const int level = x_layout(props);
  zx_value self = zxv_list(props, u_get(props, "__id"), u_get(props, "__size"));
  XStacks stacks = x_stacks_of(props, "none", 1);
  XFrame frame;
  zx_value drawn = zxv_undefined();
  if (points ? x_open_points(&frame, self, stacks.length)
             : x_open(&frame, self, level, stacks.length)) {
    XStacks bars = x_stacks_of(props, "diverging", 0);
    x_measure_bars(&bars, &frame, level);
    x_stacks_free(&bars);
    x_measure_lines(&stacks, &frame);
    x_scales(&frame);
    drawn = part(&frame, &stacks);
    x_close(&frame);
  }
  x_stacks_free(&stacks);
  return drawn;
}

static zx_value line_layer(XFrame *frame, XStacks *stacks) {
  return line_plot(frame, stacks, NULL);
}

static zx_value area_layer(XFrame *frame, XStacks *stacks) {
  return area_plot(frame, stacks, NULL);
}

static zx_value mark_layer(XFrame *frame, XStacks *stacks) {
  return mark_plot(frame, stacks, zxv_undefined(), zxv_undefined());
}

/* One component for every plot, so that a JSX child of the container holds a
 * node of its own instead of being drawn at once, without the axes. */
static zx_value plot_component(zx_value *slot, zx_value render, zx_value props) {
  if (!zxv_truth(*slot)) {
    *slot = zxv_call1(zxv_import("ziran/react", "component"), render);
  }
  return zxv_call1(*slot, props);
}

#define X_PLOT(name, layer)                                                            \
  static zx_value name##_render(zx_value hooks, zx_value args) {                       \
    (void)hooks;                                                                       \
    return plot_frame(u_at(args, 0), 1, layer);                                        \
  }                                                                                    \
  static zx_value name##_component;                                                    \
  zx_value x_##name(zx_value props) {                                                  \
    return plot_component(&name##_component, zxv_bind(name##_render, zxv_undefined()), \
                          props);                                                      \
  }

X_PLOT(line_plot, line_layer)
X_PLOT(area_plot, area_layer)
X_PLOT(mark_plot, mark_layer)

/* An axis that a composed chart names. */
static zx_value one_axis(zx_value props, int upright) {
  const int level = x_layout(props);
  zx_value self = zxv_list(props, u_get(props, "__id"), u_get(props, "__size"));
  XStacks stacks = x_stacks_of(props, "none", 1);
  XFrame frame;
  zx_value drawn = zxv_undefined();
  if (x_open_points(&frame, self, stacks.length)) {
    XStacks bars = x_stacks_of(props, "diverging", 0);
    x_measure_bars(&bars, &frame, level);
    x_stacks_free(&bars);
    x_measure_lines(&stacks, &frame);
    x_scales(&frame);
    XAxis *axes = upright ? frame.y : frame.x;
    const size_t count = upright ? frame.y_count : frame.x_count;
    zx_value id = chart_get(props, "axisId");
    size_t at = 0;
    if (!x_missing(id) && !zxv_equal(axes[0].id, id)) {
      at = count;
      for (size_t i = 1; i < count; i++) {
        if (zxv_equal(axes[i].id, id)) {
          at = i;
          break;
        }
      }
    }
    if (at < count) {
      drawn = x_draw_axis(&frame, &axes[at], chart_get(props, "__part"));
    }
    x_close(&frame);
  }
  x_stacks_free(&stacks);
  return drawn;
}

static zx_value axis_x_render(zx_value hooks, zx_value args) {
  (void)hooks;
  return one_axis(u_at(args, 0), 0);
}

static zx_value axis_x_component;

zx_value x_charts_axis_x(zx_value props) {
  return plot_component(&axis_x_component, zxv_bind(axis_x_render, zxv_undefined()),
                        props);
}

static zx_value axis_y_render(zx_value hooks, zx_value args) {
  (void)hooks;
  return one_axis(u_at(args, 0), 1);
}

static zx_value axis_y_component;

zx_value x_charts_axis_y(zx_value props) {
  return plot_component(&axis_y_component, zxv_bind(axis_y_render, zxv_undefined()),
                        props);
}

/* The grid that a composed chart names, which asks for its own sides. */
static zx_value one_grid(zx_value props) {
  const int level = x_layout(props);
  zx_value self = zxv_list(props, u_get(props, "__id"), u_get(props, "__size"));
  XStacks stacks = x_stacks_of(props, "none", 1);
  XFrame frame;
  zx_value drawn = zxv_undefined();
  if (x_open_points(&frame, self, stacks.length)) {
    XStacks bars = x_stacks_of(props, "diverging", 0);
    x_measure_bars(&bars, &frame, level);
    x_stacks_free(&bars);
    x_measure_lines(&stacks, &frame);
    x_scales(&frame);
    drawn = x_grid_with(&frame, zxv_truth(chart_get(props, "vertical")),
                        zxv_truth(chart_get(props, "horizontal")));
    x_close(&frame);
  }
  x_stacks_free(&stacks);
  return drawn;
}

static zx_value grid_render(zx_value hooks, zx_value args) {
  (void)hooks;
  return one_grid(u_at(args, 0));
}

static zx_value grid_component;

zx_value x_charts_grid(zx_value props) {
  return plot_component(&grid_component, zxv_bind(grid_render, zxv_undefined()), props);
}

/* A chart of lines. */

static zx_value draw_lines(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0), id = u_at(self, 1);
  XStacks stacks = x_stacks_of(props, "none", 1);
  XFrame frame;
  if (!x_open_points(&frame, self, stacks.length)) {
    x_stacks_free(&stacks);
    return zxv_array();
  }
  x_measure_lines(&stacks, &frame);
  x_scales(&frame);
  frame.highlight = x_highlight(props, "line");
  int empty = 1, has_areas = 0;
  for (size_t i = 0; i < stacks.count; i++) {
    if (x_is_line(stacks.series[i].config)) {
      has_areas |= fills_area(stacks.series[i].config);
      empty &= !stacks.series[i].count;
    }
  }
  zx_value nodes = zxv_list(x_grid(&frame));
  /* The original holds a clip over its plots, whose outside the points already
   * leave out. */
  XPlots plots = {zxv_undefined(), NULL};
  int hover = u_is_function(chart_get(props, "__setItemHover"));
  zx_value keyboard = chart_get(props, "__keyboard");
  int pick = stacks.count > 1 && !x_missing(keyboard);
  if (pick || hover || u_is_function(chart_get(props, "onAreaClick")) ||
      u_is_function(chart_get(props, "onLineClick"))) {
    plots.hits = zxv_array();
  } else if (has_areas) {
    /* The line follows the area's upper edge. Reuse its SVG within this draw. */
    plots.outlines = chart_allocate(stacks.count, sizeof *plots.outlines);
    for (size_t i = 0; i < stacks.count; i++) {
      plots.outlines[i] = zxv_undefined();
    }
  }
  zx_value areas = area_plot(&frame, &stacks, &plots);
  zx_value lines = line_plot(&frame, &stacks, &plots);
  free(plots.outlines);
  u_push(nodes, u_node("g", "", zxv_list(areas, lines)));
  zx_value overlay = x_overlay(&frame, empty), axes = x_axes(&frame);
  if (!u_is_undefined(overlay)) {
    u_push(nodes, overlay);
  }
  x_axis_highlights(&frame, nodes, 1, 0);
  for (size_t i = 0; i < u_length(axes); i++) {
    u_push(nodes, u_at(axes, i));
  }
  zx_value sets = hover || pick ? zxv_array() : zxv_undefined();
  u_push(nodes, mark_plot(&frame, &stacks, sets, chart_at(self, 3)));
  if (pick) {
    u_set(keyboard, "pick", zxv_bind(line_pick, zxv_list(sets, plots.hits)));
  }
  line_highlights(&frame, &stacks, nodes);
  zx_value focus = chart_at(self, 3), visible = chart_get(focus, "visible");
  if (!x_missing(visible)) {
    size_t i = u_int(visible, 0), row = u_int(visible, 1);
    if (i < stacks.count) {
      XSeries *series = &stacks.series[i];
      double value;
      if (!series->hidden && row < series->count && x_value(series, row, &value)) {
        double x = level_place(&frame.x[series->x], row),
               y = x_place(frame.y[series->y].scale, series->end[row]);
        if (u_is_finite(x) && u_is_finite(y)) {
          x_focus_rect(focus, x - 6, y - 6, 12, 12);
        }
      }
    }
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, frame.width, " ", frame.height);
  x_gradients(&frame, nodes);
  zx_value svg = x_svg_layer(props, nodes);
  if (hover) {
    zx_value move =
        zxv_bind(line_hover, zxv_list(props, frame.id, sets, plots.hits,
                                      zxv_number(frame.left), zxv_number(frame.right),
                                      zxv_number(frame.top), zxv_number(frame.bottom)));
    x_hover_events(props, svg, move, zxv_bind(line_leave, props));
  }
  x_axis_events(&frame, svg, &stacks);
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", frame.width);
  u_number(u_get(svg, "props"), "height", frame.height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  x_close(&frame);
  x_stacks_free(&stacks);
  return zxv_list(svg);
}

static zx_value line_chart(zx_value hooks, zx_value args) {
  zx_value props = x_visibility(u_at(args, 0), hooks, "line");
  props = x_axis_hover(props, hooks, 0);
  props = x_hover(props, hooks, zxv_string("line"));
  return x_chart_marks(props, hooks, zxv_string("line"), draw_lines,
                       "MuiChartsWrapper-root MuiLineChart-wrapper", 1);
}

/* One component for every chart, so that each keeps its own id. */
static zx_value line_chart_component;

zx_value x_line_chart(zx_value props) {
  if (!zxv_truth(line_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    line_chart_component =
        zxv_call1(zxv_import("ziran/react", "component"), zxv_bind(line_chart, hooks));
  }
  return zxv_call1(line_chart_component, props);
}

/* The chart that composed charts draw, which holds their plots on one surface. */

/* What a child of the container draws. The plots take the props of the whole
 * chart, which their own overrule, and draw themselves on the shared axes. A
 * child that is already drawn stands as it is, and the rest gives nothing. */
static zx_value part_of(zx_value child, zx_value props, zx_value id, zx_value size) {
  if (!u_is_object(child)) {
    chart_error("DEBUG child not object");
  }
  zx_value tag = u_get(child, "type"), own = u_get(child, "props");
  if (zxv_is_string(tag)) {
    return child;
  }
  if (!u_is_function(tag) || !u_is_object(own)) {
    return zxv_undefined();
  }
  zx_value merged = zxv_object(), keys = zxv_keys(props);
  for (size_t i = 0; i < u_length(keys); i++) {
    zx_value name = u_at(keys, i);
    if (!u_is(name, "children")) {
      zxv_set(merged, name, zxv_get(props, name));
    }
  }
  zx_value names = zxv_keys(own);
  for (size_t i = 0; i < u_length(names); i++) {
    zx_value name = u_at(names, i);
    zxv_set(merged, name, zxv_get(own, name));
  }
  u_set(merged, "__part", own);
  u_set(merged, "__id", id);
  u_set(merged, "__size", size);
  /* The child holds a node of a component, whose drawing the container takes
   * over: an svg holds its shapes, not the components that draw them. */
  zx_value node = zxv_call1(tag, merged);
  zx_value render = u_get(u_get(node, "component"), "render");
  return u_is_function(render) ? zxv_call1(render, merged) : node;
}

static zx_value compose_draw(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0), id = u_at(self, 1), size = u_at(self, 2);
  zx_value nodes = zxv_array();
  if (u_is_object(size)) {
    zx_value axes = chart_get(props, "xAxis"), vertical = chart_get(props, "yAxis");
    int gradients = 0;
    for (size_t i = 0; i < chart_count(axes); i++) {
      gradients |= !x_missing(chart_get(u_at(axes, i), "colorMap"));
    }
    for (size_t i = 0; i < chart_count(vertical); i++) {
      gradients |= !x_missing(chart_get(u_at(vertical, i), "colorMap"));
    }
    if (gradients) {
      XStacks lines = x_stacks_of(props, "none", 1),
              bars = x_stacks_of(props, "diverging", 0);
      XFrame frame;
      if (x_open_points(&frame, self, lines.length)) {
        x_measure_bars(&bars, &frame, x_layout(props));
        x_measure_lines(&lines, &frame);
        x_scales(&frame);
        x_gradients(&frame, nodes);
        x_close(&frame);
      }
      x_stacks_free(&lines);
      x_stacks_free(&bars);
    }
  }
  zx_value children = chart_get(props, "children");
  for (size_t i = 0; i < chart_count(children); i++) {
    zx_value part = part_of(u_at(children, i), props, id, size);
    if (!u_is_undefined(part)) {
      u_push(nodes, part);
    }
  }
  const double width =
      x_number(props, "width", u_is_object(size) ? floor(u_num(size, "width")) : 300);
  const double height =
      x_number(props, "height", u_is_object(size) ? floor(u_num(size, "height")) : 150);
  if (!u_length(nodes)) {
    /* The renderer's layout holds itself over an svg without anything in it. */
    u_push(nodes, u_node("g", "", zxv_array()));
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, width, " ", height);
  zx_value svg = u_node("svg", "MuiChartsSvgLayer-root", nodes);
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", width);
  u_number(u_get(svg, "props"), "height", height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  return zxv_list(svg);
}

/* The container draws like a chart, without the legend, which it never shows. */
static zx_value composed_chart(zx_value hooks, zx_value args) {
  zx_value props = u_at(args, 0);
  zx_value copied = zxv_object(), keys = zxv_keys(props);
  for (size_t i = 0; i < u_length(keys); i++) {
    zx_value name = u_at(keys, i);
    zxv_set(copied, name, zxv_get(props, name));
  }
  u_set(copied, "hideLegend", zxv_boolean(1));
  return x_chart_marks(copied, hooks, zxv_undefined(), compose_draw,
                       "MuiChartsWrapper-root MuiChartsContainer-wrapper", 0);
}

static zx_value composed_chart_component;

zx_value x_charts_container(zx_value props) {
  if (!zxv_truth(composed_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    composed_chart_component = zxv_call1(zxv_import("ziran/react", "component"),
                                         zxv_bind(composed_chart, hooks));
  }
  return zxv_call1(composed_chart_component, props);
}
