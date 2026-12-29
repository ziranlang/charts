#include "x-stack.h"
#include "x-order.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>

/* PieChart of MUI X Charts: pies, rings and their arcs. */

/* A number, or a part of another one, which a string of percent gives. */
static double part_of(zx_value value, double total) {
  if (zxv_is_number(value)) {
    return zxv_as_number(value);
  }
  if (!zxv_is_string(value)) {
    return 0.0 / 0.0;
  }
  /* A part written as "40%", or a plain number in a string. */
  const size_t length = u_length(value);
  if (length && u_code(value, length - 1) == '%') {
    double whole = 0, fraction = 0, factor = 0.1;
    int digits = 0, dot = 0;
    for (size_t i = 0; i + 1 < length; i++) {
      const unsigned code = u_code(value, i);
      if (code == '.') {
        dot = 1;
        continue;
      }
      if (code < '0' || code > '9') {
        return 0.0 / 0.0;
      }
      if (dot) {
        fraction += (code - '0') * factor;
        factor /= 10;
      } else {
        whole = whole * 10 + (code - '0');
      }
      digits = 1;
    }
    return digits ? total * (whole + fraction) / 100 : 0.0 / 0.0;
  }
  return 0.0 / 0.0;
}

/* The value of one slice, which a plain number or a record of one holds. */
static double slice_value(zx_value item) {
  if (zxv_is_number(item)) {
    return zxv_as_number(item);
  }
  zx_value value = chart_get(item, "value");
  return zxv_is_number(value) ? zxv_as_number(value) : 0;
}

/* d3 orders the angles, but returns the arcs in input order. Keep the
 * original row for selection and a separate rank for formatter callbacks. */
typedef struct PieArc {
  double value, start, end;
  size_t rank, hit_rank;
  int hidden;
} PieArc;

static int pie_before(double a, double b, const void *context) {
  zx_value compare = *(const zx_value *)context;
  zx_value result = zxv_call2(compare, zxv_number(a), zxv_number(b));
  return zxv_is_number(result) && zxv_as_number(result) < 0;
}

static unsigned char *hidden_rows(zx_value hidden, zx_value id, size_t n) {
  if (!chart_count(hidden)) {
    return NULL;
  }
  unsigned char *rows = chart_allocate(n, sizeof *rows);
  for (size_t k = 0; k < chart_count(hidden); k++) {
    zx_value item = u_at(hidden, k);
    const double row = x_number(item, "dataIndex", -1);
    if (row >= 0 && row < n && floor(row) == row &&
        zxv_equal(chart_get(item, "seriesId"), id)) {
      rows[(size_t)row] = 1;
    }
  }
  return rows;
}

static PieArc *pie_angles(zx_value data, zx_value id, zx_value hidden, zx_value sort,
                          double start, double end, double *pad) {
  const size_t n = chart_count(data);
  PieArc *arcs = chart_allocate(n, sizeof *arcs);
  unsigned char *rows = hidden_rows(hidden, id, n);
  const int desc = u_is(sort, "desc"), custom = u_is_function(sort);
  const int sorted = desc || custom || u_is(sort, "asc");
  size_t *order = sorted ? chart_allocate(n, sizeof *order) : NULL;
  double *keys = sorted ? chart_allocate(n, sizeof *keys) : NULL;
  double total = 0;
  size_t visible = 0;
  for (size_t j = 0; j < n; j++) {
    arcs[j].hidden = rows && rows[j];
    arcs[j].value = slice_value(u_at(data, j));
    if (arcs[j].hidden) {
      continue;
    }
    total += fmax(0, arcs[j].value);
    if (sorted) {
      order[visible] = j;
      keys[j] = desc ? -arcs[j].value : arcs[j].value;
    }
    visible++;
  }
  free(rows);
  if (sorted) {
    size_t *scratch = chart_allocate(visible, sizeof *scratch);
    if (custom) {
      sort_with(order, visible, keys, scratch, pie_before, &sort);
    } else {
      sort_by(order, visible, keys, scratch);
    }
    free(scratch);
    free(keys);
  }
  const double span = fmax(-2 * M_PI, fmin(2 * M_PI, end - start));
  *pad = visible ? fmin(*pad, fabs(span) / visible) : 0;
  const double spacing = span < 0 ? -*pad : *pad;
  const double share = total ? (span - visible * spacing) / total : 0;
  double at = start;
  size_t rank = 0, hit_rank = 0;
  for (size_t k = 0; k < (sorted ? visible : n); k++) {
    PieArc *arc = &arcs[sorted ? order[k] : k];
    if (arc->hidden) {
      continue;
    }
    arc->rank = rank++;
    arc->start = at;
    at = at + fmax(0, arc->value) * share + spacing;
    arc->end = at;
    /* Zero-width sectors must not separate the two sides of a shared cut. */
    if (fabs(arc->end - arc->start) > 1e-12) {
      arc->hit_rank = hit_rank++;
    }
  }
  free(order);
  return arcs;
}

