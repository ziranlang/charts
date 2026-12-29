#ifndef ZIRAN_CHARTS_X_TOOLTIP_H
#define ZIRAN_CHARTS_X_TOOLTIP_H

#include "x-order.h"

static zx_value tip_node(zx_value classes, const char *tag, const char *part,
                         zx_value children) {
  zx_value node = u_node(tag, "", children);
  add_class(node, zxv_concat(zxv_string("MuiChartsTooltip-"), zxv_string(part)));
  add_class(node, chart_get(classes, part));
  return node;
}

static zx_value tip_number(zx_value value) {
  if (x_missing(value)) {
    return zxv_string("");
  }
  if (!zxv_is_number(value)) {
    return zxv_to_string(value);
  }
  double n = zxv_as_number(value);
  if (floor(n) != n) {
    return zxv_to_string(value);
  }
  zx_value text = x_tick_text(fabs(n), 0, 1, 1);
  return n < 0 ? zxv_concat(zxv_string("-"), text) : text;
}

static zx_value tip_value(zx_value series, zx_value value, size_t row) {
  zx_value formatter = chart_get(series, "valueFormatter");
  if (u_is_function(formatter)) {
    return zxv_call2(formatter, x_or(value, zxv_null()),
                     zxv_record("dataIndex", zxv_number(row)));
  }
  if (!x_missing(chart_get(value, "x"))) {
    ChartText text = {zxv_undefined(), 0};
    chart_append(&text, "(");
    chart_append_point(&text, u_num(value, "x"), ", ", u_num(value, "y"));
    chart_append(&text, ")");
    return chart_finish(&text);
  }
  return tip_number(value);
}

static zx_value tip_mark(zx_value props, zx_value classes, zx_value series,
                         size_t index, zx_value point) {
  zx_value variant = zxv_string(""), color = chart_get(point, "color");
  if (x_missing(color)) {
    color = x_color(props, series, index, &variant);
  }
  zx_value type =
      x_or(chart_get(point, "labelMarkType"), chart_get(series, "labelMarkType"));
  zx_value mark = x_legend_mark(type, color, variant);
  add_class(mark, zxv_string("MuiChartsTooltip-mark"));
  add_class(mark, chart_get(classes, "mark"));
  return tip_node(classes, "div", "markContainer", mark);
}

static void tip_row(zx_value rows, zx_value classes, zx_value id, zx_value index,
                    zx_value mark, zx_value label, zx_value text) {
  if (!zxv_is_string(text)) {
    return;
  }
  zx_value children = zxv_array();
  if (!x_missing(mark)) {
    u_push(children, mark);
  }
  if (!x_missing(label)) {
    u_push(children, label);
  }
  zx_value name = tip_node(classes, "th", "labelCell", children),
           value = tip_node(classes, "td", "valueCell", text);
  add_class(name, zxv_string("MuiChartsTooltip-cell"));
  add_class(value, zxv_string("MuiChartsTooltip-cell"));
  add_class(name, chart_get(classes, "cell"));
  add_class(value, chart_get(classes, "cell"));
  zx_value line = tip_node(classes, "tr", "row", zxv_list(name, value));
  u_attr(line, "data-series", id);
  if (!x_missing(index)) {
    u_attr(line, "data-index", index);
  }
  u_push(rows, line);
}

static void tip_table(zx_value tables, zx_value classes, zx_value caption,
                      zx_value rows) {
  zx_value children = zxv_array();
  if (!x_missing(caption)) {
    u_push(children, u_node("caption", "", caption));
  }
  u_push(children, u_node("tbody", "", rows));
  u_push(tables, tip_node(classes, "table", "table", children));
}

static zx_value tip_metric(zx_value radar, size_t row) {
  zx_value metric = chart_at(chart_get(radar, "metrics"), row);
  return focus_format(chart_get(radar, "labelFormatter"),
                      zxv_is_string(metric) ? metric : chart_get(metric, "name"));
}

