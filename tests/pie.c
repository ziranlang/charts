#include "../x-pies.c"

zx_value pie_nodes(zx_value props) {
  return draw_pies(zxv_list(props, zxv_string("test"), zxv_null()), zxv_undefined());
}
