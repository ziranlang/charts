#ifndef ZIRAN_CHARTS_X_SCALE_H
#define ZIRAN_CHARTS_X_SCALE_H

#include "chart.h"

/* Where the values of an axis are on it: numbers along a line, or categories that
 * share it equally. The rules are those of d3-scale, which MUI X Charts draws with. */
typedef struct XScale {
  int band, logarithmic;
  double constant;               /* Positive for symlog. Zero for other scales. */
  double low, high;              /* The first and last number. */
  double from, to;               /* Their places. */
  zx_value values, places;       /* The categories, each once, and their numbers. */
  double step, bandwidth, first; /* A category with and without its gap. */
  int backwards;
} XScale;

/* A color or size scale, prepared once for its axis. */
typedef struct XMap {
  zx_value range, thresholds, places, unknown;
  size_t count, cuts;
  int ordinal, indexed, continuous, sizes, callback, mode;
  double low, high, start, factor, a[4], b[4];
} XMap;

XMap x_map(zx_value config, zx_value data, int sizes, zx_value axis);
zx_value x_mapped(const XMap *map, zx_value value);

typedef struct XTicks {
  double first, step;
  int powers, decades;
  int divides; /* The step is one STEPth. */
  size_t count;
} XTicks;

XScale x_symlog(double low, double high, double from, double to, double constant);
double x_invert_numeric(zx_value axis, double part);
XScale x_linear(double low, double high, double from, double to);
XScale x_band(zx_value values, double from, double to, double gap, int backwards);
XScale x_points(zx_value values, double from, double to, int backwards);
double x_place(XScale scale, double value);
double x_band_place(XScale scale, zx_value value);
/* The caller already checked the row against the axis data. */
double x_category_row(const XScale *scale, zx_value data, size_t row);
void x_nice(double *low, double *high, double count);
void x_log_nice(double *low, double *high);
XTicks x_log_ticks(double low, double high, double count);
XTicks x_ticks(double low, double high, double count);
double x_tick(XTicks ticks, size_t index);
zx_value x_tick_text(double value, double low, double high, double count);

#endif
