#include "../x-pies.c"

zx_value palette_scene(zx_value props) {
  return draw_pies(zxv_list(x_palette(props), zxv_string("palette"), zxv_null()),
                   zxv_undefined());
}
