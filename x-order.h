#ifndef ZIRAN_CHARTS_X_ORDER_H
#define ZIRAN_CHARTS_X_ORDER_H

#include <stddef.h>

static void sort_by(size_t *order, size_t count, const double *keys, size_t *scratch) {
  /* Preserve input order for equal totals and equal peak positions. Reuse the
   * inverse permutation buffer before stack_order fills it. */
  if (count > 16) {
    size_t middle = count / 2;
    sort_by(order, middle, keys, scratch);
    sort_by(order + middle, count - middle, keys, scratch);
    if (keys[order[middle - 1]] <= keys[order[middle]]) {
      return;
    }
    size_t left = 0, right = middle;
    for (size_t i = 0; i < count; i++) {
      if (left == middle || (right < count && keys[order[right]] < keys[order[left]])) {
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
    while (at && keys[order[at - 1]] > keys[moved]) {
      order[at] = order[at - 1];
      at--;
    }
    order[at] = moved;
  }
}

#endif
