#include "x-stack.h"
#include "x-order.h"

#include <math.h>
#include <stdlib.h>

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
  size_t rank;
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
  const double span = fmin(2 * M_PI, end - start);
  *pad = visible ? fmin(*pad, span / visible) : 0;
  const double share = total ? (span - visible * *pad) / total : 0;
  double at = start;
  size_t rank = 0;
  for (size_t k = 0; k < (sorted ? visible : n); k++) {
    PieArc *arc = &arcs[sorted ? order[k] : k];
    if (arc->hidden) {
      continue;
    }
    arc->rank = rank++;
    arc->start = at;
    at = at + fmax(0, arc->value) * share + *pad;
    arc->end = at;
  }
  free(order);
  return arcs;
}

static zx_value pie_number(double value) {
  return floor(value) == value ? x_tick_text(value, 0, 1, 1)
                               : zxv_to_string(zxv_number(value));
}

/* A color of one slice: its own, the series', the chart's list, or the usual
 * ones of the original by the place of the slice. */
static zx_value slice_color(zx_value props, zx_value series, zx_value item,
                            size_t index) {
  zx_value class_name, own = chart_get(item, "color");
  if (!x_missing(own)) {
    return own;
  }
  zx_value series_color = chart_get(series, "color");
  if (!x_missing(series_color)) {
    return series_color;
  }
  return x_color(props, series, index, &class_name);
}

/* The rounding of the paths of d3, which count to three decimals and write
 * the numbers the original writes. */
static double rounded(double value) {
  return value < 0 ? -floor(-value * 1000 + 0.5) / 1000
                   : floor(value * 1000 + 0.5) / 1000;
}

/* One point of an arc, which d3 counts from the top, clockwise. */
static void write_point(ChartText *path, double radius, double angle) {
  chart_append_number(path, rounded(radius * sin(angle)));
  chart_append(path, ",");
  chart_append_number(path, rounded(-radius * cos(angle)));
}

/* The flags of an arc: its two radii, its turn of a whole circle, and the
 * side it draws on. */
static void write_arc_head(ChartText *path, double radius, int wide, int sweep) {
  chart_append_number(path, rounded(radius));
  chart_append(path, ",");
  chart_append_number(path, rounded(radius));
  chart_append(path, ",0,");
  chart_append_number(path, wide);
  chart_append(path, ",");
  chart_append_number(path, sweep);
  chart_append(path, ",");
}

