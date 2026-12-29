#include "../x-scatter-hit.h"

/* Include the same projected point collection and queries as a live chart. */
zx_value scatter_queries(zx_value data, zx_value queries, zx_value radius) {
  const size_t count = u_length(data);
  zx_value hits = scatter_hits(1024, 1024, count), result = zxv_array();
  for (size_t i = 0; i < count; i++) {
    zx_value p = u_at(data, i);
    scatter_add(hits, u_at_number(p, 0), u_at_number(p, 1), u_at_number(p, 2),
                zxv_number(0), i, 0);
  }
  for (size_t i = 0; i < u_length(queries); i++) {
    zx_value q = u_at(queries, i);
    zx_value point =
        scatter_nearest(hits, u_at_number(q, 0), u_at_number(q, 1), radius);
    u_push(result, u_is_undefined(point) ? zxv_number(-1) : u_at(point, 4));
  }
  return result;
}
