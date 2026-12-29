#include "x-stack.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* RadarChart of MUI X Charts: one value axis per metric around a circle. */

/* The colors of the theme of the original, which its light palette gives. */
#define RADAR_PRIMARY "rgba(0, 0, 0, 0.87)"
#define RADAR_SECONDARY "rgba(0, 0, 0, 0.6)"

/* A whole turn and the slice of it that keeps the first and last name apart,
 * which the original forgives by a thousandth. */
#define RADAR_CIRCLE (2 * M_PI)
#define RADAR_EPSILON 0.001

/* The bands of the grid, which a fraction keeps its whole part of, and a
 * number below one draws none of. Anything else has no bands to draw. */
static size_t band_count(double divisions) {
  if (divisions != divisions || divisions > 2000 || divisions < -2000) {
    chart_error("MUI X Charts: divisions must be a number of bands the chart can hold");
  }
  return divisions >= 1 ? (size_t)divisions : 0;
}

/* The margins of a radar, which the original keeps wider than the other charts. */
static double radar_margin(zx_value props, const char *side) {
  zx_value given = chart_get(props, "margin");
  const double usual = !strcmp(side, "top") || !strcmp(side, "bottom") ? 30 : 50;
  return zxv_is_number(given) ? zxv_as_number(given) : x_number(given, side, usual);
}

/* The name of one metric, which a plain string or a record holds. */
static zx_value metric_name(zx_value metric) {
  return x_or(zxv_is_string(metric) ? metric : chart_get(metric, "name"),
              zxv_string(""));
}

/* The value of one point of a series, which the scales of the original turn
 * into a number, where nothing becomes zero. */
static double point_value(zx_value value) {
  if (zxv_is_number(value)) {
    return zxv_as_number(value);
  }
  return u_is_null(value) ? 0 : 0.0 / 0.0;
}

/* The ends of the scale of one metric: its own, or those of the series, wider
 * up to round ones unless the metric names its own top. */
static XScale metric_scale(zx_value metric, zx_value radar, zx_value props,
                           size_t index, double radius) {
  double low = x_number(metric, "min", 0), high = 0.0 / 0.0;
  zx_value top = chart_get(metric, "max");
  if (x_missing(top)) {
    top = chart_get(radar, "max");
  }
  if (!x_missing(top)) {
    high = zxv_as_number(top);
  } else {
    /* The greatest value of the series on this metric. */
    high = -CHART_INFINITY;
    zx_value all = chart_get(props, "series");
    for (size_t i = 0; i < chart_count(all); i++) {
      zx_value data = chart_get(u_at(all, i), "data");
      if (index < chart_count(data)) {
        const double value = point_value(u_at(data, index));
        if (value == value && value > high) {
          high = value;
        }
      }
    }
    if (u_is_finite(low) && u_is_finite(high)) {
      /* The original widens with at least two ticks in mind. */
      x_nice(&low, &high, chart_max(2, floor(radius / 50)));
    }
  }
  if (high < low) {
    high = low;
  }
  return x_linear(low, high, 0, radius);
}

/* The color that the stripes of one band take. */
static zx_value stripe_fill(zx_value stripe_color, size_t band) {
  if (u_is_function(stripe_color)) {
    return x_or(zxv_call1(stripe_color, zxv_number((double)band)), zxv_string("none"));
  }
  return zxv_string(band % 2 ? RADAR_SECONDARY : "none");
}

/* One ring of the round stripes, which two arcs hold. */
static void write_ring(ChartText *path, double cx, double cy, double radius) {
  chart_append(path, "M ");
  chart_append_point(path, cx - radius, " ", cy);
  chart_append(path, "A");
  chart_append_point(path, radius, " ", radius);
  chart_append(path, " 0 1 0 ");
  chart_append_point(path, cx + radius, " ", cy);
  chart_append(path, "A");
  chart_append_point(path, radius, " ", radius);
  chart_append(path, " 0 1 0 ");
  chart_append_point(path, cx - radius, " ", cy);
  chart_append(path, "Z");
}

