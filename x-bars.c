#include "x-stack.h"
#include "x-batch.h"

#include <math.h>
#include <stdlib.h>

/* BarChart of MUI X Charts, and the bar plot that composed charts draw. */

/* A series of bars: one of the chart, or one that says it is. */
int x_is_bar(zx_value config) {
  zx_value type = chart_get(config, "type");
  return x_missing(type) || u_is(type, "bar");
}

typedef struct XBar {
  XSeries *series;
  size_t index;
  double x, y, width, height;
  double value, start, end;
  double foot_x, foot_y; /* Where bars start from. */
  int way;               /* 1 to the top or right, -1 to the other side. */
} XBar;

/* The number that bars start from. LOW and HIGH are the ends of their axis. */
static double baseline(zx_value given, int stacked, double low, double high) {
  if (u_is(given, "min")) {
    return stacked ? chart_max(low, 0) : low;
  }
  if (u_is(given, "max")) {
    return stacked ? chart_min(high, 0) : high;
  }
  return zxv_is_number(given) ? zxv_as_number(given) : 0;
}

/* Where a bar starts and ends. Fails for one that the baseline hides. */
static int extent(XSeries *series, size_t index, int stacked, double cut, double *from,
                  double *to, double *observed) {
  double value;
  int there = x_value(series, index, &value);
  if (observed) {
    if (!there) {
      return 0;
    }
    *observed = value;
    if (series->hidden) {
      there = 0;
    }
  }
  const double under = fmin(series->start[index], series->end[index]);
  const double over = fmax(series->start[index], series->end[index]);
  if (!stacked) {
    const double start = there && value < 0 ? over : under;
    const double end = start == under ? over : under;
    if (start != 0) {
      *from = start;
      *to = end;
      return 1;
    }
    *from = cut;
    *to = there ? end : *from;
    return 1;
  }
  const int up = there ? value >= 0 : under >= 0;
  const double start = up ? under : over, end = up ? over : under;
  const int finite = u_is_finite(cut);
  const int cuts_up = finite ? cut > 0 : cut < 0;
  *from = start;
  *to = end;
  if (cut == 0) {
    return 1;
  }
  if (up != cuts_up || !finite) {
    if (start == 0 && (finite || up == cuts_up)) {
      *from = cut;
      *to = end == 0 ? cut : end;
    }
    return 1;
  }
  if (start == end) {
    *from = *to = up ? fmax(start, cut) : fmin(start, cut);
    return 1;
  }
  if (up ? end <= cut : end >= cut) {
    return 0;
  }
  *from = up ? fmax(start, cut) : fmin(start, cut);
  return 1;
}

/* What the value axes of a chart need for its bars: every bar from its start to
 * its end, and zero, which a bar that starts there stands on. Skips the series of
 * other kinds, which composed charts draw beside the bars. */
void x_measure_bars(XStacks *stacks, XFrame *frame, int level) {
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    if (!x_is_bar(series->config)) {
      continue;
    }
    series->x = x_find_axis(frame, 0, chart_get(series->config, "xAxisId"));
    series->y = x_find_axis(frame, 1, chart_get(series->config, "yAxisId"));
    XAxis *values = level ? &frame->x[series->x] : &frame->y[series->y];
    XAxis *names = level ? &frame->y[series->y] : &frame->x[series->x];
    if (!names->band) {
      chart_error("MUI X Charts: bars need a category axis of scaleType \"band\"");
    }
    if (values->band) {
      chart_error("MUI X Charts: bars need a value axis with numbers");
    }
    XSeries domain = x_domain_series(series, values);
    series = &domain;
    zx_value given = series->baseline;
    const int stacked = !x_missing(series->stack);
    const double cut = baseline(given, stacked, -CHART_INFINITY, CHART_INFINITY);
    int long_one = 0;
    for (size_t j = 0; j < series->count; j++) {
      double from, to;
      /* A baseline at an end of the axis, which `min` and `max` give while the domain
       * is still unknown, leaves its own end out and takes its value alone. */
      if (extent(series, j, stacked, cut, &from, &to, NULL)) {
        if (u_is_finite(from) && u_is_finite(to)) {
          x_extend(values, fmin(from, to), fmax(from, to));
          long_one |= from != to;
        } else {
          if (u_is_finite(from)) {
            x_extend(values, from, from);
          }
          if (u_is_finite(to)) {
            x_extend(values, to, to);
          }
          long_one = 1;
        }
      }
    }
    if (series->count && !long_one) {
      x_extend(values, 0, 0);
    }
  }
}

