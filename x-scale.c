#include "x-scale.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static double js_round(double value) {
  return floor(value + 0.5);
}

/* The step of about COUNT ticks between two numbers, and the first and last one in
 * steps. A step below one is negative and means one part of that many. */
static double tick_step(double low, double high, double count, double *from,
                        double *to) {
  const double step = (high - low) / count;
  const double power = floor(log10(step));
  const double error = step / pow(10, power);
  const double factor = error >= sqrt(50)   ? 10
                        : error >= sqrt(10) ? 5
                        : error >= sqrt(2)  ? 2
                                            : 1;
  double increment, first, last;
  if (power < 0) {
    increment = pow(10, -power) / factor;
    first = js_round(low * increment);
    last = js_round(high * increment);
    if (first / increment < low) {
      first++;
    }
    if (last / increment > high) {
      last--;
    }
    increment = -increment;
  } else {
    increment = pow(10, power) * factor;
    first = js_round(low / increment);
    last = js_round(high / increment);
    if (first * increment < low) {
      first++;
    }
    if (last * increment > high) {
      last--;
    }
  }
  if (last < first && 0.5 <= count && count < 2) {
    return tick_step(low, high, count * 2, from, to);
  }
  if (from) {
    *from = first;
    *to = last;
  }
  return increment;
}

XScale x_linear(double low, double high, double from, double to) {
  XScale scale = {0};
  scale.low = low;
  scale.high = high;
  scale.from = from;
  scale.to = to;
  scale.values = scale.places = zxv_undefined();
  return scale;
}

static double symmetric_log(double value, double constant) {
  double magnitude = log1p(fabs(value) / constant);
  return value < 0 ? -magnitude : magnitude;
}

XScale x_symlog(double low, double high, double from, double to, double constant) {
  XScale scale =
      x_linear(symmetric_log(low, constant), symmetric_log(high, constant), from, to);
  scale.constant = constant;
  return scale;
}

double x_invert_numeric(zx_value axis, double part) {
  double value = u_num(axis, "low") * (1 - part) + u_num(axis, "high") * part;
  if (zxv_truth(u_get(axis, "log"))) {
    return pow(10, value);
  }
  double constant = u_num(axis, "constant");
  if (constant > 0) {
    double magnitude = constant * expm1(fabs(value));
    return value < 0 ? -magnitude : magnitude;
  }
  return value;
}

double x_place(XScale scale, double value) {
  if (scale.constant > 0) {
    value = symmetric_log(value, scale.constant);
  }
  if (scale.logarithmic) {
    if (!(value > 0) || !u_is_finite(value)) {
      return 0.0 / 0.0;
    }
    value = log10(value);
  }
  /* Equal ends put every value in the middle. The rest is the line of the
   * original's own scale, whose parts keep its numbers to the last bit. */
  const double part =
      scale.high == scale.low ? 0.5 : (value - scale.low) / (scale.high - scale.low);
  return scale.from * (1 - part) + scale.to * part;
}

/* Numbers and texts are different categories, so 1 and "1" are two. */
static zx_value category_key(zx_value value) {
  return zxv_concat(zxv_string(zxv_is_string(value) ? "s" : "v"), zxv_to_string(value));
}

/* Ordinal maps and irregular categories share first-occurrence indexing. */
static void index_categories(XScale *scale, zx_value values) {
  scale->values = zxv_array();
  scale->places = zxv_object();
  for (size_t i = 0; i < chart_count(values); i++) {
    zx_value value = u_at(values, i), key = category_key(value);
    if (u_is_undefined(zxv_get(scale->places, key))) {
      zxv_set(scale->places, key, zxv_number(u_length(scale->values)));
      u_push(scale->values, value);
    }
  }
}

/* Default chart axes use row numbers. No string keys or lookup table are
 * needed when every row is its own unique position. */
static void categories(XScale *scale, zx_value values) {
  const size_t count = chart_count(values);
  for (size_t i = 0; i < count; i++) {
    zx_value value = u_at(values, i);
    if (!zxv_is_number(value) || zxv_as_number(value) != (double)i) {
      index_categories(scale, values);
      return;
    }
  }
  scale->values = values;
  scale->places = zxv_undefined();
}

#include "x-interpolate.h"

