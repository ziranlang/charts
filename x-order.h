#ifndef ZIRAN_CHARTS_X_ORDER_H
#define ZIRAN_CHARTS_X_ORDER_H

#include <stddef.h>

typedef int (*XBefore)(double, double, const void *);

static int earlier(double a, double b, XBefore before, const void *context) {
  return before ? before(a, b, context) : a < b;
}

static void sort_with(size_t *order, size_t count, const double *keys, size_t *scratch,
                      XBefore before, const void *context) {
  /* Preserve input order for equal totals and equal peak positions. Reuse the
   * inverse permutation buffer before stack_order fills it. */
  if (count > 16) {
    size_t middle = count / 2;
    sort_with(order, middle, keys, scratch, before, context);
    sort_with(order + middle, count - middle, keys, scratch, before, context);
    if (!earlier(keys[order[middle]], keys[order[middle - 1]], before, context)) {
      return;
    }
    size_t left = 0, right = middle;
    for (size_t i = 0; i < count; i++) {
      if (left == middle ||
          (right < count &&
           earlier(keys[order[right]], keys[order[left]], before, context))) {
        scratch[i] = order[right++];
      } else {
        scratch[i] = order[left++];
      }
    }
    for (size_t i = 0; i < count; i++) {
      order[i] = scratch[i];
    }
    return;
  }
  for (size_t i = 1; i < count; i++) {
    const size_t moved = order[i];
    size_t at = i;
    while (at && earlier(keys[moved], keys[order[at - 1]], before, context)) {
      order[at] = order[at - 1];
      at--;
    }
    order[at] = moved;
  }
}

static void sort_by(size_t *order, size_t count, const double *keys, size_t *scratch) {
  sort_with(order, count, keys, scratch, NULL, NULL);
}
#endif
