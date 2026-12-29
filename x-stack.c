#include "x-stack.h"
#include "x-order.h"
#include "x-axis-events.h"

#include <math.h>
#include <stdlib.h>

/* A value that is there. A missing one or null leaves a gap. */
int x_value(XSeries *series, size_t index, double *value) {
  zx_value given = chart_at(series->data, index);
  *value = zxv_is_number(given) ? zxv_as_number(given) : 0;
  return zxv_is_number(given) && *value == *value;
}

static double total(XSeries *series) {
  double sum = 0, value;
  for (size_t i = 0; i < series->count; i++) {
    x_value(series, i, &value);
    sum += value;
  }
  return sum;
}

static size_t peak(XSeries *series) {
  double highest = -CHART_INFINITY, value;
  size_t at = 0;
  for (size_t i = 0; i < series->count; i++) {
    x_value(series, i, &value);
    if (value > highest) {
      highest = value;
      at = i;
    }
  }
  return at;
}

static void turn(size_t *order, size_t count) {
  for (size_t i = 0; i < count / 2; i++) {
    const size_t other = order[i];
    order[i] = order[count - 1 - i];
    order[count - 1 - i] = other;
  }
}

/* The largest first, each on the side that is lower so far. */
static void inside_out(size_t *order, size_t count, const double *sums) {
  size_t *tops = chart_allocate(count, sizeof *tops);
  size_t *bottoms = chart_allocate(count, sizeof *bottoms);
  size_t top_count = 0, bottom_count = 0;
  double top = 0, bottom = 0;
  for (size_t i = 0; i < count; i++) {
    if (top < bottom) {
      top += sums[order[i]];
      tops[top_count++] = order[i];
    } else {
      bottom += sums[order[i]];
      bottoms[bottom_count++] = order[i];
    }
  }
  for (size_t i = 0; i < bottom_count; i++) {
    order[i] = bottoms[bottom_count - 1 - i];
  }
  for (size_t i = 0; i < top_count; i++) {
    order[bottom_count + i] = tops[i];
  }
  free(tops);
  free(bottoms);
}

/* The order of the COUNT members of a stack, from its foot up. The original orders
 * its first stack by d3, then stacks the drawn one by the index that the first stack
 * reported for every series, which is the inverse of its order. */
static void stack_order(XSeries **members, size_t count, zx_value kind, size_t *order) {
  size_t *at = chart_allocate(count, sizeof *at);
  double *keys = chart_allocate(count, sizeof *keys);
  const int by_peak = u_is(kind, "appearance") || u_is(kind, "insideOut");
  for (size_t i = 0; i < count; i++) {
    order[i] = i;
    keys[i] = by_peak ? (double)peak(members[i]) : total(members[i]);
  }
  if (by_peak || u_is(kind, "ascending") || u_is(kind, "descending")) {
    sort_by(order, count, keys, at);
  }
  if (u_is(kind, "insideOut")) {
    for (size_t i = 0; i < count; i++) {
      keys[i] = total(members[i]);
    }
    inside_out(order, count, keys);
  } else if (u_is(kind, "descending") || u_is(kind, "reverse")) {
    turn(order, count);
  }
  /* The position of every member in that order, which the original stacks by. */
  for (size_t i = 0; i < count; i++) {
    at[order[i]] = i;
  }
  for (size_t i = 0; i < count; i++) {
    order[i] = at[i];
  }
  free(at);
  free(keys);
}

/* Positive values go up from zero and negative ones down. */
static void diverging(XSeries **members, size_t count, const size_t *order,
                      size_t length) {
  for (size_t i = 0; i < length; i++) {
    double up = 0, down = 0;
    for (size_t j = 0; j < count; j++) {
      XSeries *series = members[order[j]];
      const double value = series->end[i];
      if (value > 0) {
        series->start[i] = up;
        up += value;
        series->end[i] = up;
      } else if (value < 0) {
        series->end[i] = down;
        down += value;
        series->start[i] = down;
      } else if (series->hidden) {
        /* A collapsed bar stays on the side of its original value. */
        double original;
        if (x_value(series, i, &original) && original != 0) {
          series->start[i] = series->end[i] = original > 0 ? up : down;
        }
      }
    }
  }
}

/* One upon the other from FOOT, which is what the lowest one starts at. */
static void pile(XSeries **members, size_t count, const size_t *order, size_t length) {
  for (size_t j = 1; j < count; j++) {
    XSeries *below = members[order[j - 1]], *series = members[order[j]];
    for (size_t i = 0; i < length; i++) {
      series->start[i] = below->end[i];
      series->end[i] += below->end[i];
    }
  }
}

static void offset(XSeries **members, size_t count, const size_t *order, size_t length,
                   zx_value kind) {
  if (u_is(kind, "diverging")) {
    diverging(members, count, order, length);
    return;
  }
  const int parts = u_is(kind, "expand"), middle = u_is(kind, "silhouette");
  for (size_t i = 0; (parts || middle) && i < length; i++) {
    double sum = 0;
    for (size_t j = 0; j < count; j++) {
      sum += members[j]->end[i];
    }
    for (size_t j = 0; parts && sum && j < count; j++) {
      members[j]->end[i] /= sum;
    }
    if (middle) {
      members[order[0]]->start[i] = -sum / 2;
      members[order[0]]->end[i] -= sum / 2;
    }
  }
  pile(members, count, order, length);
}