/* The category width, group offset and baseline are shared by every row. */
typedef struct XBarLayout {
  XAxis *names, *values;
  size_t categories;
  int stacked;
  double cut, foot, least, thick, offset;
} XBarLayout;

static XBarLayout bar_layout(XFrame *frame, XStacks *stacks, XSeries *series,
                             int level) {
  XAxis *names = level ? &frame->y[series->y] : &frame->x[series->x];
  XAxis *values = level ? &frame->x[series->x] : &frame->y[series->y];
  zx_value given = series->baseline;
  const int stacked = !x_missing(series->stack);
  const double cut = baseline(given, stacked, values->low, values->high);
  const int even = names->scale.bandwidth == names->scale.step;
  const double gap = even ? 0 : x_number(names->config, "barGapRatio", 0.1);
  const double count = (double)stacks->groups;
  const double thick = names->scale.bandwidth / (count + (count - 1) * gap);
  return (XBarLayout){names,
                      values,
                      chart_count(names->data),
                      stacked,
                      cut,
                      floor(x_place(values->scale, cut) + 0.5),
                      x_number(series->config, "minBarSize", 0),
                      thick,
                      (double)series->group * thick * (1 + gap)};
}

static int place(XFrame *frame, const XBarLayout *layout, XSeries *series, size_t index,
                 int level, XBar *bar) {
  XAxis *names = layout->names, *values = layout->values;
  double value;
  if (index >= layout->categories ||
      !extent(series, index, layout->stacked, layout->cut, &bar->start, &bar->end,
              &value)) {
    return 0;
  }
  const double from = x_place(values->scale, bar->start);
  const double to = x_place(values->scale, bar->end);
  const double band = x_category_row(&names->scale, names->data, index);
  if (!u_is_finite(from) || !u_is_finite(to) || band != band) {
    return 0;
  }
  const double low = floor(fmin(from, to) + 0.5), high = floor(fmax(from, to) + 0.5);
  const double size = bar->start == bar->end ? 0 : fmax(layout->least, high - low);
  const double direction = bar->end != bar->start ? bar->end - bar->start : value;
  /* A bar with a least size grows from its foot. */
  int from_high = level ? direction < 0 : direction > 0;
  if (values->backwards) {
    from_high = !from_high;
  }
  const double at = from_high ? high - size : low;
  const double side = band + layout->offset;
  const double thick = layout->thick, foot = layout->foot;
  bar->series = series;
  bar->index = index;
  bar->value = value;
  bar->x = level ? at : side;
  bar->y = level ? side : at;
  bar->width = level ? size : thick;
  bar->height = level ? thick : size;
  bar->foot_x = foot;
  bar->foot_y = foot;
  bar->way = direction > 0 ? 1 : direction < 0 ? -1 : 0;
  if (values->backwards) {
    bar->way = -bar->way;
  }
  return bar->x <= frame->right && bar->x + bar->width >= frame->left &&
         bar->y <= frame->bottom && bar->y + bar->height >= frame->top;
}

/* Round ends. */

typedef struct XPoint {
  double x, y;
} XPoint;

enum { ARC = 48, OUTLINE = 4 * (ARC + 1) + 8 };

