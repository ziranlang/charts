#ifndef ZIRAN_CHARTS_X_STACK_H
#define ZIRAN_CHARTS_X_STACK_H

#include "x-frame.h"

/* A series and where each of its values starts and ends in its stack. */
typedef struct XSeries {
  zx_value config, id, data, stack;
  zx_value baseline; /* The baseline of the whole stack, which the first one that has one gives. */
  size_t index, count, group, x, y;
  double *start, *end;
} XSeries;

/* The series of a chart. Those with the same stack form a group, any other is one of
 * its own. */
typedef struct XStacks {
  XSeries *series;
  size_t count, groups, length; /* LENGTH is that of the longest series. */
} XStacks;

int x_is_line(zx_value config);
XStacks x_stacks_of(zx_value props, const char *usual_offset, int lines);
void x_stacks_free(XStacks *stacks);
int x_value(XSeries *series, size_t index, double *value);

/* The bars of a chart, which the composed charts draw beside their lines. */
int x_is_bar(zx_value config);
int x_layout(zx_value props);
void x_measure_bars(XStacks *stacks, XFrame *frame, int level);
void x_measure_lines(XStacks *stacks, XFrame *frame);
zx_value x_draw_bars(XFrame *frame, XStacks *stacks, int level);
zx_value x_bar_plot(zx_value props);
zx_value x_line_plot(zx_value props);
zx_value x_area_plot(zx_value props);
zx_value x_mark_plot(zx_value props);
zx_value x_charts_axis_x(zx_value props);
zx_value x_charts_axis_y(zx_value props);
zx_value x_charts_grid(zx_value props);
zx_value x_charts_container(zx_value props);

#endif
