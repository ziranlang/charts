#ifndef ZIRAN_CHARTS_CHART_H
#define ZIRAN_CHARTS_CHART_H

#include "../ui/components.h"

typedef struct ChartText {
  zx_value parts;
  size_t length;
} ChartText;

typedef struct ChartProperty {
  const char *name;
  zx_value value;
} ChartProperty;

typedef struct ChartCoordinate {
  double x, y;
} ChartCoordinate;

zx_value chart_get(zx_value value, const char *name);
size_t chart_count(zx_value array);
zx_value chart_at(zx_value array, size_t index);
double chart_number(zx_value value, const char *name);
int chart_equal(zx_value left, zx_value right);
int chart_is(zx_value value, const char *text);
size_t chart_slot(double value, size_t count);
#define CHART_INFINITY (1.0 / 0.0)
#define CHART_SIZE_LIMIT ((size_t)-1)

static inline double chart_min(double left, double right) {
  return right != right || left < right ? left : right;
}

static inline double chart_max(double left, double right) {
  return right != right || left > right ? left : right;
}

static inline int chart_is_boolean(zx_value value) {
  return zxv_equal(value, zxv_boolean(0)) || zxv_equal(value, zxv_boolean(1));
}

void chart_error(const char *message);
zx_value chart_display_text(zx_value value);
void *chart_allocate(size_t count, size_t size);
void chart_append(ChartText *text, const char *part);
void chart_append_value(ChartText *text, zx_value part);
void chart_append_number(ChartText *text, double number);
void chart_append_point(ChartText *text, double x, const char *separator, double y);
zx_value chart_finish(ChartText *text);
zx_value chart_object(const ChartProperty *properties, size_t count);
zx_value chart_element(const char *tag, const ChartProperty *properties,
                       size_t property_count, const zx_value *children,
                       size_t child_count);
zx_value chart_coordinate(ChartCoordinate point);

double chart_candle_body_width(double width, double count);
double chart_y(double value, double minimum, double maximum, double height);
zx_value chart_geometry(zx_value points, zx_value bands, double slots, zx_value mode,
                        double minimum, double maximum, double width, double height);
double chart_nearest_mark(zx_value geometry, double x, double y, int bars);
zx_value chart_average_line(zx_value points, zx_value geometry, double slots,
                            double minimum, double maximum, double height);
zx_value chart_rectangle_points(zx_value rectangles);
zx_value chart_bar_points(zx_value geometry, zx_value points, int good);
zx_value chart_grid_points(zx_value separators, double height);

double chart_series_x(zx_value point, double width);
double chart_series_y(zx_value series, zx_value point, double height);
zx_value chart_series_strokes(zx_value rows, double width, double height);
zx_value chart_selection(zx_value id, double index);
zx_value chart_nearest_series(zx_value rows, zx_value selected, double x, double y,
                              double width, double height, double radius);
double chart_series_selection(zx_value rows, zx_value selection);
zx_value chart_series_key(zx_value rows, zx_value selection, zx_value key);

zx_value chart_shared_state(void);
zx_value chart_inspection(zx_value state, zx_value chart);
int chart_inspect(zx_value state, zx_value chart, zx_value key, double index,
                  int pinned);
int chart_clear(zx_value state, zx_value chart, int hover_only);

#endif