/* The outline of a box, with a radius for each corner from the top left on. */
static size_t rounded_box(const double box[4], const double radius[4], XPoint *points) {
  const double x[] = {box[0], box[2], box[2], box[0]};
  const double y[] = {box[1], box[1], box[3], box[3]};
  size_t count = 0;
  for (int corner = 0; corner < 4; corner++) {
    const double r = radius[corner];
    if (r <= 0) {
      points[count++] = (XPoint){x[corner], y[corner]};
      continue;
    }
    const double cx = x[corner] + (corner == 0 || corner == 3 ? r : -r);
    const double cy = y[corner] + (corner < 2 ? r : -r);
    /* Keep the chord error below 1/32 pixel for typical chart radii. */
    const int steps = (int)fmin(ARC, fmax(8, ceil(M_PI * sqrt(r))));
    for (int step = 0; step <= steps; step++) {
      const double turn = M_PI * (1 + corner * 0.5 + step * 0.5 / steps);
      points[count++] = (XPoint){cx + r * cos(turn), cy + r * sin(turn)};
    }
  }
  return count;
}

/* Keeps the part of an outline on one side of a level or upright line. */
static size_t cut(XPoint *points, size_t count, int upright, double at, int above) {
  XPoint kept[OUTLINE + 4];
  size_t used = 0;
  for (size_t i = 0; i < count; i++) {
    const XPoint a = points[i], b = points[(i + 1) % count];
    const double from = (upright ? a.x : a.y) - at, to = (upright ? b.x : b.y) - at;
    const int inside = above ? from >= 0 : from <= 0;
    if (inside && used < OUTLINE + 4) {
      kept[used++] = a;
    }
    if (((from < 0 && to > 0) || (from > 0 && to < 0)) && used < OUTLINE + 4) {
      const double part = from / (from - to);
      kept[used++] = (XPoint){a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part};
    }
  }
  used = used > OUTLINE ? OUTLINE : used;
  for (size_t i = 0; i < used; i++) {
    points[i] = kept[i];
  }
  return used;
}

/* Each category has one outline per stack. Keep the original bounds of
 * intersecting segments so the plot edge cuts through a rounded end. */
typedef struct XBarMask {
  double left, top, right, bottom;
  int ways, initialized;
} XBarMask;

static void include_bar(XBarMask *mask, const XBar *bar) {
  const double right = bar->x + bar->width, bottom = bar->y + bar->height;
  if (!mask->initialized) {
    *mask = (XBarMask){bar->x, bar->y, right, bottom, 0, 1};
  } else {
    mask->left = fmin(mask->left, bar->x);
    mask->top = fmin(mask->top, bar->y);
    mask->right = fmax(mask->right, right);
    mask->bottom = fmax(mask->bottom, bottom);
  }
  mask->ways |= bar->way > 0 ? 1 : bar->way < 0 ? 2 : 0;
}

static zx_value round_bar(XBar bar, const XBarMask *mask, int level, double radius,
                          zx_value outline) {
  double box[] = {mask->left, mask->top, mask->right, mask->bottom};
  const int ways = mask->ways;
  double r = fmin(radius, (level ? box[3] - box[1] : box[2] - box[0]) / 2);
  if (ways == 3) {
    r = fmin(r, (level ? box[2] - box[0] : box[3] - box[1]) / 2);
  }
  /* Only outer ends are round. */
  const double up = ways & 1 ? r : 0, down = ways & 2 ? r : 0;
  const double upright[] = {up, up, down, down}, along[] = {down, up, up, down};
  /* A stack that is shorter than its round end shows the end of a longer one. */
  if (ways == 1 && !level) {
    box[3] = fmax(box[3], box[1] + r);
  } else if (ways == 2 && !level) {
    box[1] = fmin(box[1], box[3] - r);
  } else if (ways == 1) {
    box[0] = fmin(box[0], box[2] - r);
  } else if (ways == 2) {
    box[2] = fmax(box[2], box[0] + r);
  }
  XPoint points[OUTLINE + 4];
  size_t used = rounded_box(box, level ? along : upright, points);
  used = cut(points, used, 1, bar.x, 1);
  used = cut(points, used, 1, bar.x + bar.width, 0);
  used = cut(points, used, 0, bar.y, 1);
  used = cut(points, used, 0, bar.y + bar.height, 0);
  ChartText path = {zxv_undefined(), 0};
  for (size_t i = 0; i < used; i++) {
    if (!u_is_undefined(outline)) {
      u_push(outline, zxv_number(points[i].x));
      u_push(outline, zxv_number(points[i].y));
    }
    chart_append(&path, i ? "L" : "M");
    chart_append_point(&path, points[i].x, ",", points[i].y);
  }
  chart_append(&path, used ? "Z" : "");
  return chart_finish(&path);
}