/* The series of one kind: the bars of a chart, or its lines. A composed chart
 * keeps the kinds apart, which the original does in its own series registry. */
/* A series of lines: one of the chart, or one that says it is. */
int x_is_line(zx_value config) {
  zx_value type = chart_get(config, "type");
  return x_missing(type) || u_is(type, "line");
}

XStacks x_stacks_of(zx_value props, const char *usual_offset, int lines) {
  zx_value all = chart_get(props, "series"), dataset = chart_get(props, "dataset");
  XStacks stacks = {0};
  stacks.count = chart_count(all);
  stacks.series = chart_allocate(stacks.count, sizeof *stacks.series);
  for (size_t i = 0; i < stacks.count; i++) {
    XSeries *series = &stacks.series[i];
    series->config = u_at(all, i);
    series->index = i;
    series->id = x_series_id(series->config, i);
    series->hidden = x_series_hidden(props, series->id);
    series->data = x_dataset(dataset, series->config);
    series->stack = chart_get(series->config, "stack");
    series->count = chart_count(series->data);
    if (!zxv_is_array(series->data)) {
      chart_error("MUI X Charts: a series has no data");
    }
    /* A kind that the chart does not draw stays out of the stacks, so that the
     * bars and the lines keep their groups apart. */
    if (lines ? !x_is_line(series->config) : !x_is_bar(series->config)) {
      series->count = 0;
      series->group = (size_t)-1;
      continue;
    }
    if (series->count > stacks.length) {
      stacks.length = series->count;
    }
    series->group = stacks.groups;
    for (size_t j = 0; !x_missing(series->stack) && j < i; j++) {
      XSeries *other = &stacks.series[j];
      if ((lines ? x_is_line(other->config) : x_is_bar(other->config)) &&
          zxv_equal(other->stack, series->stack)) {
        series->group = other->group;
        break;
      }
    }
    if (series->group == stacks.groups) {
      stacks.groups++;
    }
  }
  XSeries **members = chart_allocate(stacks.count, sizeof *members);
  size_t *order = chart_allocate(stacks.count, sizeof *order);
  for (size_t group = 0; group < stacks.groups; group++) {
    size_t count = 0;
    zx_value kind = zxv_string(usual_offset), order_kind = zxv_string("none");
    zx_value base = zxv_undefined();
    for (size_t i = 0; i < stacks.count; i++) {
      XSeries *series = &stacks.series[i];
      if (series->group != group) {
        continue;
      }
      members[count++] = series;
      kind = x_or(chart_get(series->config, "stackOffset"), kind);
      order_kind = x_or(chart_get(series->config, "stackOrder"), order_kind);
      base = x_or(chart_get(series->config, "baseline"), base);
    }
    /* Only series in the same stack need padding to a common length. */
    size_t length = 0;
    int hidden = 0;
    for (size_t i = 0; i < count; i++) {
      if (members[i]->count > length) {
        length = members[i]->count;
      }
      hidden |= members[i]->hidden;
    }
    for (size_t i = 0; i < count; i++) {
      XSeries *series = members[i];
      series->length = length;
      series->start = chart_allocate(length, sizeof *series->start);
      series->end = chart_allocate(length, sizeof *series->end);
      for (size_t j = 0; j < series->count; j++) {
        x_value(series, j, &series->end[j]);
      }
    }
    /* One baseline for the whole stack, which only starting from zero can have. */
    const int whole = x_missing(members[0]->stack) || u_is(kind, "diverging");
    for (size_t i = 0; i < count; i++) {
      members[i]->baseline = whole ? base : zxv_undefined();
    }
    const int stacked = !x_missing(members[0]->stack);
    if (stacked) {
      stack_order(members, count, order_kind, order);
    }
    /* MUI derives order from the complete data, then repeats the offset
     * with zero contributions for hidden series. Keep the first domain
     * separate only where the two layouts differ. */
    if (hidden) {
      if (stacked) {
        size_t *full_order = chart_allocate(count, sizeof *full_order);
        for (size_t i = 0; i < count; i++) {
          full_order[order[i]] = i;
        }
        offset(members, count, full_order, length, kind);
        free(full_order);
      }
      for (size_t i = 0; i < count; i++) {
        XSeries *series = members[i];
        series->full_start = series->start;
        series->full_end = series->end;
        series->start = chart_allocate(length, sizeof *series->start);
        series->end = chart_allocate(length, sizeof *series->end);
        if (!series->hidden) {
          for (size_t j = 0; j < series->count; j++) {
            x_value(series, j, &series->end[j]);
          }
        }
      }
    }
    if (stacked) {
      offset(members, count, order, length, kind);
    }
  }
  free(members);
  free(order);
  return stacks;
}

/* Borrow the appropriate coordinates without changing what gets drawn. */
XSeries x_domain_series(const XSeries *series, const XAxis *axis) {
  XSeries domain = *series;
  if (u_is(chart_get(axis->config, "domainSeries"), "visible")) {
    if (series->hidden) {
      domain.count = domain.length = 0;
    }
  } else if (series->full_start) {
    domain.start = series->full_start;
    domain.end = series->full_end;
  }
  return domain;
}

void x_stacks_free(XStacks *stacks) {
  for (size_t i = 0; i < stacks->count; i++) {
    free(stacks->series[i].full_start);
    free(stacks->series[i].full_end);
    free(stacks->series[i].start);
    free(stacks->series[i].end);
  }
  free(stacks->series);
}
