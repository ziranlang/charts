#include "x-stack.h"
#include "x-scatter-hit.h"

#include <math.h>
#include <stdlib.h>

/* ScatterChart of MUI X Charts: the marks of scattered points and bubbles. */

/* Keep callers' series and dataset untouched. A mapped series is shared by
 * the accessible description, domain calculation and marker pass. */
static zx_value with_field(zx_value source, const char *name, zx_value value) {
  zx_value result = zxv_object(), keys = zxv_keys(source);
  for (size_t i = 0; i < chart_count(keys); i++) {
    zx_value key = u_at(keys, i);
    zxv_set(result, key, zxv_get(source, key));
  }
  u_set(result, name, value);
  return result;
}

static zx_value scatter_data(zx_value dataset, zx_value keys, zx_value getter) {
  static const char *const fields[] = {"x", "y", "id", "z", "colorValue", "sizeValue"};
  zx_value columns[sizeof fields / sizeof fields[0]];
  const char *names[sizeof fields / sizeof fields[0]];
  size_t count = 0;
  if (!x_missing(keys)) {
    if (!zxv_is_string(chart_get(keys, "x")) || !zxv_is_string(chart_get(keys, "y"))) {
      chart_error("MUI X Charts: scatter datasetKeys requires x and y fields");
    }
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
      zx_value key = chart_get(keys, fields[i]);
      if (!u_is_undefined(key)) {
        names[count] = fields[i];
        columns[count++] = key;
      }
    }
  }
  const int callback = u_is_function(getter);
  zx_value data = zxv_array();
  for (size_t j = 0; j < chart_count(dataset); j++) {
    zx_value row = u_at(dataset, j);
    if (callback) {
      u_push(data, zxv_call3(getter, row, zxv_number(j), dataset));
    } else {
      zx_value point = zxv_object();
      for (size_t k = 0; k < count; k++) {
        u_set(point, names[k], zxv_get(row, columns[k]));
      }
      u_push(data, point);
    }
  }
  return data;
}

static zx_value scatter_props(zx_value props) {
  zx_value dataset = chart_get(props, "dataset"), series = chart_get(props, "series");
  zx_value mapped = zxv_undefined();
  for (size_t i = 0; i < chart_count(series); i++) {
    zx_value config = u_at(series, i), keys = chart_get(config, "datasetKeys");
    zx_value getter = chart_get(config, "valueGetter");
    if (!x_missing(keys) || u_is_function(getter)) {
      if (u_is_undefined(mapped)) {
        mapped = zxv_array();
        for (size_t j = 0; j < i; j++) {
          u_push(mapped, u_at(series, j));
        }
      }
      config = with_field(config, "data", scatter_data(dataset, keys, getter));
    }
    if (!u_is_undefined(mapped)) {
      u_push(mapped, config);
    }
  }
  return u_is_undefined(mapped) ? props : with_field(props, "series", mapped);
}

/* The value of one point of a series. */
static double point_value(zx_value point, const char *name) {
  zx_value value = chart_get(point, name);
  return zxv_is_number(value) ? zxv_as_number(value) : 0.0 / 0.0;
}

/* Include explicit axis data and valid coordinate pairs on their own axes.
 * A line-only trend series participates in the same domain as its samples. */
