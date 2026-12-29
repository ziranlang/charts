#ifndef ZIRAN_CHARTS_X_INTERPOLATE_H
#define ZIRAN_CHARTS_X_INTERPOLATE_H

/* Sequential scales interpolate unrounded RGB channels, including outside the
 * domain. CSS serialization clamps the result, not the interpolation factor. */
static int hex_digit(unsigned ch) {
  if (ch >= '0' && ch <= '9') {
    return ch - '0';
  }
  if (ch >= 'a' && ch <= 'f') {
    return ch - 'a' + 10;
  }
  return -1;
}

static int color_channels(zx_value input, double *channels) {
  if (!zxv_is_string(input)) {
    return 0;
  }
  zx_value text = zxv_method0(zxv_method0(input, "trim"), "toLowerCase");
  size_t n = u_length(text);
  channels[3] = 1;
  if (!n) {
    return 0;
  }
  if (u_code(text, 0) == '#') {
    if (n != 4 && n != 5 && n != 7 && n != 9) {
      return 0;
    }
    size_t step = n > 5 ? 2 : 1;
    for (size_t i = 1; i < n; i += step) {
      int hi = hex_digit(u_code(text, i)), lo = hex_digit(u_code(text, i + step - 1));
      if (hi < 0 || lo < 0) {
        return 0;
      }
      channels[(i - 1) / step] = hi * 16 + lo;
    }
    if (n == 5 || n == 9) {
      channels[3] /= 255;
    }
    return 1;
  }
  if (u_is(text, "transparent")) {
    channels[3] = 0;
    return 1;
  }
  if (n > 4 && u_code(text, n - 1) == ')') {
    int alpha = u_code(text, 3) == 'a';
    size_t start = alpha ? 5 : 4;
    if (!u_is(zxv_method2(text, "slice", zxv_number(0), zxv_number(start)),
              alpha ? "rgba(" : "rgb(")) {
      return 0;
    }
    zx_value parts =
        zxv_split(zxv_method2(text, "slice", zxv_number(start), zxv_number(n - 1)),
                  zxv_string(","));
    if (chart_count(parts) != (size_t)(3 + alpha)) {
      return 0;
    }
    for (size_t i = 0; i < chart_count(parts); i++) {
      zx_value part = zxv_method0(u_at(parts, i), "trim");
      int percent = u_length(part) && u_code(part, u_length(part) - 1) == '%';
      if (percent) {
        part =
            zxv_method2(part, "slice", zxv_number(0), zxv_number(u_length(part) - 1));
      }
      double value = 0, divisor = 1;
      int decimal = 0;
      for (size_t k = 0; k < u_length(part); k++) {
        unsigned c = u_code(part, k);
        if (c == '.' && !decimal) {
          decimal = 1;
          continue;
        }
        if (c < '0' || c > '9') {
          return 0;
        }
        value = value * 10 + c - '0';
        if (decimal) {
          divisor *= 10;
        }
      }
      value /= divisor;
      if (!u_is_finite(value)) {
        return 0;
      }
      channels[i] = percent ? value * (i == 3 ? 1 : 255) / 100 : value;
    }
    return 1;
  }

  /* CSS Color 4 keyword values, matching src/ui/css/color.c. */
  static const struct {
    const char *name;
    unsigned rgb;
  } keywords[] = {{"aliceblue", 0xf0f8ff},
                  {"antiquewhite", 0xfaebd7},
                  {"aqua", 0x00ffff},
                  {"aquamarine", 0x7fffd4},
                  {"azure", 0xf0ffff},
                  {"beige", 0xf5f5dc},
                  {"bisque", 0xffe4c4},
                  {"black", 0x000000},
                  {"blanchedalmond", 0xffebcd},
                  {"blue", 0x0000ff},
                  {"blueviolet", 0x8a2be2},
                  {"brown", 0xa52a2a},
                  {"burlywood", 0xdeb887},
                  {"cadetblue", 0x5f9ea0},
                  {"chartreuse", 0x7fff00},
                  {"chocolate", 0xd2691e},
                  {"coral", 0xff7f50},
                  {"cornflowerblue", 0x6495ed},
                  {"cornsilk", 0xfff8dc},
                  {"crimson", 0xdc143c},
                  {"cyan", 0x00ffff},
                  {"darkblue", 0x00008b},
                  {"darkcyan", 0x008b8b},
                  {"darkgoldenrod", 0xb8860b},
                  {"darkgray", 0xa9a9a9},
                  {"darkgreen", 0x006400},
                  {"darkgrey", 0xa9a9a9},
                  {"darkkhaki", 0xbdb76b},
                  {"darkmagenta", 0x8b008b},
                  {"darkolivegreen", 0x556b2f},
                  {"darkorange", 0xff8c00},
                  {"darkorchid", 0x9932cc},
                  {"darkred", 0x8b0000},
                  {"darksalmon", 0xe9967a},
                  {"darkseagreen", 0x8fbc8f},
                  {"darkslateblue", 0x483d8b},
                  {"darkslategray", 0x2f4f4f},
                  {"darkslategrey", 0x2f4f4f},
                  {"darkturquoise", 0x00ced1},
                  {"darkviolet", 0x9400d3},
                  {"deeppink", 0xff1493},
                  {"deepskyblue", 0x00bfff},
                  {"dimgray", 0x696969},
                  {"dimgrey", 0x696969},
                  {"dodgerblue", 0x1e90ff},
                  {"firebrick", 0xb22222},
                  {"floralwhite", 0xfffaf0},
                  {"forestgreen", 0x228b22},
                  {"fuchsia", 0xff00ff},
                  {"gainsboro", 0xdcdcdc},
                  {"ghostwhite", 0xf8f8ff},
                  {"gold", 0xffd700},
                  {"goldenrod", 0xdaa520},
                  {"gray", 0x808080},
                  {"green", 0x008000},
                  {"greenyellow", 0xadff2f},
                  {"grey", 0x808080},
                  {"honeydew", 0xf0fff0},
                  {"hotpink", 0xff69b4},
                  {"indianred", 0xcd5c5c},
                  {"indigo", 0x4b0082},
                  {"ivory", 0xfffff0},
                  {"khaki", 0xf0e68c},
                  {"lavender", 0xe6e6fa},
                  {"lavenderblush", 0xfff0f5},
                  {"lawngreen", 0x7cfc00},
                  {"lemonchiffon", 0xfffacd},
                  {"lightblue", 0xadd8e6},
                  {"lightcoral", 0xf08080},
                  {"lightcyan", 0xe0ffff},
                  {"lightgoldenrodyellow", 0xfafad2},
                  {"lightgray", 0xd3d3d3},
                  {"lightgreen", 0x90ee90},
                  {"lightgrey", 0xd3d3d3},
                  {"lightpink", 0xffb6c1},
                  {"lightsalmon", 0xffa07a},
                  {"lightseagreen", 0x20b2aa},
                  {"lightskyblue", 0x87cefa},
                  {"lightslategray", 0x778899},
                  {"lightslategrey", 0x778899},
                  {"lightsteelblue", 0xb0c4de},
                  {"lightyellow", 0xffffe0},
                  {"lime", 0x00ff00},
                  {"limegreen", 0x32cd32},
                  {"linen", 0xfaf0e6},
                  {"magenta", 0xff00ff},
                  {"maroon", 0x800000},
                  {"mediumaquamarine", 0x66cdaa},
                  {"mediumblue", 0x0000cd},
                  {"mediumorchid", 0xba55d3},
                  {"mediumpurple", 0x9370db},
                  {"mediumseagreen", 0x3cb371},
                  {"mediumslateblue", 0x7b68ee},
                  {"mediumspringgreen", 0x00fa9a},
                  {"mediumturquoise", 0x48d1cc},
                  {"mediumvioletred", 0xc71585},
                  {"midnightblue", 0x191970},
                  {"mintcream", 0xf5fffa},
                  {"mistyrose", 0xffe4e1},
                  {"moccasin", 0xffe4b5},
                  {"navajowhite", 0xffdead},
                  {"navy", 0x000080},
                  {"oldlace", 0xfdf5e6},
                  {"olive", 0x808000},
                  {"olivedrab", 0x6b8e23},
                  {"orange", 0xffa500},
                  {"orangered", 0xff4500},
                  {"orchid", 0xda70d6},
                  {"palegoldenrod", 0xeee8aa},
                  {"palegreen", 0x98fb98},
                  {"paleturquoise", 0xafeeee},
                  {"palevioletred", 0xdb7093},
                  {"papayawhip", 0xffefd5},
                  {"peachpuff", 0xffdab9},
                  {"peru", 0xcd853f},
                  {"pink", 0xffc0cb},
                  {"plum", 0xdda0dd},
                  {"powderblue", 0xb0e0e6},
                  {"purple", 0x800080},
                  {"rebeccapurple", 0x663399},
                  {"red", 0xff0000},
                  {"rosybrown", 0xbc8f8f},
                  {"royalblue", 0x4169e1},
                  {"saddlebrown", 0x8b4513},
                  {"salmon", 0xfa8072},
                  {"sandybrown", 0xf4a460},
                  {"seagreen", 0x2e8b57},
                  {"seashell", 0xfff5ee},
                  {"sienna", 0xa0522d},
                  {"silver", 0xc0c0c0},
                  {"skyblue", 0x87ceeb},
                  {"slateblue", 0x6a5acd},
                  {"slategray", 0x708090},
                  {"slategrey", 0x708090},
                  {"snow", 0xfffafa},
                  {"springgreen", 0x00ff7f},
                  {"steelblue", 0x4682b4},
                  {"tan", 0xd2b48c},
                  {"teal", 0x008080},
                  {"thistle", 0xd8bfd8},
                  {"tomato", 0xff6347},
                  {"turquoise", 0x40e0d0},
                  {"violet", 0xee82ee},
                  {"wheat", 0xf5deb3},
                  {"white", 0xffffff},
                  {"whitesmoke", 0xf5f5f5},
                  {"yellow", 0xffff00},
                  {"yellowgreen", 0x9acd32}};

  for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
    if (u_is(text, keywords[i].name)) {
      unsigned rgb = keywords[i].rgb;
      channels[0] = rgb >> 16;
      channels[1] = (rgb >> 8) & 255;
      channels[2] = rgb & 255;
      return 1;
    }
  }
  return 0;
}

