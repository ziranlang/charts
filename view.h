#ifndef ZIRAN_CHARTS_VIEW_H
#define ZIRAN_CHARTS_VIEW_H

#include "chart.h"

#define CHART_COUNT(values) (sizeof(values) / sizeof((values)[0]))

typedef struct ChartView {
  zx_value state, props, tooltip;
} ChartView;

zx_value chart_value(zx_value props, const char *name);
zx_value chart_id(zx_value id, const char *suffix);
zx_value chart_point_id(zx_value id, size_t index);
zx_value chart_text_join(zx_value first, const char *separator, zx_value last);
zx_value chart_bounds(zx_value id);
int chart_visible(zx_value plot);
int chart_plot_point(zx_value plot, zx_value event, double width, double height,
                     ChartCoordinate *point);
zx_value chart_view_box(double width, double height);
zx_value chart_paragraph(zx_value value);
zx_value chart_div(const char *class_name, const zx_value *children, size_t count);
zx_value chart_scale(zx_value top, zx_value bottom, double axis, double height);
zx_value chart_dates(zx_value first, zx_value last);
zx_value chart_detail(zx_value id, zx_value detail);
zx_value chart_grid(double width, double height, zx_value separators);
zx_value chart_tooltip(ChartView view, zx_value text, ChartCoordinate point);
zx_value chart_leave(ChartView view);
ChartView chart_view(zx_value self);
zx_value chart_root(zx_value props, zx_value tooltip, const char *class_name,
                    zx_value (*render)(zx_value, zx_value));

#endif