static void measure_points(XFrame *frame, zx_value all) {
  for (int side = 0; side < 2; side++) {
    size_t count = side ? frame->y_count : frame->x_count;
    for (size_t i = 0; i < count; i++) {
      XAxis *axis = side ? &frame->y[i] : &frame->x[i];
      for (size_t j = 0; j < chart_count(axis->data); j++) {
        zx_value value = u_at(axis->data, j);
        if (zxv_is_number(value)) {
          double number = zxv_as_number(value);
          x_extend(axis, number, number);
        }
      }
    }
  }
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    XAxis *xs = &frame->x[x_find_axis(frame, 0, chart_get(series, "xAxisId"))];
    XAxis *ys = &frame->y[x_find_axis(frame, 1, chart_get(series, "yAxisId"))];
    int hidden = x_series_hidden(frame->props, x_series_id(series, i));
    int include_x = !hidden || !u_is(chart_get(xs->config, "domainSeries"), "visible");
    int include_y = !hidden || !u_is(chart_get(ys->config, "domainSeries"), "visible");
    /* A hidden series can still set the domain of either axis. Only skip
     * its data when neither axis needs it. */
    if (!include_x && !include_y) {
      continue;
    }
    for (size_t j = 0; j < chart_count(data); j++) {
      zx_value point = u_at(data, j);
      double x = point_value(point, "x"), y = point_value(point, "y");
      if (u_is_finite(x) && u_is_finite(y) && (!xs->logarithmic || x > 0) &&
          (!ys->logarithmic || y > 0)) {
        if (include_x) {
          x_extend(xs, x, x);
        }
        if (include_y) {
          x_extend(ys, y, y);
        }
      }
    }
  }
}

/* The legend of a chart of scattered points: one round mark per series. */
static zx_value scatter_legend(zx_value props) {
  zx_value all = chart_get(props, "series"), items = zxv_array();
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), label = x_label(series, "legend");
    if (x_missing(label)) {
      continue;
    }
    zx_value class_name, color = x_color(props, series, i, &class_name);
    u_push(items,
           x_legend_entry(
               props, x_series_id(series, i), zxv_undefined(), u_length(items), label,
               x_or(chart_get(series, "labelMarkType"), zxv_string("circle")), color,
               class_name, 0));
  }
  return x_legend_list(props, items, 0);
}

/* What a screen reader says: the points of every series. */
static zx_value describe_scatters(zx_value props) {
  zx_value all = chart_get(props, "series");
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    zx_value label = x_label(series, "tooltip");
    if (!x_missing(label)) {
      chart_append(&text, text.length ? ". " : "");
      chart_append_value(&text, chart_display_text(label));
      chart_append(&text, ": ");
    } else if (text.length) {
      chart_append(&text, ". ");
    }
    chart_append_number(&text, (double)chart_count(data));
    chart_append(&text, chart_count(data) == 1 ? " point" : " points");
  }
  return chart_finish(&text);
}

typedef struct ScatterAxis {
  zx_value id, data;
  XMap colors, sizes;
} ScatterAxis;

static ScatterAxis *scatter_axis(ScatterAxis *axes, size_t count, zx_value id) {
  for (size_t i = 0; i < count; i++) {
    if (x_missing(id) || zxv_equal(axes[i].id, id)) {
      return &axes[i];
    }
  }
  return NULL;
}

/* An explicit axis column takes precedence over the point's own value. */
static zx_value scatter_map(ScatterAxis *axis, zx_value point, size_t index, int size) {
  const XMap *map = size ? &axis->sizes : &axis->colors;
  if (index < chart_count(axis->data)) {
    zx_value value = u_at(axis->data, index);
    if (!u_is_undefined(value)) {
      zx_value mapped = x_mapped(map, value);
      if (!x_missing(mapped)) {
        return mapped;
      }
    }
  }
  zx_value value = chart_get(point, size ? "sizeValue" : "colorValue");
  if (!size && x_missing(value)) {
    value = chart_get(point, "z");
  }
  return x_mapped(map, value);
}

static zx_value scatter_pick(zx_value self, zx_value event) {
  zx_value box = chart_bounds(u_at(self, 1));
  double x = u_num(event, "clientX") - u_num(box, "x"),
         y = u_num(event, "clientY") - u_num(box, "y");
  if (x < u_at_number(self, 3) - 1 || y < u_at_number(self, 4) - 1 ||
      x > u_at_number(self, 5) || y > u_at_number(self, 6)) {
    return zxv_null();
  }
  zx_value point = scatter_nearest(u_at(self, 2), x, y, u_at(self, 7));
  if (u_is_undefined(point)) {
    return zxv_null();
  }
  return zxv_record("type", zxv_string("scatter"), "seriesId", u_at(point, 3),
                    "dataIndex", u_at(point, 4));
}