static double size_transform(int mode, double x) {
  if (mode == 1) {
    return x < 0 ? -sqrt(-x) : sqrt(x);
  }
  if (mode == 2) {
    return log(x);
  }
  if (mode == 3) {
    return -log(-x);
  }
  return x;
}

static double map_bound(zx_value config, zx_value axis, const char *key,
                        double fallback) {
  zx_value v = chart_get(config, key);
  if (!zxv_is_number(v)) {
    v = chart_get(axis, key);
  }
  return zxv_is_number(v) ? zxv_as_number(v) : fallback;
}

static void continuous_map(XMap *map, zx_value config, zx_value axis, int sizes) {
  map->continuous = 1;
  map->sizes = sizes;
  map->unknown = sizes ? zxv_undefined() : chart_get(config, "unknownColor");
  map->low = map_bound(config, axis, "min", 0);
  map->high = map_bound(config, axis, "max", 100);
  map->range = chart_get(config, sizes ? "size" : "color");
  map->callback = u_is_function(map->range);
  if (!map->callback) {
    if (chart_count(map->range) < 2) {
      return;
    }
    if (sizes) {
      zx_value kind = chart_get(config, "interpolator");
      map->mode = u_is(kind, "linear") ? 0
                  : u_is(kind, "log")  ? (map->low < 0 ? 3 : 2)
                                       : 1;
      map->a[0] = u_at_number(map->range, 0);
      map->b[0] = u_at_number(map->range, 1);
    } else {
      if (!color_channels(u_at(map->range, 0), map->a) ||
          !color_channels(u_at(map->range, 1), map->b)) {
        return;
      }
      for (int i = 0; i < 3; i++) {
        if (map->a[3] <= 0) {
          map->a[i] = map->b[i];
        }
        if (map->b[3] <= 0) {
          map->b[i] = map->a[i];
        }
      }
    }
  }
  map->start = size_transform(map->mode, map->low);
  double end = size_transform(map->mode, map->high);
  map->factor = end == map->start ? 0 : 1 / (end - map->start);
  map->count = 2;
}

static zx_value interpolate_map(const XMap *map, double value) {
  double t = map->factor == 0
                 ? 0.5
                 : (size_transform(map->mode, value) - map->start) * map->factor;
  if (map->callback) {
    return zxv_call1(map->range, zxv_number(t));
  }
  if (t != t) {
    return map->unknown;
  }
  if (map->sizes) {
    return zxv_number(map->a[0] +
                      chart_max(0, chart_min(1, t)) * (map->b[0] - map->a[0]));
  }
  int rgb[3];
  for (int i = 0; i < 3; i++) {
    double v = map->a[i] + (map->b[i] - map->a[i]) * t;
    rgb[i] = (int)chart_max(0, chart_min(255, floor(v + 0.5)));
  }
  double alpha = chart_max(0, chart_min(1, map->a[3] + (map->b[3] - map->a[3]) * t));
  char buffer[48];
  if (alpha == 1) {
    snprintf(buffer, sizeof buffer, "rgb(%d, %d, %d)", rgb[0], rgb[1], rgb[2]);
    return zxv_string(buffer);
  }
  snprintf(buffer, sizeof buffer, "rgba(%d, %d, %d, ", rgb[0], rgb[1], rgb[2]);
  return u_pixels(buffer, alpha, ")");
}
#endif
