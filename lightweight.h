#ifndef ZIRAN_CHARTS_LIGHTWEIGHT_H
#define ZIRAN_CHARTS_LIGHTWEIGHT_H

#include "chart.h"

static inline double lw_number(zx_value object, const char *key, double initial) {
  zx_value value = chart_get(object, key);
  return zxv_is_number(value) ? zxv_as_number(value) : initial;
}

static inline zx_value lw_option(zx_value object, const char *key, zx_value initial) {
  zx_value value = chart_get(object, key);
  return u_is_undefined(value) ? initial : value;
}

static inline int lw_flag(zx_value object, const char *key) {
  return zxv_truth(u_get(object, key));
}

/* Coordinates inside a pane are local to its plot. Only the crosshair spans panes. */
static inline double lw_x(zx_value chart, double index) {
  return (index - u_num(chart, "from") + 0.5) * u_num(chart, "step");
}

static inline double lw_y(zx_value scale, double price) {
  double low = u_num(scale, "low"), high = u_num(scale, "high"),
         height = u_num(scale, "height");
  double y = price < low || price > high ? (high - price) * height / (high - low)
                                         : chart_y(price, low, high, height);
  return u_num(scale, "top") + y;
}

int lw_index(zx_value chart, zx_value time);
zx_value lw_row(zx_value series, size_t index);
void lw_paint(zx_value chart);
void lw_crosshair(zx_value chart, double index, double y);
#endif
