#include "../x-keyboard.h"

zx_value focus_messages(zx_value props, zx_value rows) {
  zx_value result = zxv_array();
  for (size_t i = 0; i < u_length(rows); i++) {
    u_push(result,
           focus_text(props, zxv_string("line"), 0, u_int(rows, i), zxv_undefined()));
  }
  return result;
}
