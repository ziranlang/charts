#include "chart.h"

#include <stdlib.h>

zx_value chart_get(zx_value value, const char *name) {
  return u_is_object(value) ? u_get(value, name) : zxv_undefined();
}

size_t chart_count(zx_value array) {
  return zxv_is_array(array) ? u_length(array) : 0;
}

zx_value chart_at(zx_value array, size_t index) {
  return index < chart_count(array) ? u_at(array, index) : zxv_undefined();
}

double chart_number(zx_value value, const char *name) {
  zx_value number = chart_get(value, name);
  return zxv_is_number(number) ? zxv_as_number(number) : 0.0 / 0.0;
}

int chart_equal(zx_value left, zx_value right) {
  return zxv_is_string(left) && zxv_is_string(right) && zxv_equal(left, right);
}

int chart_is(zx_value value, const char *text) {
  return u_is(value, text);
}

size_t chart_slot(double value, size_t count) {
  return value >= 0 && value < (double)count && value == u_trunc(value) ? (size_t)value
                                                                        : count;
}

void chart_error(const char *message) {
  zxv_throw(zxv_string(message));
}

void *chart_allocate(size_t count, size_t size) {
  void *memory = calloc(count ? count : 1, size);
  if (!memory) {
    chart_error("out of memory building a chart");
  }
  return memory;
}

void chart_append_value(ChartText *text, zx_value part) {
  if (!text->length) {
    text->parts = zxv_array();
  }
  u_push(text->parts, part);
  text->length++;
}

void chart_append(ChartText *text, const char *part) {
  chart_append_value(text, zxv_string(part));
}

void chart_append_number(ChartText *text, double number) {
  chart_append_value(text, zxv_to_string(zxv_number(number)));
}

void chart_append_point(ChartText *text, double x, const char *separator, double y) {
  chart_append_number(text, x);
  chart_append(text, separator);
  chart_append_number(text, y);
}

zx_value chart_finish(ChartText *text) {
  if (!text->length) {
    return zxv_string("");
  }
  /* Merge adjacent pieces in passes to avoid copying a growing path per mark. */
  size_t count = text->length;
  while (count > 1) {
    size_t merged = 0;
    for (size_t i = 0; i < count; i += 2) {
      zx_value part = u_at(text->parts, i);
      if (i + 1 < count) {
        part = zxv_concat(part, u_at(text->parts, i + 1));
      }
      zxv_set(text->parts, zxv_number(merged++), part);
    }
    count = merged;
  }
  return u_at(text->parts, 0);
}

zx_value chart_display_text(zx_value value) {
  zx_value text = zxv_to_string(value);
  size_t length = u_length(text), end = length, start = 0;
  ChartText normalized = {zxv_undefined(), 0};
  /* Labels and IDs passed through the native UTF-8 C string boundary. */
  for (size_t i = 0; i < length; i++) {
    unsigned unit = u_code(text, i);
    if (!unit) {
      end = i;
      break;
    }
    if (unit < 0xd800 || unit > 0xdfff) {
      continue;
    }
    if (unit <= 0xdbff && i + 1 < length) {
      unsigned next = u_code(text, i + 1);
      if (next >= 0xdc00 && next <= 0xdfff) {
        i++;
        continue;
      }
    }
    if (start < i) {
      chart_append_value(&normalized,
                         zxv_method2(text, "slice", zxv_number(start), zxv_number(i)));
    }
    chart_append_value(&normalized, zxv_char(0xfffd));
    start = i + 1;
  }
  if (!normalized.length && end == length) {
    return text;
  }
  if (start < end) {
    chart_append_value(&normalized,
                       zxv_method2(text, "slice", zxv_number(start), zxv_number(end)));
  }
  return chart_finish(&normalized);
}

zx_value chart_object(const ChartProperty *properties, size_t count) {
  zx_value object = zxv_object();
  for (size_t i = 0; i < count; i++) {
    u_set(object, properties[i].name, properties[i].value);
  }
  return object;
}

zx_value chart_element(const char *tag, const ChartProperty *properties,
                       size_t property_count, const zx_value *children,
                       size_t child_count) {
  zx_value node = zxv_object();
  u_set(node, "tag", zxv_string(tag));
  u_set(node, "props", chart_object(properties, property_count));
  u_set(node, "children", u_array(children, child_count));
  return node;
}

zx_value chart_coordinate(ChartCoordinate point) {
  ChartProperty properties[] = {{"x", zxv_number(point.x)}, {"y", zxv_number(point.y)}};
  return chart_object(properties, 2);
}

double chart_candle_body_width(double width, double count) {
  return chart_max(1, chart_min(13, floor(width / count) - 2));
}