/* One stripe of the grid: a ring path, or the band between two rings. */
static zx_value stripe(zx_value stripe_color, size_t band, int round, double cx,
                       double cy, double radius, zx_value corners, double divisions) {
  ChartText path = {zxv_undefined(), 0};
  if (round) {
    write_ring(&path, cx, cy, radius * (double)(band + 1) / divisions);
    write_ring(&path, cx, cy, radius * (double)band / divisions);
  } else {
    /* The corners of the outer ring, then those of the inner one backwards. */
    const double outer = (double)(band + 1) / divisions,
                 inner = (double)band / divisions;
    chart_append(&path, "M ");
    for (int ring = 0; ring < 2; ring++) {
      const double ratio = ring ? inner : outer;
      if (ring) {
        chart_append(&path, " L ");
      }
      for (size_t step = 0; step <= chart_count(corners); step++) {
        if (step) {
          chart_append(&path, " L ");
        }
        /* The ring closes at its first corner, which the way back visits
         * first and the way in meets again at its end. */
        const size_t at = ring ? (chart_count(corners) - step) % chart_count(corners)
                               : step % chart_count(corners);
        zx_value corner = u_at(corners, at);
        chart_append_point(&path, cx * (1 - ratio) + ratio * u_at_number(corner, 0),
                           " ", cy * (1 - ratio) + ratio * u_at_number(corner, 1));
      }
    }
    chart_append(&path, " Z");
  }
  zx_value drawn = zxv_record("d", chart_finish(&path));
  /* The sharp stripes keep a stroke of none; the round ones name none. */
  if (!round) {
    u_set(drawn, "stroke", zxv_string("none"));
  }
  u_set(drawn, "fill", stripe_fill(stripe_color, band));
  u_set(drawn, "fill-opacity", zxv_number(0.1));
  if (round) {
    u_set(drawn, "fill-rule", zxv_string("evenodd"));
  }
  u_set(drawn, "className", zxv_string("MuiRadarChart-gridStripe"));
  return u_element(zxv_string("path"), drawn, zxv_array());
}

/* A path from the center to one corner of the grid. */
static zx_value grid_radial(ChartText *path) {
  zx_value drawn = zxv_record("stroke", zxv_string(RADAR_PRIMARY));
  u_set(drawn, "stroke-width", zxv_number(1));
  u_set(drawn, "stroke-opacity", zxv_number(0.3));
  u_set(drawn, "fill", zxv_string("none"));
  u_set(drawn, "d", chart_finish(path));
  u_set(drawn, "className", zxv_string("MuiRadarChart-gridRadial"));
  return u_element(zxv_string("path"), drawn, zxv_array());
}

/* One divider between the bands: a ring, or the corners of a smaller radar. */
static zx_value grid_divider(int round, double cx, double cy, double radius,
                             double ratio, zx_value corners) {
  zx_value drawn;
  if (round) {
    drawn = zxv_record("cx", zxv_number(cx), "cy", zxv_number(cy), "r",
                       zxv_number(radius * ratio));
  } else {
    ChartText path = {zxv_undefined(), 0};
    chart_append(&path, "M ");
    for (size_t i = 0; i < chart_count(corners); i++) {
      zx_value corner = u_at(corners, i);
      if (i) {
        chart_append(&path, " L ");
      }
      chart_append_point(&path, cx * (1 - ratio) + ratio * u_at_number(corner, 0), " ",
                         cy * (1 - ratio) + ratio * u_at_number(corner, 1));
    }
    chart_append(&path, " Z");
    drawn = zxv_record("d", chart_finish(&path));
  }
  u_set(drawn, "stroke", zxv_string(RADAR_PRIMARY));
  u_set(drawn, "stroke-width", zxv_number(1));
  u_set(drawn, "stroke-opacity", zxv_number(0.3));
  u_set(drawn, "fill", zxv_string("none"));
  u_set(drawn, "className", zxv_string("MuiRadarChart-gridDivider"));
  return u_element(round ? zxv_string("circle") : zxv_string("path"), drawn,
                   zxv_array());
}

/* Where a text of the names stands, which follows the angle of its corner. */
static const char *label_anchor(double angle) {
  angle = fmod(fmod(angle, 360) + 360, 360);
  return angle <= 30 || angle >= 330 || (angle >= 150 && angle <= 210) ? "middle"
         : angle <= 180                                                ? "end"
                                                                       : "start";
}

static const char *label_baseline(double angle) {
  angle = fmod(fmod(angle, 360) + 360, 360);
  return angle <= 30 || angle >= 330    ? "hanging"
         : angle >= 150 && angle <= 210 ? "auto"
                                        : "central";
}

/* Spokes wrap around the starting angle. Area clicks additionally need
 * the topmost polygon, while axis clicks also work outside the polygons. */
