#include "../x-scale.h"

/* Include scale construction and four series sharing the category axis. */
zx_value category_positions(zx_value data, zx_value band) {
  XScale scale =
      zxv_truth(band) ? x_band(data, 0, 16384, 0.2, 1) : x_points(data, 0, 16384, 1);
  double sum = 0;
  const size_t count = chart_count(data);
  for (size_t series = 0; series < 4; series++) {
    for (size_t i = 0; i < count; i++) {
      sum += (i + 1) * x_category_row(&scale, data, i);
    }
  }
  return zxv_number(sum);
}
