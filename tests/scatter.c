#include "../x-scatters.c"

/* Supply a measured surface without mounting a window. */
zx_value scatter_nodes(zx_value props) {
  zx_value box = zxv_record("width", zxv_number(400), "height", zxv_number(300));
  return draw_scatters(zxv_list(scatter_props(props), zxv_string("test"), box),
                       zxv_undefined());
}