static void tip_item(zx_value props, zx_value kind, zx_value classes, zx_value item,
                     zx_value slice, zx_value tables, double *item_width) {
  zx_value all = chart_get(props, "series"), id = chart_get(item, "seriesId"),
           index = chart_get(item, "dataIndex");
  int radar = u_is(kind, "radar"), pie = u_is(kind, "pie");
  if (x_missing(id) || (!radar && x_missing(index))) {
    return;
  }
  for (size_t i = 0; i < chart_count(all); i++) {
    zx_value series = u_at(all, i);
    if (!zxv_equal(x_series_id(series, i), id)) {
      continue;
    }
    zx_value rows = zxv_array(), caption = zxv_undefined();
    if (radar) {
      caption = zxv_list(tip_mark(props, classes, series, i, zxv_undefined()),
                         x_label(series, "tooltip"));
      zx_value data = chart_get(series, "data");
      for (size_t j = 0; j < chart_count(data); j++) {
        tip_row(rows, classes, id, index, zxv_undefined(),
                tip_metric(chart_get(props, "radar"), j),
                tip_value(series, u_at(data, j), j));
      }
    } else {
      double selected = x_number(item, "dataIndex", -1);
      if (!(selected >= 0 && selected < focus_length(props, series) &&
            floor(selected) == selected)) {
        return;
      }
      size_t row = (size_t)selected;
      zx_value value = focus_value(chart_get(props, "dataset"), series, row);
      zx_value label = x_label(pie ? value : series, "tooltip");
      if (pie && !x_missing(slice)) {
        value = zxv_object();
        copy_fields(value, slice);
        u_set(value, "label", label);
      }
      zx_value text = pie && !u_is_function(chart_get(series, "valueFormatter"))
                          ? tip_number(chart_get(value, "value"))
                          : tip_value(series, value, row);
      /* Measure the single row before pixel snapping. The text host returns
       * integer widths, so measure in sixteenths of a pixel. Include the mark,
       * four 12px insets, both paper borders and body typography tracking. */
      if (zxv_is_string(label) && zxv_is_string(text)) {
        double name, number, height;
        x_text_size(label, 16 * 16, 400, &name, &height);
        x_text_size(text, 16 * 16, 500, &number, &height);
        if (name > 0 && number > 0) {
          *item_width = 32 + 4 * 12 + 2 + (name + number) / 16 +
                        0.15 * (u_length(label) + u_length(text));
        }
      }
      tip_row(rows, classes, id, index,
              tip_mark(props, classes, series, pie ? row : i,
                       pie ? value : zxv_undefined()),
              label, text);
    }
    tip_table(tables, classes, caption, rows);
    return;
  }
}

/* Sort by raw numeric value, preserving source order for ties. Formatting
 * runs in series order even when the display order differs. */
static void tip_axis(zx_value props, zx_value options, zx_value tables, zx_value axis,
                     size_t axisIndex, int vertical, size_t row, zx_value seen) {
  zx_value classes = chart_get(options, "classes"), sort = chart_get(options, "sort"),
           dataset = chart_get(props, "dataset"), radar = chart_get(props, "radar");
  zx_value all = chart_get(props, "series"), caption = zxv_undefined();
  if (!x_missing(radar)) {
    caption = tip_metric(radar, row);
  } else if (!zxv_truth(chart_get(axis, "hideTooltip"))) {
    zx_value value =
        x_missing(axis) ? zxv_number(row) : focus_value(dataset, axis, row);
    if (!x_missing(value)) {
      caption = u_is_function(chart_get(axis, "valueFormatter"))
                    ? focus_format(chart_get(axis, "valueFormatter"), value)
                    : tip_number(value);
    }
  }
  size_t count = chart_count(all), n = 0;
  zx_value rows = zxv_array();
  int direction = u_is(sort, "asc") ? 1 : u_is(sort, "desc") ? -1 : 0;
  size_t *order = direction && count ? chart_allocate(2 * count, sizeof *order) : NULL;
  double *keys = order ? chart_allocate(count, sizeof *keys) : NULL;
  for (size_t i = 0; i < count; i++) {
    zx_value series = u_at(all, i),
             bound = chart_get(series, vertical ? "yAxisId" : "xAxisId");
    if (!x_missing(seen) && zxv_truth(chart_at(seen, i))) {
      continue;
    }
    if (x_missing(radar) &&
        (x_missing(bound) ? axisIndex != 0
                          : !zxv_equal(bound, chart_get(axis, "id")))) {
      continue;
    }
    zx_value id = x_series_id(series, i);
    if (x_series_hidden(props, id)) {
      continue;
    }
    if (!x_missing(seen)) {
      zxv_set(seen, zxv_number(i), zxv_boolean(1));
    }
    zx_value value = focus_value(dataset, series, row),
             text = tip_value(series, value, row);
    if (!zxv_is_string(text)) {
      continue;
    }
    if (order) {
      order[n] = n;
      keys[n] = zxv_is_number(value) ? direction * zxv_as_number(value) : HUGE_VAL;
    }
    tip_row(rows, classes, id, zxv_undefined(),
            tip_mark(props, classes, series, i, zxv_undefined()),
            x_label(series, "tooltip"), text);
    n++;
  }
  if (order) {
    sort_by(order, n, keys, order + count);
    zx_value sorted = zxv_array();
    for (size_t i = 0; i < n; i++) {
      u_push(sorted, u_at(rows, order[i]));
    }
    rows = sorted;
    free(keys);
    free(order);
  }
  tip_table(tables, classes, caption, rows);
}

/* MUI's virtual pointer has zero size. A node uses a one-pixel anchor at
 * the midpoint of the requested edge. Let layout measure the tooltip. */
