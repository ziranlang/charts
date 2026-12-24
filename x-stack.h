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

XStacks x_stacks(zx_value props, const char *usual_offset);
void x_stacks_free(XStacks *stacks);
int x_value(XSeries *series, size_t index, double *value);

#endif