static zx_value scatter_click(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), item = scatter_pick(self, event);
  if (!x_missing(item)) {
    return zxv_call2(chart_get(u_at(self, 0), "onItemClick"), event, item);
  }
  return zxv_undefined();
}

static int same_point(zx_value a, zx_value b) {
  return zxv_equal(chart_get(a, "seriesId"), chart_get(b, "seriesId")) &&
         zxv_equal(chart_get(a, "dataIndex"), chart_get(b, "dataIndex"));
}

static zx_value scatter_change(zx_value self, zx_value item) {
  zx_value props = u_at(self, 0), previous = chart_get(props, "__scatterHover");
  zx_value tip = chart_get(props, "onTooltipItemChange"),
           highlight = chart_get(props, "onHighlightChange");
  if (!same_point(previous, item)) {
    if (u_is_function(tip)) {
      zxv_call1(tip, item);
    }
    zxv_call1(chart_get(props, "__scatterSetHover"), item);
  }
  if (u_is_function(highlight) &&
      !same_point(chart_get(props, "highlightedItem"), item)) {
    zxv_call1(highlight, item);
  }
  return zxv_undefined();
}

static zx_value scatter_move(zx_value self, zx_value args) {
  return scatter_change(self, scatter_pick(self, u_at(args, 0)));
}

static zx_value scatter_leave(zx_value self, zx_value args) {
  (void)args;
  return scatter_change(self, zxv_null());
}

