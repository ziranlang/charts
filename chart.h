#ifndef ZIRAN_CHARTS_CHART_H
#define ZIRAN_CHARTS_CHART_H

#include "zx/ui/builder.h"

typedef struct {
  char *data;
  size_t length, capacity;
} ChartText;

typedef struct {
  double x, y;
} ChartCoordinate;

ZxValue chart_get(ZxRuntime *runtime, ZxValue value, const char *name);
size_t chart_count(ZxValue array);
ZxValue chart_at(ZxValue array, size_t index);
double chart_number(ZxRuntime *runtime, ZxValue value, const char *name);
int chart_equal(ZxValue left, ZxValue right);
int chart_is(ZxValue value, const char *text);
size_t chart_slot(double value, size_t count);
void *chart_allocate(size_t count, size_t size);
void chart_append(ChartText *text, const char *part);
void chart_append_number(ChartText *text, double number);
void chart_append_point(ChartText *text, double x, const char *separator, double y);
ZxValue chart_finish(ZxRuntime *runtime, ChartText *text);
ZxValue chart_object(ZxRuntime *runtime, const ZxUiProperty *properties, size_t count);
ZxValue chart_coordinate(ZxRuntime *runtime, ChartCoordinate point);

double chart_y(double value, double minimum, double maximum, double height);
ZxValue chart_geometry(ZxRuntime *runtime, ZxValue points, ZxValue bands, double slots,
                       ZxValue mode, double minimum, double maximum, double width,
                       double height);
double chart_nearest_mark(ZxRuntime *runtime, ZxValue geometry, double x, double y,
                          int bars);
ZxValue chart_average_line(ZxRuntime *runtime, ZxValue points, ZxValue geometry,
                           double slots, double minimum, double maximum, double height);
ZxValue chart_rectangle_points(ZxRuntime *runtime, ZxValue rectangles);
ZxValue chart_bar_points(ZxRuntime *runtime, ZxValue geometry, ZxValue points,
                         int good);
ZxValue chart_grid_points(ZxRuntime *runtime, ZxValue separators, double height);
void zx_charts_geometry_register(ZxRuntime *runtime);

double chart_series_x(ZxRuntime *runtime, ZxValue point, double width);
double chart_series_y(ZxRuntime *runtime, ZxValue series, ZxValue point, double height);
ZxValue chart_series_strokes(ZxRuntime *runtime, ZxValue rows, double width,
                             double height);
ZxValue chart_selection(ZxRuntime *runtime, ZxValue id, double index);
ZxValue chart_nearest_series(ZxRuntime *runtime, ZxValue rows, ZxValue selected,
                             double x, double y, double width, double height,
                             double radius);
ptrdiff_t chart_series_selection(ZxRuntime *runtime, ZxValue rows, ZxValue selection);
ZxValue chart_series_key(ZxRuntime *runtime, ZxValue rows, ZxValue selection,
                         ZxValue key);
void zx_charts_series_register(ZxRuntime *runtime);

ZxValue chart_inspection(ZxRuntime *runtime, ZxValue state, ZxValue chart);
int chart_inspect(ZxRuntime *runtime, ZxValue state, ZxValue chart, ZxValue key,
                  double index, int pinned);
int chart_clear(ZxRuntime *runtime, ZxValue state, ZxValue chart, int hover_only);
void zx_charts_view_register(ZxRuntime *runtime, ZxValue state);
void zx_charts_candles_register(ZxRuntime *runtime, ZxValue state);

#endif
