#include "../x-keyboard.h"

zx_value select_rows(zx_value props, zx_value focus, zx_value ids) {
  zx_value result = zxv_array();
  for (size_t i = 0; i < u_length(ids); i++) {
    int index = focus_series(props, focus, u_at(ids, i), i % 4);
    u_push(result, zxv_number(index));
    u_set(focus, "current", zxv_list(zxv_number(index), zxv_number(i % 4)));
  }
  return result;
}