static zx_value bar_at(zx_value hits, double x, double y) {
  for (size_t i = u_length(hits); i > 0; i--) {
    zx_value hit = u_at(hits, i - 1);
    if (x < u_at_number(hit, 0) || x > u_at_number(hit, 2) || y < u_at_number(hit, 1) ||
        y > u_at_number(hit, 3)) {
      continue;
    }
    zx_value outline = u_at(hit, 4);
    if (u_is_undefined(outline) || x_path_hit(outline, x, y, 1, 0)) {
      return zxv_record("type", zxv_string("bar"), "seriesId", u_at(hit, 5),
                        "dataIndex", u_at(hit, 6));
    }
  }
  return zxv_null();
}

static zx_value bar_pick(zx_value hits, zx_value args) {
  return bar_at(hits, u_at_number(args, 0), u_at_number(args, 1));
}

static zx_value bar_hover(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), box = chart_bounds(u_at(self, 1)),
           hits = u_at(self, 2);
  double x = u_num(event, "clientX") - x_number(box, "x", 0),
         y = u_num(event, "clientY") - x_number(box, "y", 0);
  return x_hover_change(u_at(self, 0), bar_at(hits, x, y));
}

static zx_value bar_leave(zx_value props, zx_value args) {
  (void)args;
  return x_hover_change(props, zxv_null());
}

/* A bar, cut at the edges of the plot. */
static zx_value draw_bar(XFrame *frame, XBar bar, const XBarMask *mask, double radius,
                         int level, zx_value color, zx_value class_name, zx_value click,
                         int state, zx_value hits) {
  zx_value props, outline = zxv_undefined();
  const double left = fmax(bar.x, frame->left), top = fmax(bar.y, frame->top);
  const double right = fmin(bar.x + bar.width, frame->right);
  const double bottom = fmin(bar.y + bar.height, frame->bottom);
  const int whole = left == bar.x && top == bar.y;
  const char *tag = "rect";
  if (radius > 0 && bar.width > 0 && bar.height > 0) {
    bar.width = fmax(0, right - left);
    bar.height = fmax(0, bottom - top);
    bar.x = left;
    bar.y = top;
    if (!u_is_undefined(hits) && !bar.series->hidden) {
      outline = zxv_array();
    }
    props = zxv_record("d", round_bar(bar, mask, level, radius, outline), "stroke",
                       zxv_string("none"), "fill", color, "className", class_name);
    tag = "path";
  } else {
    /* Nothing is cut from most bars, whose numbers stay as they were counted. */
    const double width =
        whole && right == bar.x + bar.width ? bar.width : fmax(0, right - left);
    const double height =
        whole && bottom == bar.y + bar.height ? bar.height : fmax(0, bottom - top);
    props = zxv_record("x", zxv_number(left), "y", zxv_number(top), "width",
                       zxv_number(width), "height", zxv_number(height), "stroke",
                       zxv_string("none"), "fill", color, "className", class_name);
  }
  x_emphasis_attrs(props, state, 0.3, 120);
  if (!bar.series->hidden && u_is_function(click)) {
    x_item_click(props, click, "bar", bar.series->id, bar.index);
  }
  if (!u_is_undefined(hits) && !bar.series->hidden && right > left && bottom > top) {
    u_push(hits, zxv_list(zxv_number(left), zxv_number(top), zxv_number(right),
                          zxv_number(bottom), outline, bar.series->id,
                          zxv_number(bar.index)));
  }
  return u_element(zxv_string(tag), props, zxv_array());
}