static zx_value pie_number(double value) {
  return floor(value) == value ? x_tick_text(value, 0, 1, 1)
                               : zxv_to_string(zxv_number(value));
}

/* MUI assigns pie colors to rows before processing the series. */
static zx_value slice_color(zx_value props, zx_value item, size_t index) {
  zx_value ignored, own = chart_get(item, "color");
  return x_missing(own) ? x_color(props, zxv_undefined(), index, &ignored) : own;
}

/* A slice has at most two line endpoints and six circular arcs. Write its
 * 28 numbers (at most 24 bytes each) and flags directly into one SVG string. */
typedef struct PiePath {
  size_t length;
  char data[800];
} PiePath;

static void path_text(PiePath *path, const char *text) {
  while (*text) {
    path->data[path->length++] = *text++;
  }
}

static void path_number(PiePath *path, double value) {
  if (!(fabs(value) < 2000000)) {
    path->length += snprintf(path->data + path->length, 32, "%.15g", value);
    return;
  }
  int n = (int)floor(fabs(value) * 1000 + 0.5);
  if (value < 0 && n) {
    path->data[path->length++] = '-';
  }
  int whole = n / 1000, frac = n % 1000;
  char digits[8];
  int count = 0;
  do {
    digits[count++] = (char)('0' + whole % 10);
    whole /= 10;
  } while (whole);
  while (count) {
    path->data[path->length++] = digits[--count];
  }
  if (frac) {
    path->data[path->length++] = '.';
    for (int div = 100; frac; div /= 10) {
      path->data[path->length++] = (char)('0' + frac / div);
      frac %= div;
    }
  }
}

/* One point of an arc, which d3 counts from the top, clockwise. */
static void write_point(PiePath *path, double radius, double angle) {
  path_number(path, radius * sin(angle));
  path_text(path, ",");
  path_number(path, -radius * cos(angle));
}

/* The flags of an arc: its two radii, its turn of a whole circle, and the
 * side it draws on. */
static void write_arc_head(PiePath *path, double radius, int wide, int sweep) {
  path_number(path, radius);
  path_text(path, ",");
  path_number(path, radius);
  path_text(path, ",0,");
  path_text(path, wide ? "1" : "0");
  path_text(path, ",");
  path_text(path, sweep ? "1" : "0");
  path_text(path, ",");
}

static double fit_corner(double radius, double gap, double corner, double span,
                         int outer) {
  const double sign = outer ? 1 : -1;
  double c = corner;
  if (span < M_PI) {
    /* Adjacent corners meet on the bisector of a narrow slice. */
    const double half = sin(span / 2);
    c = fmin(c, (radius * half - gap) / (1 + sign * half));
  }
  return c;
}

/* Traverse the outer rim from start to end, then the inner rim in reverse.
 * In coordinates along a cut and perpendicular to it, each fillet center
 * is gap + corner from the cut and radius +/- corner from the pie center. */
