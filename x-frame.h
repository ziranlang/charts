#ifndef ZIRAN_CHARTS_X_FRAME_H
#define ZIRAN_CHARTS_X_FRAME_H

#include "view.h"
#include "x-scale.h"

/* What the charts of MUI X share: sizes, axes with their ticks and titles, the grid,
 * the legend and the surface. */

enum { X_NONE, X_START, X_END }; /* Bottom or left, and top or right. */

typedef struct XAxis {
  zx_value config, id, data;
  int upright, band, point, logarithmic, position, backwards;
  int measured_data; /* Shared numeric domain has already been scanned. */
  size_t selected;   /* One-based axis highlight row, zero if absent. */
  double size, offset;
  double low, high, ticks; /* Numbers of a value axis, and how many ticks fit. */
  XScale scale;
  XMap colors;
} XAxis;

enum { X_NORMAL, X_HIGHLIGHT, X_FADE };

typedef struct XHighlight {
  size_t series;
  double row;
  int whole, item, global, local;
} XHighlight;

XHighlight x_highlight(zx_value props, const char *type);
int x_emphasis(const XHighlight *scope, size_t series, double row);
void x_emphasis_attrs(zx_value props, int state, double opacity, int brightness);

typedef struct XFrame {
  XHighlight highlight;
  zx_value props, id;
  double width, height;
  double left, top, right, bottom; /* The edges of the plot. */
  XAxis *x, *y;
  size_t x_count, y_count;
} XFrame;

/* Text that a chart draws itself. */
typedef struct XText {
  double size, weight, angle;
  const char *anchor, *baseline, *class_name;
  zx_value style; /* The style of the caller, over all of this. */
} XText;

typedef zx_value (*XDraw)(zx_value self, zx_value args);

zx_value x_or(zx_value value, zx_value otherwise);
int x_missing(zx_value value);
double x_number(zx_value props, const char *name, double otherwise);
zx_value x_dataset(zx_value dataset, zx_value config);
void x_text_size(zx_value text, double size, double weight, double *width,
                 double *height);
zx_value x_text(XText style, zx_value text, double x, double y);

int x_open(XFrame *frame, zx_value self, int categories_upright, size_t length);
/* Lines share the frame with the bars, but their level axis is one of points,
 * which have no width, unless a scaleType says otherwise. */
int x_open_points(XFrame *frame, zx_value self, size_t length);
size_t x_find_axis(XFrame *frame, int upright, zx_value id);
void x_extend(XAxis *axis, double low, double high);
void x_gradients(XFrame *frame, zx_value nodes);
void x_z_gradient(XFrame *frame, zx_value nodes, zx_value id, const XMap *colors);
zx_value x_gradient_paint(XFrame *frame, XAxis *names, XAxis *values);
void x_scales(XFrame *frame);
void x_axis_highlights(XFrame *frame, zx_value nodes, int lines, int horizontal);
void x_close(XFrame *frame);

zx_value x_grid(XFrame *frame);
zx_value x_grid_with(XFrame *frame, int vertical, int horizontal);
zx_value x_axes(XFrame *frame);
zx_value x_draw_axis(XFrame *frame, XAxis *axis, zx_value options);
void x_polar_overlay(zx_value props, zx_value nodes, double x, double y);
zx_value x_overlay(XFrame *frame, int empty);
int x_path_hit(zx_value points, double x, double y, int closed, double radius);
void x_item_click(zx_value props, zx_value callback, const char *type,
                  zx_value series_id, size_t index);
zx_value x_series_id(zx_value series, size_t index);
zx_value x_svg_layer(zx_value props, zx_value nodes);
zx_value x_radar_axis(zx_value props, zx_value event, size_t row);
zx_value x_hover(zx_value props, zx_value hooks, zx_value kind);
zx_value x_tooltip(zx_value props, zx_value kind, zx_value slice);
void x_focus_select(zx_value props, zx_value id, size_t row);
void x_focus_rect(zx_value focus, double x, double y, double width, double height);
void x_hover_events(zx_value props, zx_value svg, zx_value move, zx_value leave);
zx_value x_hover_change(zx_value props, zx_value item);
zx_value x_visibility(zx_value props, zx_value hooks, const char *type);
int x_series_hidden(zx_value props, zx_value id);
zx_value x_legend_entry(zx_value props, zx_value series_id, zx_value data_index,
                        size_t index, zx_value label, zx_value type, zx_value color,
                        zx_value class_name, int hidden);
zx_value x_legend_list(zx_value props, zx_value items, int pie);
zx_value x_palette(zx_value props);
zx_value x_color(zx_value props, zx_value series, size_t index, zx_value *class_name);
zx_value x_axis_color(const XAxis *values, const XAxis *names, zx_value data,
                      size_t row, zx_value getter, zx_value color);
zx_value x_item_color(zx_value getter, zx_value color, zx_value value, size_t index);
zx_value x_label(zx_value series, const char *place);
zx_value x_category(XAxis *axis, zx_value value);
zx_value x_chart(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                 const char *root);
zx_value x_chart_marks(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                       const char *root, int lines);
/* Build the default legend only when its slot is visible and not overridden. */
typedef zx_value (*XLegend)(zx_value props);
zx_value x_chart_custom(zx_value props, zx_value hooks, zx_value kind, XDraw draw,
                        const char *root, XLegend default_legend, int pie);

#endif