static zx_value bar_text(XBar bar, zx_value label) {
  if (u_is_function(label)) {
    zx_value item = zxv_record("seriesId", bar.series->id, "dataIndex",
                               zxv_number(bar.index), "value", zxv_number(bar.value));
    zx_value size =
        zxv_record("height", zxv_number(bar.height), "width", zxv_number(bar.width));
    return zxv_call2(label, item, zxv_record("bar", size));
  }
  if (bar.value == 0 && (bar.width == 0 || bar.height == 0)) {
    return zxv_undefined();
  }
  return zxv_to_string(zxv_number(bar.value));
}

static zx_value draw_label(XBar bar, int level) {
  enum { AWAY = 4 };

  zx_value text = bar_text(bar, chart_get(bar.series->config, "barLabel"));
  if (!zxv_truth(text)) {
    return zxv_undefined();
  }
  XText style = {14, 400, 0, "middle", "central", "MuiBarChart-label", zxv_undefined()};
  double x = bar.x + bar.width / 2, y = bar.y + bar.height / 2;
  if (u_is(chart_get(bar.series->config, "barLabelPlacement"), "outside")) {
    if (level) {
      const int left = bar.x < bar.foot_x;
      x = left ? bar.x - AWAY : bar.x + bar.width + AWAY;
      style.anchor = left ? "end" : "start";
    } else {
      const int above = bar.y < bar.foot_y;
      y = above ? bar.y - AWAY : bar.y + bar.height + AWAY;
      style.baseline = above ? "auto" : "hanging";
    }
  }
  zx_value label = x_text(style, zxv_to_string(text), x, y);
  u_number(u_get(label, "props"), "width", bar.width);
  u_number(u_get(label, "props"), "height", bar.height);
  return label;
}

static zx_value series_group(XSeries *series, const char *class_name, zx_value nodes) {
  zx_value group = u_node("g", class_name, nodes);
  u_attr(group, "data-series", series->id);
  return group;
}

/* The series one after the other, by stacks. */
static XSeries *next_series(XStacks *stacks, size_t *group, size_t *index) {
  while (*group < stacks->groups) {
    while (*index < stacks->count) {
      XSeries *series = &stacks->series[(*index)++];
      if (series->group == *group) {
        return series;
      }
    }
    (*group)++;
    *index = 0;
  }
  return NULL;
}

/* The layout of the bars of a chart: across, which turns everything around. */
int x_layout(zx_value props) {
  zx_value layout = chart_get(props, "layout"), series = chart_get(props, "series");
  if (!x_missing(layout)) {
    return u_is(layout, "horizontal");
  }
  for (size_t i = 0; i < chart_count(series); i++) {
    if (u_is(chart_get(u_at(series, i), "layout"), "horizontal")) {
      return 1;
    }
  }
  return 0;
}

/* The bars of a chart, grouped by their stacks, for the chart and the plot. */
static void batch_bar(ChartText *path, XBar b, int level, double radius) {
  double r = fmin(radius, fmin(b.width, b.height) / 2);
  double positive = b.way > 0 ? r : 0, negative = b.way < 0 ? r : 0;
  double corners[] = {level ? negative : positive, positive,
                      level ? positive : negative, negative};
  chart_append(path, "M");
  chart_append_point(path, b.x + corners[0], ",", b.y);
  for (int i = 0; i < 4; i++) {
    double next = corners[(i + 1) % 4];
    chart_append(path, i % 2 ? "v" : "h");
    chart_append_number(path, (i < 2 ? 1 : -1) *
                                  ((i % 2 ? b.height : b.width) - corners[i] - next));
    chart_append(path, "a");
    chart_append_point(path, next, ",", next);
    chart_append(path, " 0 0 1 ");
    chart_append_point(path, i == 1 || i == 2 ? -next : next, ",",
                       i < 2 ? next : -next);
  }
  chart_append(path, "Z");
}

