#ifndef ZIRAN_CHARTS_X_BATCH_H
#define ZIRAN_CHARTS_X_BATCH_H

/* A run shares fill and emphasis. Keep the input paint order and bound each
 * path as in MUI X's batch renderers. Hit testing still uses individual marks. */
typedef struct XBatch {
  ChartText path;
  zx_value fill;
  size_t count;
  int state;
} XBatch;

static void batch_flush(XBatch *batch, zx_value nodes) {
  if (!batch->count) {
    return;
  }
  zx_value attrs = zxv_record("d", chart_finish(&batch->path), "fill", batch->fill);
  x_emphasis_attrs(attrs, batch->state, 0.3, 0);
  u_push(nodes, u_element(zxv_string("path"), attrs, zxv_array()));
  batch->count = 0;
  batch->path.length = 0;
}

static ChartText *batch_mark(XBatch *batch, zx_value nodes, zx_value fill, int state) {
  if (batch->count && (batch->count >= 1000 || !zxv_equal(batch->fill, fill) ||
                       batch->state != state)) {
    batch_flush(batch, nodes);
  }
  batch->fill = fill;
  batch->state = state;
  batch->count++;
  return &batch->path;
}
#endif