XMap x_map(zx_value config, zx_value data, int sizes, zx_value axis) {
  XMap map = {0};
  if (u_is_undefined(config) || u_is_null(config)) {
    return map;
  }
  zx_value type = chart_get(config, "type");
  if (u_is(type, "continuous")) {
    continuous_map(&map, config, axis, sizes);
    return map;
  }
  map.ordinal = u_is(type, "ordinal");
  if (!map.ordinal && !u_is(type, "piecewise")) {
    return map;
  }
  map.range = chart_get(config, sizes ? "sizes" : "colors");
  map.count = chart_count(map.range);
  if (!map.count) {
    return map;
  }
  map.unknown = sizes && !map.ordinal
                    ? zxv_undefined()
                    : chart_get(config, sizes ? "unknownSize" : "unknownColor");
  if (map.ordinal) {
    zx_value domain = chart_get(config, "values");
    if (!zxv_is_array(domain)) {
      domain = data;
    }
    map.indexed = !zxv_is_array(domain);
    if (!map.indexed) {
      XScale scale = {0};
      index_categories(&scale, domain);
      map.places = scale.places;
    }
  } else {
    map.thresholds = chart_get(config, "thresholds");
    map.cuts = chart_count(map.thresholds);
    if (map.cuts >= map.count) {
      map.cuts = map.count - 1;
    }
  }
  return map;
}

zx_value x_mapped(const XMap *map, zx_value value) {
  if (!map->count) {
    return zxv_undefined();
  }
  if (map->ordinal && !map->indexed) {
    zx_value index = zxv_get(map->places, category_key(value));
    return u_is_undefined(index)
               ? map->unknown
               : u_at(map->range, (size_t)zxv_as_number(index) % map->count);
  }
  if (!zxv_is_number(value)) {
    return map->unknown;
  }
  double number = zxv_as_number(value);
  if (number != number) {
    return map->unknown;
  }
  if (map->continuous) {
    return interpolate_map(map, number);
  }
  if (map->indexed) {
    return number >= 0 && number < map->count && floor(number) == number
               ? u_at(map->range, (size_t)number)
               : map->unknown;
  }
  /* A value exactly on a threshold starts the next interval. */
  size_t low = 0, high = map->cuts;
  while (low < high) {
    size_t mid = low + (high - low) / 2;
    if (number < u_at_number(map->thresholds, mid)) {
      high = mid;
    } else {
      low = mid + 1;
    }
  }
  return u_at(map->range, low);
}

XScale x_band(zx_value values, double from, double to, double gap, int backwards) {
  XScale scale = {0};
  scale.band = 1;
  scale.from = from;
  scale.to = to;
  categories(&scale, values);
  const double count = (double)u_length(scale.values);
  const double low = chart_min(from, to), size = fabs(to - from);
  /* A level category axis names its first one at the far end, like the original. */
  scale.backwards = backwards;
  if (size / chart_max(1, count) * gap < 0.1) {
    gap = 0;
  }
  scale.step = size / chart_max(1, count);
  scale.bandwidth = scale.step * (1 - gap);
  scale.first = low + (size - scale.step * (count - gap)) / 2;
  return scale;
}

/* A scale of points: the categories share the range from end to end, one point
 * apart, without bands. */
XScale x_points(zx_value values, double from, double to, int backwards) {
  XScale scale = {0};
  scale.from = from;
  scale.to = to;
  categories(&scale, values);
  const double count = (double)u_length(scale.values);
  scale.backwards = backwards;
  scale.first = count == 1 ? (from + to) / 2 : from;
  scale.step = count > 1 ? (to - from) / (count - 1) : 0;
  return scale;
}

static double category_position(const XScale *scale, double index) {
  if (scale->backwards) {
    index = (double)u_length(scale->values) - 1 - index;
  }
  return scale->first + scale->step * index;
}

double x_category_row(const XScale *scale, zx_value data, size_t row) {
  if (u_is_undefined(scale->places)) {
    return category_position(scale, (double)row);
  }
  return x_band_place(*scale, u_at(data, row));
}

double x_band_place(XScale scale, zx_value value) {
  double index;
  if (u_is_undefined(scale.places)) {
    if (!zxv_is_number(value)) {
      return 0.0 / 0.0;
    }
    index = zxv_as_number(value);
    if (!(index >= 0 && index < u_length(scale.values) && floor(index) == index)) {
      return 0.0 / 0.0;
    }
  } else {
    zx_value place = zxv_get(scale.places, category_key(value));
    if (u_is_undefined(place)) {
      return 0.0 / 0.0;
    }
    index = u_value_number(place);
  }
  return category_position(&scale, index);
}

/* Keep bounds in data units until placement so formatters and baselines
 * always receive the original values. */
void x_log_nice(double *low, double *high) {
  const double start = pow(10, floor(log10(*low)));
  const double stop = pow(10, ceil(log10(*high)));
  if (start > 0 && start <= *low) {
    *low = start;
  }
  if (u_is_finite(stop) && stop >= *high) {
    *high = stop;
  }
}