static zx_value batch_click(zx_value self, zx_value args) {
  zx_value event = u_at(args, 0), box = chart_bounds(u_at(self, 1));
  zx_value item = bar_at(u_at(self, 2), u_num(event, "clientX") - x_number(box, "x", 0),
                         u_num(event, "clientY") - x_number(box, "y", 0));
  if (!x_missing(item)) {
    return zxv_call2(u_at(self, 0), event, item);
  }
  return zxv_undefined();
}

static zx_value draw_bars(XFrame *frame, XStacks *stacks, int level, zx_value hits) {
  XHighlight highlight = x_highlight(frame->props, "bar");
  size_t capacity = 0;
  for (size_t i = 0; i < stacks->count; i++) {
    capacity += stacks->series[i].count;
  }
  XBar *bars = chart_allocate(capacity, sizeof *bars);
  const double radius = x_number(frame->props, "borderRadius", 0);
  XBarMask *masks = radius > 0
                        ? chart_allocate(stacks->groups * stacks->length, sizeof *masks)
                        : NULL;
  size_t *starts = chart_allocate(stacks->count + 1, sizeof *starts);
  zx_value focus = chart_get(frame->props, "__keyboard"),
           visible = chart_get(focus, "visible");
  size_t active = x_missing(visible) ? stacks->count : (size_t)u_int(visible, 0);
  size_t count = 0;
  for (size_t i = 0; i < stacks->count; i++) {
    XSeries *series = &stacks->series[i];
    starts[i] = count;
    if (!series->count) {
      continue;
    }
    size_t selected =
        i == active && !series->hidden ? (size_t)u_int(visible, 1) : series->count;
    const XBarLayout layout = bar_layout(frame, stacks, series, level);
    for (size_t j = 0; j < series->count; j++) {
      if (place(frame, &layout, series, j, level, &bars[count])) {
        if (j == selected) {
          XBar b = bars[count];
          x_focus_rect(focus, b.x - 3, b.y - 3, b.width + 6, b.height + 6);
        }
        if (masks) {
          include_bar(&masks[series->group * stacks->length + j], &bars[count]);
        }
        count++;
      }
    }
  }
  starts[stacks->count] = count;
  zx_value tooltip = chart_get(chart_get(frame->props, "slotProps"), "tooltip");
  if (u_is(chart_get(tooltip, "anchor"), "node")) {
    zx_value selected = chart_get(frame->props, "tooltipItem");
    if (u_is_undefined(selected)) {
      selected = chart_get(frame->props, "__itemHover");
    }
    for (size_t i = 0; i < count; i++) {
      XBar b = bars[i];
      if (zxv_equal(b.series->id, chart_get(selected, "seriesId")) &&
          x_number(selected, "dataIndex", -1) == b.index) {
        u_set(frame->props, "__tipBounds",
              zxv_record("x", zxv_number(b.x), "y", zxv_number(b.y), "width",
                         zxv_number(b.width), "height", zxv_number(b.height)));
        break;
      }
    }
  }
  zx_value groups = zxv_array(), labels = zxv_array();
  zx_value click = chart_get(frame->props, "onItemClick");
  size_t group = 0, at = 0;
  XSeries *series;
  while ((series = next_series(stacks, &group, &at))) {
    zx_value nodes = zxv_array(), texts = zxv_array(), color_class;
    zx_value color = x_color(frame->props, series->config, series->index, &color_class);
    zx_value getter = chart_get(series->config, "colorGetter");
    XAxis *values = level ? &frame->x[series->x] : &frame->y[series->y];
    XAxis *names = level ? &frame->y[series->y] : &frame->x[series->x];
    const int mapped =
        u_is_function(getter) || values->colors.count || names->colors.count;
    zx_value class_name = zxv_string("MuiBarChart-element");
    if (!mapped) {
      class_name = zxv_concat(class_name, color_class);
    }
    XBatch batch = {0};
    int batched = u_is(chart_get(frame->props, "renderer"), "svg-batch");
    const int labelled = zxv_truth(chart_get(series->config, "barLabel"));
    for (size_t i = starts[series->index]; i < starts[series->index + 1]; i++) {
      size_t row = bars[i].index;
      zx_value fill =
          mapped ? x_axis_color(values, names, series->data, row, getter, color)
                 : color;
      const XBarMask *mask = masks ? &masks[group * stacks->length + row] : NULL;
      int state = x_emphasis(&highlight, series->index, row);
      if (batched) {
        XBar bar = bars[i];
        if (!series->hidden) {
          if (!u_is_undefined(hits)) {
            u_push(hits, zxv_list(zxv_number(bar.x), zxv_number(bar.y),
                                  zxv_number(bar.x + bar.width),
                                  zxv_number(bar.y + bar.height), zxv_undefined(),
                                  series->id, zxv_number(row)));
          }
          batch_bar(batch_mark(&batch, nodes, fill, state), bar, level, radius);
        }
      } else {
        u_push(nodes, draw_bar(frame, bars[i], mask, radius, level, fill, class_name,
                               click, state, hits));
      }
      zx_value text = labelled ? draw_label(bars[i], level) : zxv_undefined();
      if (!u_is_undefined(text)) {
        x_emphasis_attrs(u_get(text, "props"), state, 0.3, 0);
        if (series->hidden) {
          u_number(u_get(text, "props"), "fill-opacity", 0);
        }
        u_push(texts, text);
      }
    }
    batch_flush(&batch, nodes);
    u_push(groups, series_group(series, "MuiBarChart-series", nodes));
    if (labelled) {
      u_push(labels, series_group(series, "MuiBarChart-seriesLabels", texts));
    }
  }
  free(starts);
  free(masks);
  free(bars);
  for (size_t i = 0; i < u_length(labels); i++) {
    u_push(groups, u_at(labels, i));
  }
  return u_node("g", "MuiBarChart-root", groups);
}

