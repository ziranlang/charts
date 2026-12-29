#ifndef ZIRAN_CHARTS_X_GRADIENTS_H
#define ZIRAN_CHARTS_X_GRADIENTS_H

static zx_value gradient_id(XFrame *frame, zx_value axis) {
  zx_value id = zxv_concat(u_suffix(frame->id, "-gradient-"), zxv_to_string(axis));
  size_t start = 0;
  ChartText text = {zxv_undefined(), 0};
  for (size_t i = 0; i < u_length(id); i++) {
    unsigned c = u_code(id, i);
    if (c == ' ' || (c >= 9 && c <= 13) || c == 160 || c == 0xfeff ||
        (c >= 0x2000 && c <= 0x200a) || c == 0x1680 || c == 0x2028 || c == 0x2029 ||
        c == 0x202f || c == 0x205f || c == 0x3000) {
      chart_append_value(&text,
                         zxv_method2(id, "slice", zxv_number(start), zxv_number(i)));
      chart_append(&text, "_");
      start = i + 1;
    }
  }
  if (!start) {
    return id;
  }
  chart_append_value(&text, zxv_method1(id, "slice", zxv_number(start)));
  return chart_finish(&text);
}

zx_value x_gradient_paint(XFrame *frame, XAxis *names, XAxis *values) {
  XAxis *axis = values->colors.count ? values : names;
  if (!axis->colors.count || axis->colors.ordinal) {
    return zxv_undefined();
  }
  return u_suffix(zxv_concat(zxv_string("url(#"), gradient_id(frame, axis->id)), ")");
}

static void gradient_stop(zx_value stops, double offset, zx_value color) {
  if (!u_is_finite(offset) || x_missing(color)) {
    return;
  }
  zx_value props = zxv_record("offset", zxv_number(offset), "stop-color", color,
                              "stop-opacity", zxv_number(1));
  u_push(stops, u_element(zxv_string("stop"), props, zxv_array()));
}

static double gradient_position(XAxis *axis, double value) {
  return axis->point || axis->band ? x_band_place(axis->scale, zxv_number(value))
                                   : x_place(axis->scale, value);
}

/* Chart paths use SVG coordinates. Legend and tooltip paint uses a normalized
 * horizontal ramp even for a vertical axis. */
static void gradient(zx_value defs, zx_value id, XAxis *axis, const XMap *map,
                     double size, int bound) {
  int vertical = !bound && axis->upright;
  int reverse = axis && (axis->backwards != vertical);
  zx_value props =
      zxv_record("id", bound ? u_suffix(id, "-object-bound") : id, "gradientUnits",
                 zxv_string(bound ? "objectBoundingBox" : "userSpaceOnUse"));
  u_number(props, "x1", 0);
  u_number(props, "x2", 0);
  u_number(props, "y1", 0);
  u_number(props, "y2", 0);
  u_set(props, vertical ? (reverse ? "y1" : "y2") : (reverse ? "x1" : "x2"),
        bound ? zxv_number(1) : u_pixels("", size, "px"));
  zx_value stops = zxv_array();
  if (map->continuous) {
    double span = bound ? 100
                        : fabs(gradient_position(axis, map->high) -
                               gradient_position(axis, map->low));
    if (!u_is_finite(span)) {
      return;
    }
    /* The reference samples every ten pixels. Bound work for domains many
     * orders of magnitude larger than the visible plot. */
    size_t steps = (size_t)chart_min(65536, floor(span / 10 + 0.5));
    for (size_t i = 0; steps && i <= steps; i++) {
      double t = (double)i / steps;
      double value = map->low * (1 - t) + map->high * t;
      double pos = bound ? t : gradient_position(axis, value) / size;
      gradient_stop(stops, !bound && reverse ? 1 - pos : pos,
                    x_mapped(map, zxv_number(value)));
    }
  } else {
    for (size_t i = 0; i < map->cuts; i++) {
      double pos = gradient_position(axis, u_at_number(map->thresholds, i)) / size;
      double offset = reverse ? 1 - pos : pos;
      gradient_stop(stops, offset, u_at(map->range, i));
      gradient_stop(stops, offset, u_at(map->range, i + 1));
    }
  }
  u_push(defs, u_element(zxv_string("linearGradient"), props, stops));
}

void x_z_gradient(XFrame *frame, zx_value nodes, zx_value id, const XMap *colors) {
  if (!colors->continuous || !colors->count) {
    return;
  }
  zx_value defs = zxv_array();
  gradient(defs, gradient_id(frame, id), NULL, colors, 1, 1);
  u_push(nodes, u_node("defs", "", defs));
}

void x_gradients(XFrame *frame, zx_value nodes) {
  zx_value defs = zxv_undefined();
  for (int side = 0; side < 2; side++) {
    size_t count = side ? frame->x_count : frame->y_count;
    for (size_t i = 0; i < count; i++) {
      XAxis *axis = side ? &frame->x[i] : &frame->y[i];
      if (!axis->colors.count || axis->colors.ordinal) {
        continue;
      }
      if (u_is_undefined(defs)) {
        defs = zxv_array();
      }
      zx_value id = gradient_id(frame, axis->id);
      gradient(defs, id, axis, &axis->colors, side ? frame->width : frame->height, 0);
      if (axis->colors.continuous) {
        gradient(defs, id, axis, &axis->colors, 1, 1);
      }
    }
  }
  if (!u_is_undefined(defs)) {
    u_push(nodes, u_node("defs", "", defs));
  }
}
#endif