static void write_rim(PiePath *path, double start, double end, double radius,
                      double gap, double corner, int outer, int clockwise) {
  const double span = fabs(end - start), dir = clockwise ? 1 : -1;
  const double inset = radius > gap ? asin(gap / radius) : M_PI / 2;
  path_text(path, outer ? "M" : "L");
  if (radius <= 1e-12 || span <= 2 * inset + 1e-12) {
    write_point(path, radius, (start + end) / 2);
    return;
  }
  const double sign = outer ? 1 : -1;
  const double c = fit_corner(radius, gap, corner, span, outer);
  if (c <= 1e-12) {
    write_point(path, radius, start + dir * inset);
    path_text(path, "A");
    write_arc_head(path, radius, span - 2 * inset >= M_PI, clockwise);
    write_point(path, radius, end - dir * inset);
    return;
  }
  const double center = radius - sign * c, offset = gap + c;
  const double along = sqrt(fmax(0, center * center - offset * offset));
  const double turn = atan2(offset, along);
  const double edge = sqrt(along * along + gap * gap), angle = atan2(gap, along);
  const int sweep = outer ? clockwise : !clockwise;
  write_point(path, edge, start + dir * angle);
  path_text(path, "A");
  write_arc_head(path, c, c < corner && outer, sweep);
  if (c >= corner) {
    write_point(path, radius, start + dir * turn);
    path_text(path, "A");
    write_arc_head(path, radius, span - 2 * turn >= M_PI, clockwise);
    write_point(path, radius, end - dir * turn);
    path_text(path, "A");
    write_arc_head(path, c, 0, sweep);
  }
  write_point(path, edge, end - dir * angle);
}

static double cut_angle(double inner, double outer, double span, double gap) {
  if (gap > 0 && span < M_PI && inner * sin(span / 2) <= gap &&
      outer * sin(span / 2) > gap) {
    /* A collapsed inner rim joins both sides at its midpoint. Recompute
     * their direction and perpendicular distance before fitting fillets. */
    const double half = span / 2;
    return atan2(gap - inner * sin(half),
                 sqrt(outer * outer - gap * gap) - inner * cos(half));
  }
  return 0;
}

/* For sweeps below half a turn d3 intersects the two cuts to bound
 * the corner radius. Nearly parallel lines have no stable intersection. */
static double slice_corner(double inner, double outer, double span, double gap,
                           double corner) {
  if (corner > 0 && span < M_PI && inner >= gap && outer > gap) {
    const double length =
        sqrt(outer * outer - gap * gap) - sqrt(inner * inner - gap * gap);
    if (length * length * sin(span) < 1e-6) {
      return 0;
    }
  }
  return fmin(corner, (outer - inner) / 2);
}

static void write_arc(PiePath *path, double start, double end, double inner,
                      double outer, double pad, double corner) {
  const double whole = 2 * M_PI, span = fabs(end - start);
  const int clockwise = end >= start;
  if (inner > outer) {
    double swap = inner;
    inner = outer;
    outer = swap;
  }
  if (outer <= 1e-12) {
    path_text(path, "M0,0Z");
    return;
  }
  if (span >= whole - 1e-12 || (span > 0 && (whole - span + pad) * outer < 0.002)) {
    /* A whole circle, which the original draws in two halves, and a ring
     * holds one of the other way around. */
    path_text(path, "M");
    write_point(path, outer, start);
    path_text(path, "A");
    write_arc_head(path, outer, 1, clockwise);
    write_point(path, outer, start + M_PI);
    path_text(path, "A");
    write_arc_head(path, outer, 1, clockwise);
    write_point(path, outer, start);
    if (inner > 0) {
      path_text(path, "M");
      write_point(path, inner, start);
      path_text(path, "A");
      write_arc_head(path, inner, 1, !clockwise);
      write_point(path, inner, start + M_PI);
      path_text(path, "A");
      write_arc_head(path, inner, 1, !clockwise);
      write_point(path, inner, start);
    }
    path_text(path, "Z");
    return;
  }
  const double gap = sqrt(inner * inner + outer * outer) * sin(pad / 2);
  corner = slice_corner(inner, outer, span, gap, corner);
  const double turn = cut_angle(inner, outer, span, gap);
  if (turn > 0) {
    const double half = span / 2;
    const double shift = clockwise ? turn : -turn;
    write_rim(path, start + shift, end - shift, outer, inner * sin(half - turn), corner,
              1, clockwise);
  } else {
    write_rim(path, start, end, outer, gap, corner, 1, clockwise);
  }
  write_rim(path, end, start, inner, gap, corner, 0, !clockwise);
  path_text(path, "Z");
}

