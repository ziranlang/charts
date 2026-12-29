#include "../x-order.h"
#include <stdio.h>
#include <time.h>

int main(void) {
  enum { count = 4096, rounds = 40 };

  double keys[count];
  size_t order[count], scratch[count];
  for (size_t i = 0; i < count; i++) {
    keys[i] = (i * 7919) % 503;
  }
  clock_t start = clock();
  for (size_t run = 0; run < rounds; run++) {
    for (size_t i = 0; i < count; i++) {
      order[i] = i;
    }
    sort_by(order, count, keys, scratch);
    for (size_t i = 1; i < count; i++) {
      size_t a = order[i - 1], b = order[i];
      if (keys[a] > keys[b] || (keys[a] == keys[b] && a >= b)) {
        return 1;
      }
    }
  }
  printf("%d series: %.1f us per stable stack ordering\n", count,
         1e6 * (clock() - start) / CLOCKS_PER_SEC / rounds);
  return 0;
}