/* One arc of a pie or a ring, which d3 draws between its ends. */
static void write_arc(ChartText *path, double start, double end, double inner,
                      double outer) {
  const double whole = 2 * M_PI, span = end - start;
  if (outer < 0 || inner < 0 || span < 0) {
    return;
  }
  if (span >= whole - 1e-12) {
    /* A whole circle, which the original draws in two halves, and a ring
     * holds one of the other way around. */
    chart_append(path, "M");
    write_point(path, outer, start);
    chart_append(path, "A");
    write_arc_head(path, outer, 1, 1);
    write_point(path, outer, start + M_PI);
    chart_append(path, "A");
    write_arc_head(path, outer, 1, 1);
    write_point(path, outer, start);
    if (inner > 0) {
      chart_append(path, "M");
      write_point(path, inner, start);
      chart_append(path, "A");
      write_arc_head(path, inner, 1, 0);
      write_point(path, inner, start + M_PI);
      chart_append(path, "A");
      write_arc_head(path, inner, 1, 0);
      write_point(path, inner, start);
    }
    chart_append(path, "Z");
    return;
  }
  if (span <= 1e-12) {
    chart_append(path, "M");
    write_point(path, outer, start);
    chart_append(path, "L");
    write_point(path, inner, start);
    chart_append(path, "Z");
    return;
  }
  const int wide = span >= M_PI;
  chart_append(path, "M");
  write_point(path, outer, start);
  chart_append(path, "A");
  write_arc_head(path, outer, wide, 1);
  write_point(path, outer, end);
  if (inner > 0) {
    chart_append(path, "L");
    write_point(path, inner, end);
    chart_append(path, "A");
    write_arc_head(path, inner, wide, 0);
    write_point(path, inner, start);
  } else {
    chart_append(path, "L0,0");
  }
  chart_append(path, "Z");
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

/* What a screen reader says: the values with their labels. */
static zx_value describe_pies(zx_value props) {
  zx_value all = chart_get(props, "series");
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value data = chart_get(u_at(all, i), "data");
    for (size_t j = 0; j < chart_count(data); j++) {
      zx_value item = u_at(data, j), label = chart_get(item, "label");
      chart_append(&text, text.length ? ". " : "");
      if (!x_missing(label)) {
        chart_append_value(&text, chart_display_text(label));
        chart_append(&text, ": ");
      }
      chart_append_value(&text, chart_display_text(zxv_number(slice_value(item))));
    }
  }
  return chart_finish(&text);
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
      u_push(items,
             x_legend_entry(props, series_id, zxv_number(j), u_length(items), label,
                            x_or(type, x_or(chart_get(series, "labelMarkType"),
                                            zxv_string("circle"))),
                            slice_color(props, series, item, j), zxv_string(""),
                            rows && rows[j]));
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

/* SVG path bounds overlap across rings. Test the painted sectors from front
 * to back so a hole or a gap never takes a click from a slice below it. */
static zx_value click_slice(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), rings = u_at(self, 1),
           box = chart_bounds(u_at(self, 2));
  const double x = u_num(event, "clientX") - u_num(box, "x");
  const double y = u_num(event, "clientY") - u_num(box, "y");
  for (size_t i = u_length(rings); i > 0; i--) {
    zx_value ring = u_at(rings, i - 1);
    const double dx = x - u_num(ring, "cx"), dy = y - u_num(ring, "cy");
    const double distance = sqrt(dx * dx + dy * dy);
    const double angle = atan2(dx, -dy);
    zx_value slices = u_get(ring, "slices");
    for (size_t j = u_length(slices); j > 0; j--) {
      zx_value slice = u_at(slices, j - 1);
      if (distance < u_num(slice, "innerRadius") ||
          distance > u_num(slice, "outerRadius")) {
        continue;
      }
      const double pad = u_num(slice, "padAngle") / 2;
      const double start = u_num(slice, "startAngle") + pad;
      const double span = u_num(slice, "endAngle") - pad - start;
      double delta = angle - start;
      delta -= floor(delta / (2 * M_PI)) * (2 * M_PI);
      if (span > 0 && delta <= span) {
        zx_value item = zxv_record("type", zxv_string("pie"), "seriesId",
                                   u_get(ring, "id"), "dataIndex", zxv_number(j - 1));
        return zxv_call3(u_at(self, 0), event, item, slice);
      }
    }
  }
  return zxv_undefined();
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
  zx_value click = chart_get(props, "onItemClick");
  zx_value rings = u_is_function(click) ? zxv_array() : zxv_undefined();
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
    double padding = x_number(series, "paddingAngle", 0) * turn;
    zx_value series_id = x_series_id(series, i), slices = zxv_undefined();
    PieArc *angles =
        pie_angles(data, series_id, chart_get(props, "hiddenItems"),
                   chart_get(series, "sortingValues"), start, end, &padding);
    if (u_is_function(click)) {
      slices = zxv_array();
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
      ChartText path = {zxv_undefined(), 0};
      const int state = x_emphasis(&highlight, i, j);
      double inside = inner, outside = outer;
      zx_value fill = slice_color(props, series, item, j);
      if (state != X_NORMAL) {
        zx_value own = chart_get(series, state == X_FADE ? "faded" : "highlighted");
        double extra = x_number(own, "additionalRadius",
                                state == X_FADE && x_missing(own) ? -5 : 0);
        inside = fmax(0, x_number(own, "innerRadius", inner));
        outside = fmax(0, x_number(own, "outerRadius", outer + extra));
        fill = x_or(chart_get(own, "color"), fill);
      }
      write_arc(&path, at + pad / 2, to - pad / 2, inside, outside);
      zx_value drawn =
          zxv_record("cursor", zxv_string("unset"), "fill", fill, "filter",
                     zxv_string("none"), "stroke", zxv_string("#fff"), "stroke-width",
                     zxv_number(1), "stroke-linejoin", zxv_string("round"));
      x_emphasis_attrs(drawn, state, 0.3, 120);
      u_set(drawn, "className", zxv_string("MuiPieChart-arc"));
      u_set(drawn, "data-index", zxv_number(j));
      u_set(drawn, "d", chart_finish(&path));
      if (processed) {
        item = slice_detail(series, series_id, item, j, fill, arc, pad);
      }
      if (u_is_function(click)) {
        u_number(item, "innerRadius", inside);
        u_number(item, "outerRadius", outside);
        u_set(item, "isHighlighted", zxv_boolean(state == X_HIGHLIGHT));
        u_set(item, "isFaded", zxv_boolean(state == X_FADE));
        u_push(slices, item);
        u_set(drawn, "cursor", zxv_string("pointer"));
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
  if (u_is_function(click)) {
    u_attr(svg, "onClick",
           zxv_bind(click_slice, zxv_list(click, rings, u_at(self, 1))));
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
  zx_value props = u_at(args, 0);
  zx_value initial =
      zxv_call1(u_get(hooks, "state"), chart_get(props, "initialHiddenItems"));
  if (x_missing(chart_get(props, "hiddenItems")) && chart_count(u_at(initial, 0))) {
    zx_value own = zxv_object(), keys = zxv_keys(props);
    for (size_t i = 0; i < chart_count(keys); i++) {
      zx_value key = u_at(keys, i);
      zxv_set(own, key, zxv_get(props, key));
    }
    u_set(own, "hiddenItems", u_at(initial, 0));
    props = own;
  }
  return x_chart_custom(props, hooks, describe_pies(props), draw_pies,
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