/* The label of one slice, which the original leaves out unless it names one. */
static zx_value slice_label_text(zx_value series, zx_value item, double value) {
  zx_value label = chart_get(series, "arcLabel");
  if (x_missing(label)) {
    return zxv_undefined();
  }
  if (u_is(label, "label")) {
    zx_value name = chart_get(item, "label");
    return u_is_function(name) ? zxv_call1(name, zxv_string("arc")) : name;
  }
  if (u_is(label, "value")) {
    return zxv_number(value);
  }
  if (u_is(label, "formattedValue")) {
    return chart_get(item, "formattedValue");
  }
  if (u_is_function(label)) {
    return zxv_call1(label, item);
  }
  return zxv_undefined();
}

/* The legend of a pie: one entry for every slice that names itself. */
static zx_value pie_legend(zx_value props) {
  zx_value all = chart_get(props, "series"), items = zxv_array();
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    zx_value series_id = x_series_id(series, i);
    unsigned char *rows =
        hidden_rows(chart_get(props, "hiddenItems"), series_id, chart_count(data));
    for (size_t j = 0; j < chart_count(data); j++) {
      zx_value item = u_at(data, j), label = chart_get(item, "label");
      if (x_missing(label)) {
        continue;
      }
      /* MUI assigns the default to each slice before resolving its series. */
      zx_value type = chart_get(item, "labelMarkType");
      if (u_is_undefined(type)) {
        type = zxv_string("circle");
      }
      u_push(items, x_legend_entry(
                        props, series_id, zxv_number(j), u_length(items), label,
                        x_or(type, x_or(chart_get(series, "labelMarkType"),
                                        zxv_string("circle"))),
                        slice_color(props, item, j), zxv_string(""), rows && rows[j]));
    }
    free(rows);
  }
  return x_legend_list(props, items, 1);
}

/* Share the processed slice between labels and clicks, preserving the
 * original index independently of the SVG path and its padding. */
static zx_value slice_detail(zx_value series, zx_value id, zx_value item, size_t row,
                             zx_value color, PieArc arc, double pad) {
  zx_value detail = zxv_object(), index = zxv_number(row);
  if (u_is_object(item)) {
    zx_value keys = zxv_keys(item);
    for (size_t k = 0; k < chart_count(keys); k++) {
      zx_value key = u_at(keys, k);
      zxv_set(detail, key, zxv_get(item, key));
    }
  }
  if (x_missing(chart_get(detail, "id"))) {
    zx_value prefix =
        zxv_concat(zxv_string("auto-generated-pie-id-"), zxv_to_string(id));
    u_set(detail, "id", u_number_suffix(zxv_concat(prefix, zxv_string("-")), row, ""));
  }
  double value = arc.value;
  u_number(detail, "value", value);
  u_number(detail, "index", arc.rank);
  u_set(detail, "hidden", zxv_boolean(arc.hidden));
  u_set(detail, "dataIndex", index);
  u_number(detail, "startAngle", arc.start);
  u_number(detail, "endAngle", arc.end);
  u_number(detail, "padAngle", pad);
  u_set(detail, "color", color);
  zx_value label = chart_get(detail, "label");
  if (u_is_function(label)) {
    u_set(detail, "label", zxv_call1(label, zxv_string("arc")));
  }
  zx_value formatter = chart_get(series, "valueFormatter");
  zx_value formatted =
      u_is_function(formatter)
          ? zxv_call2(formatter, detail, zxv_record("dataIndex", index))
          : zxv_undefined();
  if (x_missing(formatted)) {
    formatted = pie_number(value);
  }
  u_set(detail, "formattedValue", formatted);
  return detail;
}

/* Test the nearer cut in its local coordinates. Beyond the point of
 * tangency on either end, the circular corner replaces the straight cut. */
