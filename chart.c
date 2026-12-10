#include "chart.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

ZxValue chart_get(ZxRuntime *runtime, ZxValue value, const char *name) {
  if (value.type == ZX_OBJECT) {
    for (size_t i = 0; i < value.heap->length; i++) {
      if (chart_is(value.heap->keys[i], name)) {
        return value.heap->items[i];
      }
    }
  } else if (value.type == ZX_TABLE) {
    return zx_get(runtime, value, zx_utf8(runtime, name));
  }
  return zx_void();
}

size_t chart_count(ZxValue array) {
  return array.type == ZX_ARRAY ? array.heap->length : 0;
}

ZxValue chart_at(ZxValue array, size_t index) {
  return index < chart_count(array) ? array.heap->items[index] : zx_void();
}

double chart_number(ZxRuntime *runtime, ZxValue value, const char *name) {
  ZxValue number = chart_get(runtime, value, name);
  return number.type == ZX_NUMBER ? number.number : NAN;
}

int chart_equal(ZxValue left, ZxValue right) {
  return left.type == ZX_STRING && right.type == ZX_STRING &&
         left.heap->length == right.heap->length &&
         (!left.heap->length || !memcmp(left.heap->text, right.heap->text,
                                        left.heap->length * sizeof(uint16_t)));
}

int chart_is(ZxValue value, const char *text) {
  if (value.type != ZX_STRING || value.heap->length != strlen(text)) {
    return 0;
  }
  for (size_t i = 0; i < value.heap->length; i++) {
    if (value.heap->text[i] != (unsigned char)text[i]) {
      return 0;
    }
  }
  return 1;
}

size_t chart_slot(double value, size_t count) {
  return value >= 0 && value < (double)count && value == trunc(value) ? (size_t)value
                                                                      : count;
}

void *chart_allocate(size_t count, size_t size) {
  void *memory = calloc(count ? count : 1, size);
  if (!memory) {
    zx_error("out of memory building a chart");
  }
  return memory;
}

void chart_append(ChartText *text, const char *part) {
  size_t length = strlen(part);
  if (length >= SIZE_MAX - text->length) {
    zx_error("chart path is too large");
  }
  size_t needed = text->length + length + 1;
  if (needed > text->capacity) {
    size_t doubled = text->capacity <= SIZE_MAX / 2 ? text->capacity * 2 : SIZE_MAX;
    size_t capacity = doubled < needed ? needed : doubled;
    char *grown = realloc(text->data, capacity);
    if (!grown) {
      zx_error("out of memory building a chart path");
    }
    text->data = grown;
    text->capacity = capacity;
  }
  memcpy(text->data + text->length, part, length + 1);
  text->length += length;
}

void chart_append_number(ChartText *text, double number) {
  char formatted[64];
  zx_format_number(number, formatted, sizeof(formatted));
  chart_append(text, formatted);
}

void chart_append_point(ChartText *text, double x, const char *separator, double y) {
  chart_append_number(text, x);
  chart_append(text, separator);
  chart_append_number(text, y);
}

ZxValue chart_finish(ZxRuntime *runtime, ChartText *text) {
  ZxValue value = zx_utf8_bytes(runtime, text->data ? text->data : "", text->length);
  free(text->data);
  *text = (ChartText){0};
  return value;
}

ZxValue chart_object(ZxRuntime *runtime, const ZxUiProperty *properties, size_t count) {
  ZxValue object = zx_object(runtime, NULL, NULL, 0);
  for (size_t i = 0; i < count; i++) {
    zx_set(runtime, object, zx_utf8(runtime, properties[i].name), properties[i].value);
  }
  return object;
}

ZxValue chart_coordinate(ZxRuntime *runtime, ChartCoordinate point) {
  ZxUiProperty properties[] = {{"x", zx_number(point.x)}, {"y", zx_number(point.y)}};
  return chart_object(runtime, properties, 2);
}