/* The marks of the scattered points of every series. */
static zx_value draw_scatters(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0);
  zx_value all = chart_get(props, "series");
  XFrame frame;
  if (!x_open_points(&frame, self, 0)) {
    return zxv_array();
  }
  /* The shared line frame defaults to categorical x positions. */
  if (!chart_count(chart_get(props, "xAxis"))) {
    frame.x[0].point = 0;
  }
  measure_points(&frame, all);
  x_scales(&frame);
  zx_value configs = chart_get(props, "zAxis");
  size_t z_count = chart_count(configs);
  ScatterAxis *axes_z = z_count ? chart_allocate(z_count, sizeof *axes_z) : NULL;
  for (size_t k = 0; k < z_count; k++) {
    zx_value config = u_at(configs, k);
    ScatterAxis *axis = &axes_z[k];
    axis->id = x_or(chart_get(config, "id"),
                    u_number_suffix(zxv_string("defaultized-z-axis-"), k, ""));
    axis->data = x_dataset(chart_get(props, "dataset"), config);
    axis->colors = x_map(chart_get(config, "colorMap"), axis->data, 0, config);
    axis->sizes = x_map(chart_get(config, "sizeMap"), axis->data, 1, config);
  }
  const zx_value click = chart_get(props, "onItemClick");
  const int direct = zxv_truth(chart_get(props, "disableHitArea"));
  const int hover = u_is_function(chart_get(props, "__scatterSetHover"));
  zx_value hits = zxv_undefined();
  if (hover || (u_is_function(click) && !direct)) {
    size_t count = 0;
    for (size_t i = 0; i < chart_count(all); i++) {
      count += chart_count(chart_get(u_at(all, i), "data"));
    }
    hits = scatter_hits(frame.width, frame.height, count);
  }
  int empty = 1;
  XHighlight highlight = x_highlight(props, "scatter");
  zx_value roots = zxv_array();
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i), data = chart_get(series, "data");
    if (x_series_hidden(props, x_series_id(series, i))) {
      empty &= !chart_count(data);
      continue;
    }
    const double size = x_number(series, "markerSize", 4);
    zx_value class_name, color = x_color(props, series, i, &class_name);
    XAxis *names = &frame.x[x_find_axis(&frame, 0, chart_get(series, "xAxisId"))];
    XAxis *values = &frame.y[x_find_axis(&frame, 1, chart_get(series, "yAxisId"))];
    zx_value getter = chart_get(series, "colorGetter");
    ScatterAxis *colors = NULL, *sizes = NULL;
    if (z_count) {
      colors = scatter_axis(
          axes_z, z_count,
          x_or(chart_get(series, "colorAxisId"), chart_get(series, "zAxisId")));
      sizes = scatter_axis(axes_z, z_count, chart_get(series, "sizeAxisId"));
    }
    const int line = zxv_truth(chart_get(series, "line"));
    int previous = 0, connected = 0;
    ChartText path = {zxv_undefined(), 0};
    zx_value marks = zxv_array();
    const size_t count = chart_count(data);
    const zx_value circle = zxv_string("circle"), cursor = zxv_string("unset");
    const zx_value series_id = x_series_id(series, i);
    const zx_value marker = zxv_string("MuiScatterChart-marker");
    const zx_value prefix = zxv_string("translate("), separator = zxv_string(", "),
                   end = zxv_string(")");
    for (size_t j = 0; j < count; j++) {
      zx_value point = u_at(data, j);
      const double x = point_value(point, "x"), y = point_value(point, "y");
      if (!u_is_finite(x) || !u_is_finite(y)) {
        previous = 0;
        continue;
      }
      const double along = x_place(names->scale, x);
      const double down = x_place(values->scale, y);
      if (!u_is_finite(along) || !u_is_finite(down)) {
        previous = 0;
        continue;
      }
      if (line) {
        chart_append(&path, previous ? "L" : "M");
        chart_append_point(&path, along, ",", down);
        connected |= previous;
        previous = 1;
      }
      double radius = x_number(point, "radius", size);
      if (sizes && sizes->sizes.count) {
        zx_value mapped = scatter_map(sizes, point, j, 1);
        if (zxv_is_number(mapped) && u_is_finite(zxv_as_number(mapped))) {
          radius = zxv_as_number(mapped);
        }
      }
      if (!u_is_undefined(hits) && along >= frame.left && along <= frame.right &&
          down >= frame.top && down <= frame.bottom) {
        scatter_add(hits, along, down, sizes && sizes->sizes.count ? radius : size,
                    series_id, j, i);
      }
      if (!u_is_finite(radius) || radius <= 0) {
        continue;
      }
      /* A transform always has two coordinates. Avoid building and reducing
       * a temporary array of path fragments for every marker. */
      zx_value place = zxv_concat(
          zxv_concat(zxv_concat(prefix, zxv_to_string(zxv_number(along))), separator),
          zxv_concat(zxv_to_string(zxv_number(down)), end));
      zx_value fill = zxv_undefined();
      if (colors && colors->colors.count) {
        fill = scatter_map(colors, point, j, 0);
      } else if (values->colors.count) {
        fill = x_mapped(&values->colors, zxv_number(y));
      } else if (names->colors.count) {
        fill = x_mapped(&names->colors, zxv_number(x));
      }
      if (!zxv_is_string(fill)) {
        fill = x_item_color(getter, color, point, j);
      }
      int state = x_emphasis(&highlight, i, j);
      if (state == X_HIGHLIGHT) {
        radius *= 1.2;
      }
      zx_value mark = zxv_record("cx", zxv_number(0), "cy", zxv_number(0), "r",
                                 zxv_number(radius), "cursor", cursor, "transform",
                                 place, "fill", fill, "className", marker);
      x_emphasis_attrs(mark, state, 0.3, 0);
      if (direct && u_is_function(click)) {
        x_item_click(mark, click, "scatter", series_id, j);
      }
      u_push(marks, u_element(circle, mark, zxv_array()));
    }
    if (connected) {
      zx_value stroke =
          zxv_record("stroke", color, "stroke-width", zxv_number(2), "fill",
                     zxv_string("none"), "d", chart_finish(&path));
      u_set(stroke, "className", zxv_string("MuiScatterChart-line"));
      zx_value children = zxv_list(u_element(zxv_string("path"), stroke, zxv_array()));
      for (size_t j = 0; j < chart_count(marks); j++) {
        u_push(children, u_at(marks, j));
      }
      marks = children;
    }
    empty &= !chart_count(marks);
    zx_value group = u_node("g", "MuiScatterChart-series", marks);
    u_attr(group, "data-series", series_id);
    u_push(roots, group);
  }
  /* The original draws its axes first, then the grid, then the marks. */
  zx_value plot = u_node("g", "", zxv_list(u_node("g", "MuiScatterChart-root", roots)));
  u_attr(plot, "data-drawing-container", zxv_string("true"));
  zx_value axes = x_axes(&frame), nodes = axes;
  u_push(nodes, x_grid(&frame));
  u_push(nodes, plot);
  zx_value overlay = x_overlay(&frame, empty);
  if (!u_is_undefined(overlay)) {
    u_push(nodes, overlay);
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, frame.width, " ", frame.height);
  x_gradients(&frame, nodes);
  for (size_t k = 0; k < z_count; k++) {
    x_z_gradient(&frame, nodes, axes_z[k].id, &axes_z[k].colors);
  }
  zx_value svg = x_svg_layer(props, nodes);
  if (!u_is_undefined(hits)) {
    zx_value captured = zxv_list(
        props, u_at(self, 1), hits, zxv_number(frame.left), zxv_number(frame.top),
        zxv_number(frame.right), zxv_number(frame.bottom),
        direct ? zxv_string("item") : chart_get(props, "hitAreaRadius"));
    if (!direct && u_is_function(click)) {
      u_attr(svg, "onClick", zxv_bind(scatter_click, captured));
    }
    if (hover) {
      zx_value move = zxv_bind(scatter_move, captured);
      u_attr(svg, "onPointerMove", move);
      u_attr(svg, "onPointerDown", move);
      u_attr(svg, "onPointerLeave", zxv_bind(scatter_leave, captured));
    }
  }
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", frame.width);
  u_number(u_get(svg, "props"), "height", frame.height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  free(axes_z);
  x_close(&frame);
  return zxv_list(svg);
}