static int in_slice(zx_value slice, double distance, double angle) {
  const double inner = u_num(slice, "innerRadius"), outer = u_num(slice, "outerRadius");
  if (distance < inner || distance > outer) {
    return 0;
  }
  const double start = u_num(slice, "startAngle"), end = u_num(slice, "endAngle");
  const double span = fabs(end - start), pad = u_num(slice, "paddingAngle");
  if (span <= 1e-12) {
    return 0;
  }
  if (span >= 2 * M_PI - 1e-12 || (2 * M_PI - span + pad) * outer < 0.002) {
    return 1;
  }
  double delta = end >= start ? angle - start : start - angle;
  delta -= floor(delta / (2 * M_PI)) * (2 * M_PI);
  if (delta > span) {
    return 0;
  }
  const double gap = sqrt(inner * inner + outer * outer) * sin(pad / 2);
  const double turn = cut_angle(inner, outer, span, gap);
  const double side = turn > 0 ? inner * sin(span / 2 - turn) : gap;
  const double near = fmin(delta, span - delta) - turn;
  const double across = distance * sin(near), along = distance * cos(near);
  if (across < side) {
    return 0;
  }
  const double corner =
      slice_corner(inner, outer, span, gap, u_num(slice, "cornerRadius"));
  if (corner <= 0 || across >= side + corner) {
    return 1;
  }
  for (int outside = 0; outside <= 1; outside++) {
    if (!outside && (turn > 0 || inner == 0)) {
      continue;
    }
    const double radius = outside ? outer : inner;
    const double c = fit_corner(radius, side, corner, span - 2 * turn, outside);
    if (c <= 0 || across >= side + c) {
      continue;
    }
    const double center = outside ? radius - c : radius + c;
    const double offset = side + c;
    const double dx = along - sqrt(fmax(0, center * center - offset * offset)),
                 dy = across - offset;
    if ((outside ? dx > 0 : dx < 0) && dx * dx + dy * dy > c * c) {
      return 0;
    }
  }
  return 1;
}

/* The visual ranks assigned by pie_angles are contiguous even after sorting
 * and hiding rows. Find the first sector whose end reaches the pointer.
 * On a shared cut, test both neighbors and prefer the last painted row. */
static zx_value sector_at(zx_value slices, double distance, double angle) {
  size_t n = u_length(slices);
  if (!n) {
    return zxv_undefined();
  }
  const double start = u_num(u_at(slices, 0), "startAngle");
  const double direction = u_num(u_at(slices, n - 1), "endAngle") < start ? -1 : 1;
  double turn = (angle - start) * direction;
  turn -= floor(turn / (2 * M_PI)) * (2 * M_PI);
  size_t lo = 0, hi = n;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if ((u_num(u_at(slices, mid), "endAngle") - start) * direction < turn) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  zx_value best = zxv_undefined();
  for (size_t k = 0; k < 3 && k < n; k++) {
    size_t index = (lo + (k == 2 ? n - 1 : k)) % n;
    zx_value slice = u_at(slices, index);
    if (in_slice(slice, distance, angle) &&
        (u_is_undefined(best) ||
         u_num(slice, "dataIndex") > u_num(best, "dataIndex"))) {
      best = slice;
    }
  }
  return best;
}

/* SVG path bounds overlap across rings. Test the painted sectors from front
 * to back so a hole or a gap never takes a click from a slice below it. */
static zx_value pick_slice(zx_value self, zx_value args, int click) {
  zx_value event = u_at(args, 0), rings = u_at(self, 1),
           box = chart_bounds(u_at(self, 2));
  const double x = u_num(event, "clientX") - x_number(box, "x", 0);
  const double y = u_num(event, "clientY") - x_number(box, "y", 0);
  for (size_t i = u_length(rings); i > 0; i--) {
    zx_value ring = u_at(rings, i - 1);
    const double dx = x - u_num(ring, "cx"), dy = y - u_num(ring, "cy");
    const double distance = sqrt(dx * dx + dy * dy);
    const double angle = atan2(dx, -dy);
    zx_value slices = u_get(ring, "slices");
    zx_value slice = sector_at(slices, distance, angle);
    if (!u_is_undefined(slice)) {
      zx_value item =
          zxv_record("type", zxv_string("pie"), "seriesId", u_get(ring, "id"),
                     "dataIndex", u_get(slice, "dataIndex"));
      if (click) {
        x_focus_select(u_at(self, 0), u_get(ring, "id"), u_num(slice, "dataIndex"));
        if (!u_is_function(chart_get(u_at(self, 0), "onItemClick"))) {
          return zxv_undefined();
        }
      }
      return click ? zxv_call3(chart_get(u_at(self, 0), "onItemClick"), event, item,
                               slice)
                   : x_hover_change(u_at(self, 0), item);
    }
  }
  return click ? zxv_undefined() : x_hover_change(u_at(self, 0), zxv_null());
}