static size_t radar_row(zx_value self, double dx, double dy) {
  const double turns = (atan2(dx, -dy) - u_at_number(self, 5)) / RADAR_CIRCLE;
  const size_t count = (size_t)u_at_number(self, 6);
  return (size_t)floor((turns - floor(turns)) * count + 0.5) % count;
}

static zx_value radar_series_at(zx_value polygons, double dx, double dy) {
  for (size_t i = chart_count(polygons); i; i--) {
    zx_value polygon = u_at(polygons, i - 1);
    if (x_path_hit(u_at(polygon, 1), dx, dy, 1, 0.5)) {
      return u_at(polygon, 0);
    }
  }
  return zxv_undefined();
}

static zx_value radar_point(zx_value self, zx_value args, int axis, int hover) {
  zx_value event = u_at(args, 0), box = chart_bounds(u_at(self, 2)),
           props = u_at(self, 0);
  double dx = u_num(event, "clientX") - x_number(box, "x", 0) - u_at_number(self, 3);
  double dy = u_num(event, "clientY") - x_number(box, "y", 0) - u_at_number(self, 4);
  if (axis) {
    size_t row = radar_row(self, dx, dy);
    if (dx * dx + dy * dy <= u_at_number(self, 7) * u_at_number(self, 7)) {
      x_focus_select(props, radar_series_at(u_at(self, 1), dx, dy), row);
    }
    return u_is_function(chart_get(props, "onAxisClick"))
               ? x_radar_axis(props, event, row)
               : zxv_undefined();
  }
  if (hover && u_is_function(chart_get(props, "__setRadarRow"))) {
    size_t row = radar_row(self, dx, dy);
    if (x_number(props, "__radarRow", -1) != row) {
      zxv_call1(chart_get(props, "__setRadarRow"), zxv_number(row));
    }
    if (!u_is_function(chart_get(props, "__setItemHover"))) {
      return zxv_undefined();
    }
  }
  zx_value id = radar_series_at(u_at(self, 1), dx, dy);
  if (x_missing(id)) {
    return hover ? x_hover_change(props, zxv_null()) : zxv_undefined();
  }
  zx_value item = zxv_record("type", zxv_string("radar"), "seriesId", id);
  if (hover) {
    return x_hover_change(props, item);
  }
  u_number(item, "dataIndex", radar_row(self, dx, dy));
  return zxv_call2(chart_get(props, "onAreaClick"), event, item);
}

static zx_value click_radar_area(zx_value self, zx_value args) {
  return radar_point(self, args, 0, 0);
}

static zx_value click_radar_axis(zx_value self, zx_value args) {
  return radar_point(self, args, 1, 0);
}

static zx_value radar_move(zx_value self, zx_value args) {
  return radar_point(self, args, 0, 1);
}

static zx_value radar_leave(zx_value props, zx_value args) {
  (void)args;
  if (!x_missing(chart_get(props, "__radarRow"))) {
    zxv_call1(chart_get(props, "__setRadarRow"), zxv_null());
  }
  return x_hover_change(props, zxv_null());
}

