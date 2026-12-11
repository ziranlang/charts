#include "view.h"

#include <math.h>
#include <stdlib.h>

zx_value chart_value(zx_value props, const char *name) {
  zx_value value = chart_get(props, name);
  return u_is_function(value) ? zxv_call0(value) : value;
}

zx_value chart_text_join(zx_value first, const char *separator, zx_value last) {
  return zxv_concat(u_suffix(chart_display_text(first), separator),
                    chart_display_text(last));
}

zx_value chart_id(zx_value id, const char *suffix) {
  return u_suffix(chart_display_text(id), suffix);
}

zx_value chart_point_id(zx_value id, size_t index) {
  return u_number_suffix(chart_id(id, "-point-"), index, "");
}

zx_value chart_bounds(zx_value id) {
  zx_value capabilities = zxv_ui_capabilities();
  return zxv_truth(u_get(capabilities, "bounds")) ? zxv_bounds(chart_display_text(id))
                                                  : zxv_undefined();
}

int chart_visible(zx_value plot) {
  if (!zxv_truth(u_get(zxv_ui_capabilities(), "viewport"))) {
    return 0;
  }
  zx_value box = chart_bounds(plot);
  double y = chart_number(box, "y");
  return y < chart_number(zxv_viewport(), "height") &&
         y + chart_number(box, "height") > 0;
}

int chart_plot_point(zx_value plot, zx_value event, double width, double height,
                     ChartCoordinate *point) {
  zx_value box = chart_bounds(plot);
  double box_width = chart_number(box, "width");
  double box_height = chart_number(box, "height");
  if (!(box_width > 0 && box_height > 0 && width > 0 && height > 0)) {
    return 0;
  }
  /* SVG viewBox uses centered, uniform scaling. Its origin includes the margin. */
  double scale = chart_min(box_width / width, box_height / height);
  double x = chart_number(event, "clientX") - chart_number(box, "x");
  double y = chart_number(event, "clientY") - chart_number(box, "y");
  point->x = (x - (box_width - width * scale) / 2) / scale - 4;
  point->y = (y - (box_height - height * scale) / 2) / scale - 4;
  return u_is_finite(point->x) && u_is_finite(point->y);
}

zx_value chart_view_box(double width, double height) {
  ChartText text = {zxv_undefined(), 0};
  chart_append(&text, "-4 -4 ");
  chart_append_point(&text, width, " ", height);
  return chart_finish(&text);
}

zx_value chart_paragraph(zx_value value) {
  return chart_element("p", NULL, 0, &value, 1);
}

zx_value chart_div(const char *class_name, const zx_value *children, size_t count) {
  ChartProperty style = {"className", zxv_string(class_name)};
  return chart_element("div", &style, 1, children, count);
}

zx_value chart_scale(zx_value top, zx_value bottom, double axis, double height) {
  ChartProperty properties[] = {{"className", zxv_string("value-chart-scale")},
                                {"width", zxv_number(axis)},
                                {"height", zxv_number(height)}};
  zx_value children[] = {chart_paragraph(top), chart_div("value-chart-space", NULL, 0),
                         chart_paragraph(bottom)};
  return chart_element("div", properties, CHART_COUNT(properties), children,
                       CHART_COUNT(children));
}

zx_value chart_dates(zx_value first, zx_value last) {
  zx_value children[] = {chart_paragraph(first),
                         chart_div("value-chart-space", NULL, 0),
                         chart_paragraph(last)};
  return chart_div("value-chart-dates", children, CHART_COUNT(children));
}

zx_value chart_detail(zx_value id, zx_value detail) {
  ChartProperty properties[] = {{"id", chart_id(id, "-detail")},
                                {"className", zxv_string("value-chart-detail")},
                                {"aria-live", zxv_string("polite")}};
  return chart_element("p", properties, CHART_COUNT(properties), &detail, 1);
}

static zx_value grid_line(double y, double width) {
  ChartProperty properties[] = {{"x1", zxv_number(0)},
                                {"y1", zxv_number(y)},
                                {"x2", zxv_number(width)},
                                {"y2", zxv_number(y)}};
  return chart_element("line", properties, CHART_COUNT(properties), NULL, 0);
}

zx_value chart_grid(double width, double height, zx_value separators) {
  ChartProperty properties[] = {{"stroke", zxv_string("#dedede")},
                                {"stroke-width", zxv_number(1)},
                                {"fill", zxv_string("none")},
                                {"aria-hidden", zxv_string("true")}};
  ChartProperty cuts = {"points", chart_grid_points(separators, height)};
  zx_value children[] = {grid_line(0, width), grid_line(height, width),
                         chart_element("polyline", &cuts, 1, NULL, 0)};
  return chart_element("g", properties, CHART_COUNT(properties), children,
                       u_is_undefined(separators) ? 2 : 3);
}

ChartView chart_view(zx_value self) {
  return (ChartView){u_at(self, 0), u_at(self, 1), u_at(self, 2)};
}

static zx_value constant(zx_value self, zx_value args) {
  (void)args;
  return self;
}

static zx_value clear(zx_value self, zx_value args) {
  (void)args;
  return zxv_boolean(
      chart_clear(u_at(self, 0), u_at(self, 1), zxv_truth(u_at(self, 2))));
}

zx_value chart_leave(ChartView view) {
  zx_value captures[] = {view.state, chart_get(view.props, "id"), zxv_boolean(1)};
  return zxv_bind(clear, u_array(captures, CHART_COUNT(captures)));
}

zx_value chart_tooltip(ChartView view, zx_value text, ChartCoordinate point) {
  zx_value id = chart_get(view.props, "id");
  zx_value open = zxv_boolean(zxv_is_string(text) && u_length(text) != 0);
  zx_value location = chart_coordinate(point);
  zx_value captures[] = {view.state, id, zxv_boolean(0)};
  ChartProperty properties[] = {
      {"id", chart_id(id, "-tooltip")},
      {"anchor", chart_id(id, "-plot")},
      {"within", id},
      {"open", zxv_bind(constant, open)},
      {"text", zxv_bind(constant, text)},
      {"point", zxv_bind(constant, location)},
      {"onClose", zxv_bind(clear, u_array(captures, CHART_COUNT(captures)))}};
  zx_value props = chart_object(properties, CHART_COUNT(properties));
  return zxv_call1(view.tooltip, props);
}

zx_value chart_root(zx_value props, zx_value tooltip, const char *class_name,
                    zx_value (*render)(zx_value, zx_value)) {
  if (!u_is_object(props) || !u_is_function(tooltip)) {
    chart_error("chart view requires chart props and a tooltip component");
  }
  zx_value captures[] = {chart_shared_state(), props, tooltip};
  zx_value content = zxv_bind(render, u_array(captures, CHART_COUNT(captures)));
  ChartProperty properties[] = {{"id", chart_get(props, "id")},
                                {"className", zxv_string(class_name)},
                                {"role", zxv_string("group")},
                                {"aria-label", chart_get(props, "label")},
                                {"width", chart_get(props, "width")}};
  return chart_element("div", properties, CHART_COUNT(properties), &content, 1);
}
