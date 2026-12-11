#include "chart.h"

#include <math.h>

static zx_value snapshot(zx_value chart, zx_value key, double index, int pinned) {
  ChartProperty properties[] = {{"chart", chart},
                                {"key", key},
                                {"index", zxv_number(index)},
                                {"pinned", zxv_boolean(pinned)}};
  return chart_object(properties, sizeof properties / sizeof properties[0]);
}

static zx_value empty(void) {
  zx_value blank = zxv_string("");
  return snapshot(blank, blank, -1, 0);
}

zx_value chart_inspection(zx_value state, zx_value chart) {
  zx_value current = chart_get(state, "current");
  return chart_equal(chart_get(current, "chart"), chart) ? current : empty();
}

int chart_inspect(zx_value state, zx_value chart, zx_value key, double index,
                  int pinned) {
  zx_value current = chart_get(state, "current");
  if (chart_equal(chart_get(current, "chart"), chart) &&
      chart_equal(chart_get(current, "key"), key) &&
      chart_number(current, "index") == index &&
      zxv_truth(chart_get(current, "pinned")) == pinned) {
    return 0;
  }
  u_set(state, "current", snapshot(chart, key, index, pinned));
  return 1;
}

int chart_clear(zx_value state, zx_value chart, int hover_only) {
  zx_value current = chart_get(state, "current");
  if (!chart_equal(chart_get(current, "chart"), chart) ||
      (hover_only && zxv_truth(chart_get(current, "pinned")))) {
    return 0;
  }
  u_set(state, "current", empty());
  return 1;
}

static zx_value inspection_state;

zx_value chart_shared_state(void) {
  if (!u_is_object(inspection_state)) {
    inspection_state = zxv_object();
    u_set(inspection_state, "current", empty());
  }
  return inspection_state;
}

zx_value chart_current_inspection(zx_value chart) {
  return chart_inspection(chart_shared_state(), chart);
}

zx_value chart_set_inspection(zx_value chart, zx_value key, double index,
                              zx_value pinned) {
  return zxv_boolean(
      chart_inspect(chart_shared_state(), chart, key, index, zxv_truth(pinned)));
}

zx_value chart_clear_inspection(zx_value chart, zx_value hover_only) {
  return zxv_boolean(chart_clear(chart_shared_state(), chart, zxv_truth(hover_only)));
}
