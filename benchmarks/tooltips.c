#include "../x-frame.h"

zx_value tooltip_table(zx_value props) {
  return x_tooltip(props, zxv_string("line"), zxv_undefined());
}