static zx_value click_slice(zx_value self, zx_value args) {
  return pick_slice(self, args, 1);
}

static zx_value move_slice(zx_value self, zx_value args) {
  return pick_slice(self, args, 0);
}

static zx_value leave_slice(zx_value props, zx_value args) {
  (void)args;
  return x_hover_change(props, zxv_null());
}

/* The slices of every series, drawn around the centers they hold. */
static zx_value draw_pies(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0), size = u_at(self, 2);
  const double width =
      x_number(props, "width", u_is_object(size) ? floor(u_num(size, "width")) : 300);
  const double height =
      x_number(props, "height", u_is_object(size) ? floor(u_num(size, "height")) : 150);
  /* The pie keeps five pixels of air on every side, unless it names less. */
  zx_value wanted = chart_get(props, "margin");
  const double all = zxv_is_number(wanted) ? zxv_as_number(wanted) : 0.0 / 0.0;
  const double left = all == all ? all : x_number(wanted, "left", 5);
  const double top = all == all ? all : x_number(wanted, "top", 5);
  const double right = all == all ? all : x_number(wanted, "right", 5);
  const double bottom = all == all ? all : x_number(wanted, "bottom", 5);
  const double drawing_w = width - left - right;
  const double drawing_h = height - top - bottom;
  const double available = fmin(drawing_w, drawing_h) / 2;
  const double turn = M_PI / 180;
  zx_value focus = chart_at(self, 3), current = chart_get(focus, "current");
  zx_value click = chart_get(props, "onItemClick");
  int hover = u_is_function(chart_get(props, "__setItemHover"));
  int interactive =
      hover || u_is_function(click) || !x_missing(chart_get(props, "__keyboard"));
  zx_value rings = interactive ? zxv_array() : zxv_undefined();
  XHighlight highlight = x_highlight(props, "pie");
  zx_value all_series = chart_get(props, "series"), roots = zxv_array(),
           names = zxv_array();
  for (size_t i = 0; i < chart_count(all_series); i++) {
    zx_value series = u_at(all_series, i), data = chart_get(series, "data");
    if (!zxv_is_array(data)) {
      chart_error("MUI X Charts: a pie series has no data");
    }
    const double cx =
        left + part_of(x_or(chart_get(series, "cx"), zxv_string("50%")), drawing_w);
    const double cy =
        top + part_of(x_or(chart_get(series, "cy"), zxv_string("50%")), drawing_h);
    const double outer = x_missing(chart_get(series, "outerRadius"))
                             ? available
                             : part_of(chart_get(series, "outerRadius"), available);
    const double inner =
        part_of(x_or(chart_get(series, "innerRadius"), zxv_number(0)), available);
    const double label_at =
        x_missing(chart_get(series, "arcLabelRadius"))
            ? (inner + outer) / 2
            : part_of(chart_get(series, "arcLabelRadius"), available);
    const double start = x_number(series, "startAngle", 0) * turn;
    const double end = x_number(series, "endAngle", 360) * turn;
    const double base_pad = fmax(0, x_number(series, "paddingAngle", 0) * turn);
    const double base_corner = x_number(series, "cornerRadius", 0);
    double padding = base_pad;
    zx_value series_id = x_series_id(series, i), slices = zxv_undefined();
    zx_value tip = chart_get(focus, "tipItem");
    double tip_row = zxv_equal(chart_get(tip, "seriesId"), series_id)
                         ? x_number(tip, "dataIndex", -1)
                         : -1;
    PieArc *angles =
        pie_angles(data, series_id, chart_get(props, "hiddenItems"),
                   chart_get(series, "sortingValues"), start, end, &padding);
    if (interactive) {
      slices = zxv_array();
      for (size_t j = 0; j < chart_count(data); j++) {
        if (!angles[j].hidden && fabs(angles[j].end - angles[j].start) > 1e-12) {
          u_push(slices, zxv_undefined());
        }
      }
      u_push(rings, zxv_record("id", series_id, "cx", zxv_number(cx), "cy",
                               zxv_number(cy), "slices", slices));
    }
    zx_value label = chart_get(series, "arcLabel");
    const int processed = u_is_function(click) || u_is_function(label) ||
                          (u_is(label, "formattedValue") &&
                           u_is_function(chart_get(series, "valueFormatter")));
    zx_value arcs = zxv_array(), texts = zxv_array();
    const double minimum = x_number(series, "arcLabelMinAngle", 0);
    double previous = start;
    for (size_t j = 0; j < chart_count(data); j++) {
      zx_value item = u_at(data, j);
      PieArc arc = angles[j];
      if (arc.hidden) {
        arc.rank = j;
        arc.start = arc.end = previous;
      }
      const double at = arc.start, to = arc.end, value = arc.value,
                   pad = arc.hidden ? 0 : padding;
      PiePath path;
      path.length = 0;
      const int state = x_emphasis(&highlight, i, j);
      double inside = inner, outside = outer, corner = base_corner, gap = base_pad;
      zx_value fill = slice_color(props, item, j);
      if (state != X_NORMAL) {
        zx_value own = chart_get(series, state == X_FADE ? "faded" : "highlighted");
        double extra = x_number(own, "additionalRadius",
                                state == X_FADE && x_missing(own) ? -5 : 0);
        inside = fmax(0, x_number(own, "innerRadius", inner));
        outside = fmax(0, x_number(own, "outerRadius", outer + extra));
        corner = x_number(own, "cornerRadius", corner);
        gap = fmax(0, x_number(own, "paddingAngle", base_pad / turn) * turn);
        fill = x_or(chart_get(own, "color"), fill);
      }
      write_arc(&path, at, to, inside, outside, gap, corner);
      zx_value drawn =
          zxv_record("cursor", zxv_string("unset"), "fill", fill, "filter",
                     zxv_string("none"), "stroke", zxv_string("#fff"), "stroke-width",
                     zxv_number(1), "stroke-linejoin", zxv_string("round"));
      x_emphasis_attrs(drawn, state, 0.3, 120);
      u_set(drawn, "className", zxv_string("MuiPieChart-arc"));
      u_set(drawn, "data-index", zxv_number(j));
      path.data[path.length] = 0;
      u_set(drawn, "d", zxv_string(path.data));
      int focused = !x_missing(current) && i == (size_t)u_int(current, 0) &&
                    j == (size_t)u_int(current, 1);
      if (processed || focused || tip_row == j) {
        item = slice_detail(series, series_id, item, j, fill, arc, pad);
      }
      if (tip_row == j) {
        u_set(focus, "tipSlice", item);
      }
      if (focused) {
        if (!x_missing(chart_get(focus, "visible")) && !arc.hidden) {
          zx_value ring = u_node("path", "MuiPieChart-focusIndicator", zxv_array());
          u_attr(ring, "d", u_get(drawn, "d"));
          u_attr(ring, "data-index", zxv_number(j));
          u_attr(ring, "stroke", zxv_string("currentColor"));
          u_attr(ring, "fill", zxv_string("transparent"));
          u_attr(ring, "stroke-width", zxv_number(3));
          u_attr(ring, "pointer-events", zxv_string("none"));
          ChartText offset = {zxv_undefined(), 0};
          chart_append(&offset, "translate(");
          chart_append_point(&offset, cx, ", ", cy);
          chart_append(&offset, ")");
          u_attr(ring, "transform", chart_finish(&offset));
          u_set(focus, "indicator", ring);
        }
        u_set(focus, "slice", item);
      }
      if (interactive && !arc.hidden && fabs(to - at) > 1e-12) {
        zx_value hit = processed
                           ? item
                           : zxv_record("dataIndex", zxv_number(j), "startAngle",
                                        zxv_number(at), "endAngle", zxv_number(to));
        u_number(hit, "cornerRadius", corner);
        u_number(hit, "paddingAngle", gap);
        u_number(hit, "innerRadius", inside);
        u_number(hit, "outerRadius", outside);
        u_set(hit, "isHighlighted", zxv_boolean(state == X_HIGHLIGHT));
        u_set(hit, "isFaded", zxv_boolean(state == X_FADE));
        zxv_set(slices, zxv_number(arc.hit_rank), hit);
        if (u_is_function(click)) {
          u_set(drawn, "cursor", zxv_string("pointer"));
        }
      }
      u_push(arcs, u_element(zxv_string("path"), drawn, zxv_array()));
      /* PiePlot keeps the series label radius even when a slice changes size. */
      const double middle = (at + to) / 2;
      zx_value text = zxv_record("x", zxv_number(label_at * sin(middle)), "y",
                                 zxv_number(-label_at * cos(middle)));
      x_emphasis_attrs(text, state, 1, 0);
      if (arc.hidden) {
        u_number(text, "fill-opacity", 0);
      }
      u_set(text, "className", zxv_string("MuiPieChart-arcLabel"));
      u_set(text, "text-anchor", zxv_string("middle"));
      u_set(text, "dominant-baseline", zxv_string("middle"));
      zx_value written = (to - at) * (180 / M_PI) < minimum ? zxv_undefined()
                         : !processed && u_is(label, "formattedValue")
                             ? pie_number(value)
                             : slice_label_text(series, item, value);
      u_push(texts, u_element(zxv_string("text"), text,
                              x_missing(written) ? zxv_array() : zxv_list(written)));
      previous = to;
    }
    free(angles);
    ChartText place = {zxv_undefined(), 0};
    chart_append(&place, "translate(");
    chart_append_point(&place, cx, ", ", cy);
    chart_append(&place, ")");
    zx_value group = u_node("g", "MuiPieChart-series", arcs);
    u_attr(group, "transform", chart_finish(&place));
    u_attr(group, "data-series", series_id);
    u_push(roots, group);
    ChartText spot = {zxv_undefined(), 0};
    chart_append(&spot, "translate(");
    chart_append_point(&spot, cx, ", ", cy);
    chart_append(&spot, ")");
    zx_value names_group = u_node("g", "MuiPieChart-seriesLabels", texts);
    u_attr(names_group, "transform", chart_finish(&spot));
    u_attr(names_group, "data-series", series_id);
    u_push(names, names_group);
  }
  zx_value nodes = zxv_list(u_node("g", "MuiPieChart-root", roots));
  for (size_t i = 0; i < u_length(names); i++) {
    u_push(nodes, u_at(names, i));
  }
  x_polar_overlay(props, nodes, left + drawing_w / 2, top + drawing_h / 2);
  zx_value svg = x_svg_layer(props, nodes);
  if (u_is_function(click) || !x_missing(chart_get(props, "__keyboard"))) {
    u_attr(svg, "onClick",
           zxv_bind(click_slice, zxv_list(props, rings, u_at(self, 1))));
  }
  if (hover) {
    zx_value move = zxv_bind(move_slice, zxv_list(props, rings, u_at(self, 1)));
    x_hover_events(props, svg, move, zxv_bind(leave_slice, props));
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, width, " ", height);
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", width);
  u_number(u_get(svg, "props"), "height", height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  return zxv_list(svg);
}

static zx_value pie_chart(zx_value hooks, zx_value args) {
  zx_value props = x_visibility(u_at(args, 0), hooks, "pie");
  props = x_hover(props, hooks, zxv_string("pie"));
  return x_chart_custom(props, hooks, zxv_string("pie"), draw_pies,
                        "MuiChartsWrapper-root MuiPieChart-wrapper", pie_legend, 1);
}

/* One component for every chart, so that each keeps its own id. */
static zx_value pie_chart_component;

zx_value x_pie_chart(zx_value props) {
  if (!zxv_truth(pie_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    pie_chart_component =
        zxv_call1(zxv_import("ziran/react", "component"), zxv_bind(pie_chart, hooks));
  }
  return zxv_call1(pie_chart_component, props);
}
