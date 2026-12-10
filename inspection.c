#include "chart.h"

#include <math.h>

static ZxValue snapshot(ZxRuntime *r, ZxValue chart, ZxValue key, double index,
                        int pinned) {
  ZxUiProperty properties[] = {{"chart", chart},
                               {"key", key},
                               {"index", zx_number(index)},
                               {"pinned", zx_boolean(pinned)}};
  return chart_object(r, properties, sizeof properties / sizeof properties[0]);
}

static ZxValue empty(ZxRuntime *r) {
  ZxValue blank = zx_utf8(r, "");
  return snapshot(r, blank, blank, -1, 0);
}

ZxValue chart_inspection(ZxRuntime *r, ZxValue state, ZxValue chart) {
  ZxValue current = chart_get(r, state, "current");
  return chart_equal(chart_get(r, current, "chart"), chart) ? current : empty(r);
}

int chart_inspect(ZxRuntime *r, ZxValue state, ZxValue chart, ZxValue key, double index,
                  int pinned) {
  ZxValue current = chart_get(r, state, "current");
  if (chart_equal(chart_get(r, current, "chart"), chart) &&
      chart_equal(chart_get(r, current, "key"), key) &&
      chart_number(r, current, "index") == index &&
      zx_truth(chart_get(r, current, "pinned")) == pinned) {
    return 0;
  }
  zx_set(r, state, zx_utf8(r, "current"), snapshot(r, chart, key, index, pinned));
  return 1;
}

int chart_clear(ZxRuntime *r, ZxValue state, ZxValue chart, int hover_only) {
  ZxValue current = chart_get(r, state, "current");
  if (!chart_equal(chart_get(r, current, "chart"), chart) ||
      (hover_only && zx_truth(chart_get(r, current, "pinned")))) {
    return 0;
  }
  zx_set(r, state, zx_utf8(r, "current"), empty(r));
  return 1;
}

static ZxValue native_inspection(ZxRuntime *r, ZxValue self, const ZxValue *args,
                                 size_t count) {
  return chart_inspection(r, self.heap->items[0], count ? args[0] : zx_void());
}

static ZxValue native_inspect(ZxRuntime *r, ZxValue self, const ZxValue *args,
                              size_t count) {
  double index = zx_check_number(args, count, 2, "charts.inspectChart");
  return zx_boolean(chart_inspect(r, self.heap->items[0], args[0], args[1], index,
                                  count > 3 && zx_truth(args[3])));
}

static ZxValue native_clear(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count) {
  return zx_boolean(chart_clear(r, self.heap->items[0], count ? args[0] : zx_void(),
                                count > 1 && zx_truth(args[1])));
}

void zx_charts_register(ZxRuntime *r, void *host) {
  (void)host;
  ZxUiProperty current = {"current", empty(r)};
  ZxValue state = chart_object(r, &current, 1);
  zx_register_native_with_captures(r, "charts.inspection", native_inspection, &state,
                                   1);
  zx_register_native_with_captures(r, "charts.inspectChart", native_inspect, &state, 1);
  zx_register_native_with_captures(r, "charts.clearInspection", native_clear, &state,
                                   1);
  zx_charts_geometry_register(r);
  zx_charts_series_register(r);
  zx_charts_view_register(r, state);
  zx_charts_candles_register(r, state);
}