zx_value x_draw_bars(XFrame *frame, XStacks *stacks, int level) {
  return draw_bars(frame, stacks, level, zxv_undefined());
}

static zx_value draw(zx_value self, zx_value args) {
  (void)args;
  zx_value props = u_at(self, 0);
  const int level = x_layout(props);
  XStacks stacks = x_stacks_of(props, "diverging", 0);
  XFrame frame;
  if (!x_open(&frame, self, level, stacks.length)) {
    x_stacks_free(&stacks);
    return zxv_array();
  }
  x_measure_bars(&stacks, &frame, level);
  x_scales(&frame);
  int empty = 1;
  for (size_t i = 0; i < stacks.count; i++) {
    empty &= !stacks.series[i].count;
  }
  zx_value keyboard = chart_get(props, "__keyboard");
  int hover = u_is_function(chart_get(props, "__setItemHover"));
  int pick = stacks.count > 1 && !x_missing(keyboard);
  zx_value click = chart_get(props, "onItemClick");
  int batch_events =
      u_is(chart_get(props, "renderer"), "svg-batch") && u_is_function(click);
  zx_value hits = hover || pick || batch_events ? zxv_array() : zxv_undefined();
  zx_value nodes = zxv_list(x_grid(&frame), draw_bars(&frame, &stacks, level, hits));
  zx_value overlay = x_overlay(&frame, empty), axes = x_axes(&frame);
  if (!u_is_undefined(overlay)) {
    u_push(nodes, overlay);
  }
  x_axis_highlights(&frame, nodes, 0, level);
  for (size_t i = 0; i < u_length(axes); i++) {
    u_push(nodes, u_at(axes, i));
  }
  ChartText box = {zxv_undefined(), 0};
  chart_append(&box, "0 0 ");
  chart_append_point(&box, frame.width, " ", frame.height);
  x_gradients(&frame, nodes);
  zx_value svg = x_svg_layer(props, nodes);
  if (batch_events) {
    u_attr(svg, "onClick", zxv_bind(batch_click, zxv_list(click, frame.id, hits)));
  }
  if (pick) {
    u_set(keyboard, "pick", zxv_bind(bar_pick, hits));
  }
  if (hover) {
    zx_value move = zxv_bind(bar_hover, zxv_list(props, u_at(self, 1), hits));
    x_hover_events(props, svg, move, zxv_bind(bar_leave, props));
  }
  x_axis_events(&frame, svg, &stacks);
  u_attr(svg, "viewBox", chart_finish(&box));
  u_number(u_get(svg, "props"), "width", frame.width);
  u_number(u_get(svg, "props"), "height", frame.height);
  u_attr(svg, "aria-hidden", zxv_string("true"));
  x_close(&frame);
  x_stacks_free(&stacks);
  return zxv_list(svg);
}