/* A dense logarithmic axis includes multiples 1 through 9 in each
 * decade. Store the first multiple and advance without a tick array. */
XTicks x_log_ticks(double low, double high, double count) {
  if (!(count > 0)) {
    return (XTicks){0};
  }
  const double from = log10(low), to = log10(high);
  if (low == high) {
    return x_ticks(low, high, count);
  }
  if (to - from < count) {
    XTicks ticks = {0};
    ticks.decades = 1;
    for (int power = (int)floor(from); power <= (int)ceil(to); power++) {
      const double unit = pow(10, fabs(power));
      for (int digit = 1; digit <= 9; digit++) {
        const double value = power < 0 ? digit / unit : digit * unit;
        if (value >= low && value <= high) {
          if (!ticks.count) {
            ticks.first = power;
            ticks.step = digit;
          }
          ticks.count++;
        }
      }
    }
    return ticks.count * 2 < count ? x_ticks(low, high, count) : ticks;
  }
  XTicks ticks = x_ticks(from, to, chart_min(to - from, count));
  ticks.powers = 1;
  return ticks;
}

/* Widens the ends to round numbers. */
void x_nice(double *low, double *high, double count) {
  const int turned = *high < *low;
  double start = turned ? *high : *low, stop = turned ? *low : *high;
  double before = 0.0 / 0.0;
  for (int i = 0; i < 10; i++) {
    const double step = tick_step(start, stop, count, NULL, NULL);
    if (step == before) {
      *low = turned ? stop : start;
      *high = turned ? start : stop;
      return;
    }
    if (step > 0) {
      start = floor(start / step) * step;
      stop = ceil(stop / step) * step;
    } else if (step < 0) {
      start = ceil(start * step) / step;
      stop = floor(stop * step) / step;
    } else {
      return;
    }
    before = step;
  }
}

XTicks x_ticks(double low, double high, double count) {
  XTicks ticks = {0};
  if (low == high) {
    ticks.first = low;
    ticks.count = 1;
    return ticks;
  }
  double from = 0, to = 0;
  const int turned = high < low;
  const double step =
      tick_step(turned ? high : low, turned ? low : high, count, &from, &to);
  if (!(to >= from)) {
    return ticks;
  }
  ticks.count = (size_t)(to - from) + 1;
  ticks.first = turned ? to : from;
  ticks.divides = step < 0;
  ticks.step = turned ? -fabs(step) : fabs(step);
  return ticks;
}

double x_tick(XTicks ticks, size_t index) {
  if (ticks.decades) {
    size_t ordinal = index + (size_t)ticks.step - 1;
    double power = ticks.first + (double)(ordinal / 9), digit = 1 + ordinal % 9;
    return power < 0 ? digit / pow(10, -power) : digit * pow(10, power);
  }
  if (!ticks.step) {
    return ticks.first;
  }
  const double number =
      ticks.step < 0 ? ticks.first - (double)index : ticks.first + (double)index;
  const double value =
      ticks.divides ? number / fabs(ticks.step) : number * fabs(ticks.step);
  return ticks.powers ? pow(10, value) : value;
}

/* The number with the decimals that steps of this size need and a comma between
 * thousands. A domain of one number is written with six decimals, like the original
 * writes the one tick of a scale without width. Halves are rounded away from zero on
 * the number line, towards greater, as d3 does. */
zx_value x_tick_text(double value, double low, double high, double count) {
  int decimals = 6;
  if (low != high) {
    double step =
        tick_step(chart_min(low, high), chart_max(low, high), count, NULL, NULL);
    step = step < 0 ? 1 / -step : step;
    /* The logarithm of 0.001 may be a little off. */
    decimals = (int)chart_max(0, -floor(log10(step) + 1e-9));
  }
  char digits[400], text[540];
  if (decimals > 20) {
    decimals = 20;
  }
  double whole_value = floor(value * pow(10, decimals) + 0.5) / pow(10, decimals);
  snprintf(digits, sizeof digits, "%.*f", decimals, fabs(whole_value));
  const size_t length = strlen(digits);
  size_t whole = 0, at = 0;
  int zero = 1;
  while (whole < length && digits[whole] != '.') {
    whole++;
  }
  for (size_t i = 0; i < length; i++) {
    if (digits[i] != '0' && digits[i] != '.') {
      zero = 0;
    }
    if (i && i < whole && (whole - i) % 3 == 0) {
      text[at++] = ',';
    }
    text[at++] = digits[i];
  }
  text[at] = 0;
  zx_value result = zxv_string(text);
  return value < 0 && !zero ? zxv_concat(zxv_string("\xe2\x88\x92"), result) : result;
}
