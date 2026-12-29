#ifndef ZIRAN_CHARTS_X_STYLE_H
#define ZIRAN_CHARTS_X_STYLE_H

#include "x-frame.h"

/* Keep source order when expanding spacing shorthands. A later layer may
 * override just one edge of an earlier padding or margin. */
static void x_style_layer(ChartText *css, zx_value layer) {
  static const struct {
    const char *key, *property, *second;
    int scale;
  } rules[] = {{"bgcolor", "background-color", NULL, 0},
               {"backgroundColor", "background-color", NULL, 0},
               {"color", "color", NULL, 0},
               {"opacity", "opacity", NULL, 0},
               {"borderRadius", "border-radius", NULL, 4},
               {"borderColor", "border-color", NULL, 0},
               {"borderStyle", "border-style", NULL, 0},
               {"borderWidth", "border-width", NULL, 1},
               {"gap", "gap", NULL, 8},
               {"rowGap", "row-gap", NULL, 8},
               {"columnGap", "column-gap", NULL, 8},
               {"p", "padding", NULL, 8},
               {"padding", "padding", NULL, 8},
               {"px", "padding-left", "padding-right", 8},
               {"py", "padding-top", "padding-bottom", 8},
               {"pl", "padding-left", NULL, 8},
               {"pr", "padding-right", NULL, 8},
               {"pt", "padding-top", NULL, 8},
               {"pb", "padding-bottom", NULL, 8},
               {"m", "margin", NULL, 8},
               {"margin", "margin", NULL, 8},
               {"mx", "margin-left", "margin-right", 8},
               {"my", "margin-top", "margin-bottom", 8},
               {"ml", "margin-left", NULL, 8},
               {"mr", "margin-right", NULL, 8},
               {"mt", "margin-top", NULL, 8},
               {"mb", "margin-bottom", NULL, 8},
               {"display", "display", NULL, 0},
               {"overflow", "overflow", NULL, 0},
               {"alignItems", "align-items", NULL, 0},
               {"justifyContent", "justify-content", NULL, 0},
               {"flexDirection", "flex-direction", NULL, 0},
               {"flexWrap", "flex-wrap", NULL, 0}};

  if (!u_is_object(layer)) {
    return;
  }
  zx_value keys = zxv_keys(layer);
  for (size_t i = 0; i < chart_count(keys); i++) {
    zx_value key = u_at(keys, i), value = zxv_get(layer, key);
    if (!zxv_is_number(value) && !zxv_is_string(value)) {
      continue;
    }
    for (size_t j = 0; j < sizeof rules / sizeof *rules; j++) {
      if (!u_is(key, rules[j].key)) {
        continue;
      }
      if (zxv_is_number(value)) {
        int scale = rules[j].scale;
        value =
            scale ? u_number_suffix(zxv_string(""), zxv_as_number(value) * scale, "px")
                  : zxv_to_string(value);
      }
      for (int side = 0; side < (rules[j].second ? 2 : 1); side++) {
        if (css->length) {
          chart_append(css, ";");
        }
        chart_append(css, side ? rules[j].second : rules[j].property);
        chart_append(css, ":");
        chart_append_value(css, value);
      }
      break;
    }
  }
}

static void x_style(zx_value attrs, zx_value props, const char *base) {
  zx_value sx = chart_get(props, "sx");
  if (x_missing(sx)) {
    if (base) {
      u_set(attrs, "style", zxv_string(base));
    }
    return;
  }
  ChartText css = {zxv_undefined(), 0};
  if (base) {
    chart_append(&css, base);
  }
  if (zxv_is_array(sx)) {
    for (size_t i = 0; i < chart_count(sx); i++) {
      x_style_layer(&css, u_at(sx, i));
    }
  } else {
    x_style_layer(&css, sx);
  }
  if (css.length) {
    u_set(attrs, "style", chart_finish(&css));
  }
}
#endif
