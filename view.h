#ifndef ZIRAN_CHARTS_VIEW_H
#define ZIRAN_CHARTS_VIEW_H

#include "chart.h"

#define CHART_COUNT(values) (sizeof(values) / sizeof((values)[0]))

typedef struct {
  ZxValue state, props, tooltip;
} ChartView;

ZxValue chart_value(ZxRuntime *r, ZxValue props, const char *name);
ZxValue chart_id(ZxRuntime *r, ZxValue id, const char *suffix);
ZxValue chart_point_id(ZxRuntime *r, ZxValue id, size_t index);
ZxValue chart_text_join(ZxRuntime *r, ZxValue first, const char *separator,
                        ZxValue last);
ZxValue chart_bounds(ZxRuntime *r, ZxValue id);
int chart_visible(ZxRuntime *r, ZxValue plot);
int chart_plot_point(ZxRuntime *r, ZxValue plot, ZxValue event, double width,
                     double height, ChartCoordinate *point);
ZxValue chart_view_box(ZxRuntime *r, double width, double height);
ZxValue chart_paragraph(ZxRuntime *r, ZxValue value);
ZxValue chart_div(ZxRuntime *r, const char *class_name, const ZxValue *children,
                  size_t count);
ZxValue chart_scale(ZxRuntime *r, ZxValue top, ZxValue bottom, double axis,
                    double height);
ZxValue chart_dates(ZxRuntime *r, ZxValue first, ZxValue last);
ZxValue chart_detail(ZxRuntime *r, ZxValue id, ZxValue detail);
ZxValue chart_grid(ZxRuntime *r, double width, double height, ZxValue separators);
ZxValue chart_tooltip(ZxRuntime *r, ChartView view, ZxValue text,
                      ChartCoordinate point);
ZxValue chart_leave(ZxRuntime *r, ChartView view);
ChartView chart_view(ZxValue self);
ZxValue chart_render_bars(ZxRuntime *r, ZxValue self, const ZxValue *args,
                          size_t count);
ZxValue chart_render_values(ZxRuntime *r, ZxValue self, const ZxValue *args,
                            size_t count);
ZxValue chart_render_lines(ZxRuntime *r, ZxValue self, const ZxValue *args,
                           size_t count);

#endif
