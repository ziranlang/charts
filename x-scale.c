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

double x_place(XScale scale, double value) {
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

XScale x_band(zx_value values, double from, double to, double gap, int backwards) {
  XScale scale = {0};
  scale.band = 1;
  scale.from = from;
  scale.to = to;
  scale.values = zxv_array();
  scale.places = zxv_object();
  for (size_t i = 0; i < chart_count(values); i++) {
    zx_value value = u_at(values, i), key = category_key(value);
    if (u_is_undefined(zxv_get(scale.places, key))) {
      zxv_set(scale.places, key, zxv_number(u_length(scale.values)));
      u_push(scale.values, value);
    }
  }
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
  scale.values = zxv_array();
  scale.places = zxv_object();
  for (size_t i = 0; i < chart_count(values); i++) {
    zx_value value = u_at(values, i), key = category_key(value);
    if (u_is_undefined(zxv_get(scale.places, key))) {
      zxv_set(scale.places, key, zxv_number(u_length(scale.values)));
      u_push(scale.values, value);
    }
  }
  const double count = (double)u_length(scale.values);
  scale.backwards = backwards;
  scale.first = count == 1 ? (from + to) / 2 : from;
  scale.step = count > 1 ? (to - from) / (count - 1) : 0;
  return scale;
}

double x_band_place(XScale scale, zx_value value) {
  zx_value place = zxv_get(scale.places, category_key(value));
  if (u_is_undefined(place)) {
    return 0.0 / 0.0;
  }
  const double index = u_value_number(place);
  return scale.first +
         scale.step *
             (scale.backwards ? (double)u_length(scale.values) - 1 - index : index);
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

XTicks x_log_ticks(double low, double high, double count) {
  XTicks ticks = {0};
  const double first = ceil(log10(low)), last = floor(log10(high));
  if (first >= last) {
    /* A narrow explicit interval may contain no whole decade. */
    ticks.first = low;
    ticks.count = low == high ? 1 : 2;
    ticks.endpoints = 1;
    ticks.step = high;
    return ticks;
  }
  ticks.powers = 1;
  ticks.first = first;
  ticks.step = ceil((last - first) / chart_max(1, count));
  ticks.count = (size_t)floor((last - first) / ticks.step) + 1;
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
  if (ticks.endpoints) {
    return index ? ticks.step : ticks.first;
  }
  if (ticks.powers) {
    return pow(10, ticks.first + index * ticks.step);
  }
  if (!ticks.step) {
    return ticks.first;
  }
  const double number =
      ticks.step < 0 ? ticks.first - (double)index : ticks.first + (double)index;
  return ticks.divides ? number / fabs(ticks.step) : number * fabs(ticks.step);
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