static void tip_position(zx_value root, zx_value props, zx_value options,
                         double width) {
  zx_value bounds = chart_get(props, "__tipBounds"),
           pointer = chart_get(props, "__pointer");
  int node = !x_missing(bounds) && u_is(chart_get(options, "anchor"), "node");
  if (!node && x_missing(pointer)) {
    return;
  }
  zx_value placement =
      x_or(chart_get(options, "position"), zxv_string(node ? "top" : "right-start"));
  int left = u_is(placement, "left"),
      right = u_is(placement, "right") || u_is(placement, "right-start"),
      bottom = u_is(placement, "bottom");
  double x, y;
  if (node) {
    x = u_num(bounds, "x") + (left    ? 0
                              : right ? u_num(bounds, "width")
                                      : (u_num(bounds, "width") + 1) / 2);
    y = u_num(bounds, "y") + (bottom          ? u_num(bounds, "height")
                              : left || right ? (u_num(bounds, "height") + 1) / 2
                                              : 0);
  } else {
    x = u_num(pointer, "x");
    y = u_num(pointer, "y");
  }
  x += left ? -8 : right ? 8 + node : 0;
  y += bottom ? 8 + node : left || right ? 0 : -8;
  int centered = width > 0 && !left && !right;
  if (centered) {
    x = floor(x - width / 2 + 0.5);
  }
  zx_value css =
      zxv_concat(u_pixels("right:auto;left:", x, "px;"), u_pixels("top:", y, "px;"));
  if (width > 0) {
    css = zxv_concat(css, u_pixels("width:", round(width), "px;"));
  }
  const char *translate =
      centered ? (bottom ? "none" : "translateY(-100%)")
      : left   ? "translate(-100%,-50%)"
      : right  ? (u_is(placement, "right-start") ? "none" : "translateY(-50%)")
      : bottom ? "translateX(-50%)"
               : "translate(-50%,-100%)";
  u_attr(root, "style", zxv_concat(u_suffix(css, "transform:"), zxv_string(translate)));
  u_attr(root, "data-popper-placement", placement);
}

zx_value x_tooltip(zx_value props, zx_value kind, zx_value slice) {
  zx_value options = chart_get(chart_get(props, "slotProps"), "tooltip"),
           classes = chart_get(options, "classes"),
           trigger = chart_get(options, "trigger");
  if (x_missing(kind) || u_is(trigger, "none") ||
      zxv_truth(chart_get(props, "loading"))) {
    return zxv_undefined();
  }
  double width = 0;
  zx_value tables = zxv_array();
  if (item_trigger(kind, trigger)) {
    zx_value selected = chart_get(props, "tooltipItem");
    if (u_is_undefined(selected) || u_is(kind, "radar")) {
      selected = chart_get(props, "__itemHover");
    }
    tip_item(props, kind, classes, selected, slice, tables, &width);
  } else if (u_is(kind, "radar")) {
    zx_value row = chart_get(props, "__radarRow");
    if (zxv_is_number(row)) {
      tip_axis(props, options, tables, zxv_undefined(), 0, 0,
               (size_t)zxv_as_number(row), zxv_undefined());
    }
  } else {
    zx_value axes = chart_get(props, "tooltipAxis");
    int controlled = !u_is_undefined(axes);
    if (!controlled) {
      axes = chart_get(props, "__axisHover");
    }
    if (!chart_count(axes)) {
      return zxv_undefined();
    }
    zx_value seen = chart_count(axes) > 1 ? zxv_array() : zxv_undefined();
    for (int y = 0; y < 2; y++) {
      zx_value configs = chart_get(props, y ? "yAxis" : "xAxis");
      for (size_t j = 0; j < chart_count(axes); j++) {
        zx_value entry = u_at(axes, j), id = chart_get(entry, "axisId");
        for (size_t i = 0; i < (chart_count(configs) ? chart_count(configs) : 1); i++) {
          zx_value config = chart_at(configs, i);
          zx_value key = axis_key(config, chart_count(configs) > 0, y, i);
          if (!zxv_equal(key, id)) {
            continue;
          }
          if (!controlled && (zxv_truth(chart_get(config, "ignoreTooltip")) ||
                              y != (u_is(kind, "bar") &&
                                    u_is(chart_get(props, "layout"), "horizontal")))) {
            continue;
          }
          double row = x_number(entry, "dataIndex", -1);
          if (row >= 0 && row < 2147483647 && floor(row) == row) {
            tip_axis(props, options, tables, config, i, y, (size_t)row, seen);
          }
          break;
        }
      }
    }
  }
  if (!u_length(tables)) {
    return zxv_undefined();
  }
  zx_value paper = tip_node(classes, "div", "paper", tables),
           root = tip_node(classes, "div", "root", paper);
  zx_value tag = chart_get(chart_get(options, "slots"), "root"),
           attrs = chart_get(chart_get(options, "slotProps"), "root");
  if (zxv_is_string(tag)) {
    u_set(root, "tag", tag);
  }
  tip_position(root, props, options, width);
  copy_fields(u_get(root, "props"), attrs);
  u_attr(root, "role", zxv_string("tooltip"));
  return root;
}
#endif