/* The grid, the names of the metrics and the areas of every series. */
static zx_value draw_radars(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0), size = u_at(self, 2);
  const double width =
      x_number(props, "width", u_is_object(size) ? floor(u_num(size, "width")) : 300);
  const double height =
      x_number(props, "height", u_is_object(size) ? floor(u_num(size, "height")) : 150);
  const double left = radar_margin(props, "left"), top = radar_margin(props, "top"),
               right = width - radar_margin(props, "right"),
               bottom = height - radar_margin(props, "bottom");
  const double cx = left + (right - left) / 2, cy = top + (bottom - top) / 2;
  const double radius = fmin(bottom - top, right - left) / 2;
  const double turn = M_PI / 180;
  zx_value radar = chart_get(props, "radar"), metrics = chart_get(radar, "metrics");
  const size_t count = chart_count(metrics);
  const int round = u_is(chart_get(props, "shape"), "circular");
  const double divisions = x_number(props, "divisions", 5);
  const size_t bands = band_count(divisions);
  zx_value stripes = chart_get(props, "stripeColor");
  /* The angles of the metrics, which share the turn from its start. A whole
   * turn leaves the slice before its start empty, so that its first and last
   * names stand apart. */
  const double start = x_number(radar, "startAngle", 0) * turn;
  double from = start, to = start + RADAR_CIRCLE;
  zx_value names = zxv_array();
  for (size_t i = 0; i < count; i++) {
    u_push(names, metric_name(u_at(metrics, i)));
  }
  XScale angles = {0};
  if (count) {
    if (to - from >= RADAR_CIRCLE - RADAR_EPSILON) {
      to -= (to - from) / (double)count;
    }
    angles = x_points(names, from, to, 0);
  }
  /* The corners of the grid, the scale of every metric and the name that
   * stands outside its corner. */
  const double gap = x_number(radar, "labelGap", 10);
  zx_value corners = zxv_array(), labels = zxv_array();
  XScale *scales = chart_allocate(count ? count : 1, sizeof *scales);
  for (size_t i = 0; i < count; i++) {
    zx_value metric = u_at(metrics, i);
    const double angle = x_band_place(angles, u_at(names, i));
    scales[i] = metric_scale(metric, radar, props, i, radius);
    zx_value corner = zxv_array();
    u_push(corner, zxv_number(cx + radius * sin(angle)));
    u_push(corner, zxv_number(cy - radius * cos(angle)));
    u_push(corners, corner);
    /* The name of the metric, outside its corner, away from the center. */
    zx_value written = metric_name(metric),
             formatter = chart_get(radar, "labelFormatter");
    if (u_is_function(formatter)) {
      written = x_or(
          zxv_call2(formatter, written, zxv_record("location", zxv_string("tick"))),
          written);
    }
    const double named = 180 + angle * 180 / M_PI;
    XText style = {
        12, 400, 0, label_anchor(named), label_baseline(named), NULL, zxv_undefined()};
    u_push(labels, x_text(style, written, cx + (radius + gap) * sin(angle),
                          cy - (radius + gap) * cos(angle)));
  }
  zx_value nodes = zxv_array();
  /* The stripes come first, then the spokes and rings of the grid, the names
   * and the series. Without a metric the grid of the original stays away. */
  if (count) {
    if (!u_is_null(stripes)) {
      for (size_t band = 0; band < bands; band++) {
        u_push(nodes, stripe(stripes, band, round, cx, cy, radius, corners, divisions));
      }
    }
    for (size_t i = 0; i < count; i++) {
      zx_value corner = u_at(corners, i);
      ChartText path = {zxv_undefined(), 0};
      chart_append(&path, "M ");
      chart_append_point(&path, cx, " ", cy);
      chart_append(&path, " L ");
      chart_append_point(&path, u_at_number(corner, 0), " ", u_at_number(corner, 1));
      u_push(nodes, grid_radial(&path));
    }
    for (size_t band = 1; band <= bands; band++) {
      u_push(nodes,
             grid_divider(round, cx, cy, radius, (double)band / divisions, corners));
    }
  }
  for (size_t i = 0; i < u_length(labels); i++) {
    u_push(nodes, u_at(labels, i));
  }
  /* The area of every series, and its marks on top of it. */
  zx_value all = chart_get(props, "series"), areas = zxv_array(), marks = zxv_array();
  XHighlight highlight = x_highlight(props, "radar");
  int area_click = count && u_is_function(chart_get(props, "onAreaClick"));
  zx_value focus = chart_get(props, "__keyboard"),
           visible = chart_get(focus, "visible");
  int focus_series = x_missing(visible) ? -1 : u_int(visible, 0),
      focus_row = x_missing(visible) ? -1 : u_int(visible, 1);
  int axis_click =
      count && (u_is_function(chart_get(props, "onAxisClick")) || !x_missing(focus));
  int hover = count && u_is_function(chart_get(props, "__setItemHover"));
  zx_value polygons =
      (area_click || hover || (!x_missing(focus) && chart_count(all) > 1))
          ? zxv_array()
          : zxv_undefined();
  zx_value interaction = zxv_undefined(), handler = zxv_undefined();
  int follow = count && u_is_function(chart_get(props, "__setRadarRow"));
  if (area_click || hover || axis_click || follow) {
    interaction =
        zxv_list(props, polygons, u_at(self, 1), zxv_number(cx), zxv_number(cy),
                 zxv_number(start), zxv_number(count), zxv_number(radius));
    if (area_click) {
      handler = zxv_bind(click_radar_area, interaction);
    }
  }
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    if (x_series_hidden(props, x_series_id(series, i))) {
      continue;
    }
    zx_value class_name, color = x_color(props, series, i, &class_name);
    zx_value getter = chart_get(series, "colorGetter");
    int state = x_emphasis(&highlight, i, -1);
    const int filled = zxv_truth(chart_get(series, "fillArea"));
    ChartText path = {zxv_undefined(), 0};
    chart_append(&path, "M ");
    int any = 0;
    zx_value click = chart_get(props, "onMarkClick"),
             series_id = x_series_id(series, i);
    zx_value dots = zxv_array(),
             polygon = u_is_undefined(polygons) ? zxv_undefined() : zxv_array();
    for (size_t j = 0; j < count && j < chart_count(data); j++) {
      const double value = point_value(u_at(data, j));
      if (value != value) {
        continue;
      }
      const double angle = x_band_place(angles, u_at(names, j));
      const double r = x_place(scales[j], value);
      if (any) {
        chart_append(&path, "L");
      }
      const double dx = r * sin(angle), dy = -r * cos(angle);
      if ((int)i == focus_series && (int)j == focus_row) {
        x_focus_rect(focus, cx + dx - 6, cy + dy - 6, 12, 12);
      }
      chart_append_point(&path, cx + dx, " ", cy + dy);
      if (!u_is_undefined(polygons)) {
        u_push(polygon, zxv_number(dx));
        u_push(polygon, zxv_number(dy));
      }
      any = 1;
      if (zxv_truth(chart_get(series, "hideMark"))) {
        continue;
      }
      zx_value ink = x_item_color(getter, color, zxv_number(value), j);
      zx_value dot = zxv_record("cx", zxv_number(cx + dx), "cy", zxv_number(cy + dy),
                                "r", zxv_number(3), "fill", ink, "stroke", ink);
      x_emphasis_attrs(dot, state, filled ? 0.5 : 1, 0);
      u_set(dot, "className", zxv_string("MuiRadarChart-seriesMark"));
      u_set(dot, "cursor", zxv_string("unset"));
      if (u_is_function(click)) {
        x_item_click(dot, click, "radar", series_id, j);
      }
      u_push(dots, u_element(zxv_string("circle"), dot, zxv_array()));
    }
    chart_append(&path, " Z");
    zx_value drawn =
        zxv_record("fill", filled ? color : zxv_string("transparent"), "stroke", color);
    u_set(drawn, "d", chart_finish(&path));
    u_set(drawn, "className", zxv_string("MuiRadarChart-seriesArea"));
    x_emphasis_attrs(drawn, state, 1, 0);
    u_number(drawn, "stroke-opacity", state == X_FADE ? 0.5 : 1);
    u_number(drawn, "fill-opacity",
             state == X_HIGHLIGHT ? 0.4
             : state == X_FADE    ? 0.1
                                  : 0.2);
    u_number(drawn, "stroke-width", !filled && state == X_HIGHLIGHT ? 2 : 1);
    if (!u_is_undefined(polygons)) {
      u_push(polygons, zxv_list(series_id, polygon));
    }
    if (area_click) {
      u_set(drawn, "onClick", handler);
      u_set(drawn, "cursor", zxv_string("pointer"));
    } else {
      u_set(drawn, "cursor", zxv_string("unset"));
    }
    u_set(drawn, "data-series", series_id);
    u_push(areas, u_element(zxv_string("path"), drawn, zxv_array()));
    zx_value group = u_node("g", "", dots);
    u_attr(group, "data-series", series_id);
    u_push(marks, group);
  }
  for (size_t i = 0; i < u_length(areas); i++) {
    u_push(nodes, u_at(areas, i));
  }
  for (size_t i = 0; i < u_length(marks); i++) {
    u_push(nodes, u_at(marks, i));
  }
  free(scales);
  x_polar_overlay(props, nodes, cx, cy);
  zx_value svg = x_svg_layer(props, nodes);
  if (axis_click) {
    u_attr(svg, "onClick", zxv_bind(click_radar_axis, interaction));
  }
  if (hover || follow) {
    zx_value move = zxv_bind(radar_move, interaction);
    x_hover_events(props, svg, move, zxv_bind(radar_leave, props));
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

static zx_value radar_chart(zx_value hooks, zx_value args) {
  zx_value props = x_visibility(u_at(args, 0), hooks, "radar");
  props = x_hover(props, hooks, zxv_string("radar"));
  return x_chart(props, hooks, zxv_string("radar"), draw_radars,
                 "MuiChartsWrapper-root MuiRadarChart-wrapper");
}

/* One component for every chart, so that each keeps its own id. */
static zx_value radar_chart_component;

zx_value x_radar_chart(zx_value props) {
  if (!zxv_truth(radar_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    radar_chart_component =
        zxv_call1(zxv_import("ziran/react", "component"), zxv_bind(radar_chart, hooks));
  }
  return zxv_call1(radar_chart_component, props);
}
