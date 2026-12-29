import { monotonicMilliseconds } from "../../time/clock.c";
import { select_rows } from "./focus-select.c";
import "../x-lines.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const series = [],
  ids = [],
  expected = [],
  times = [];
for (let i = 0; i < 128; i++) {
  series.push({ id: i + 100, data: [2, 4, 6, 8] });
}
let index = 0;
for (let i = 0; i < 1024; i++) {
  if (i % 16 === 0) {
    index = (index + 73) % 128;
  }
  ids.push(i % 2 === 0 ? index + 100 : null);
  expected.push(index);
}
const props = { series };
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  const focus = { kind: "bar", current: [0, 0] };
  const start = monotonicMilliseconds();
  const rows = select_rows(props, focus, ids);
  const elapsed = monotonicMilliseconds() - start;
  digest = 0;
  for (let i = 0; i < ids.length; i++) {
    if (rows[i] !== expected[i]) {
      throw Error("wrong series at " + i);
    }
    digest = (digest * 31 + rows[i]) | 0;
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("1024 focus selections", digest, "median ms", times[3]);