static zx_value scatter_chart(zx_value hooks, zx_value args) {
  zx_value props = x_visibility(scatter_props(u_at(args, 0)), hooks, "scatter");
  zx_value state = zxv_call1(u_get(hooks, "state"), zxv_null());
  int interactive = u_is_function(chart_get(props, "onHighlightChange")) ||
                    u_is_function(chart_get(props, "onTooltipItemChange"));
  zx_value all = chart_get(props, "series");
  if (u_is_undefined(chart_get(props, "highlightedItem"))) {
    for (size_t i = 0; i < chart_count(all) && !interactive; i++) {
      interactive = !x_missing(chart_get(u_at(all, i), "highlightScope"));
    }
  }
  if (interactive) {
    props = with_field(props, "__scatterHover", u_at(state, 0));
    u_set(props, "__scatterSetHover", u_at(state, 1));
    if (u_is_undefined(chart_get(props, "highlightedItem"))) {
      u_set(props, "highlightedItem", u_at(state, 0));
    }
  }
  return x_chart_custom(props, hooks, describe_scatters(props), draw_scatters,
                        "MuiChartsWrapper-root MuiScatterChart-wrapper", scatter_legend,
                        0);
}

/* One component for every chart, so that each keeps its own id. */
static zx_value scatter_chart_component;

zx_value x_scatter_chart(zx_value props) {
  if (!zxv_truth(scatter_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    scatter_chart_component = zxv_call1(zxv_import("ziran/react", "component"),
                                        zxv_bind(scatter_chart, hooks));
  }
  return zxv_call1(scatter_chart_component, props);
}