/* The plot of bars that a composed chart names among its children. The container
 * gives it the props of the whole chart, its id and the size of its surface. The
 * axes hold the lines of the chart too, so that both stand on the same numbers. */
static zx_value bar_plot_draw(zx_value props) {
  zx_value self = zxv_list(props, u_get(props, "__id"), u_get(props, "__size"));
  const int level = x_layout(props);
  XStacks stacks = x_stacks_of(props, "diverging", 0);
  XFrame frame;
  if (!x_open(&frame, self, level, stacks.length)) {
    x_stacks_free(&stacks);
    return zxv_undefined();
  }
  x_measure_bars(&stacks, &frame, level);
  XStacks lines = x_stacks_of(props, "none", 1);
  x_measure_lines(&lines, &frame);
  x_stacks_free(&lines);
  x_scales(&frame);
  zx_value root = x_draw_bars(&frame, &stacks, level);
  x_close(&frame);
  x_stacks_free(&stacks);
  return root;
}

static zx_value bar_plot_render(zx_value hooks, zx_value args) {
  (void)hooks;
  return bar_plot_draw(u_at(args, 0));
}

/* One component, so that a JSX child of the container holds a node of its own
 * instead of being drawn at once, without the axes. */
static zx_value bar_plot_component;

zx_value x_bar_plot(zx_value props) {
  if (!zxv_truth(bar_plot_component)) {
    bar_plot_component = zxv_call1(zxv_import("ziran/react", "component"),
                                   zxv_bind(bar_plot_render, zxv_undefined()));
  }
  return zxv_call1(bar_plot_component, props);
}

static zx_value bar_chart(zx_value hooks, zx_value args) {
  zx_value props = x_visibility(u_at(args, 0), hooks, "bar");
  props = x_axis_hover(props, hooks, 0);
  props = x_hover(props, hooks, zxv_string("bar"));
  return x_chart(props, hooks, zxv_string("bar"), draw,
                 "MuiChartsWrapper-root MuiBarChart-wrapper");
}

/* One component for every chart, so that each keeps its own id. */
static zx_value bar_chart_component;

zx_value x_bar_chart(zx_value props) {
  if (!zxv_truth(bar_chart_component)) {
    zx_value hooks = zxv_record("id", zxv_import("ziran/react", "useId"), "state",
                                zxv_import("ziran/react", "useState"));
    bar_chart_component =
        zxv_call1(zxv_import("ziran/react", "component"), zxv_bind(bar_chart, hooks));
  }
  return zxv_call1(bar_chart_component, props);
}
