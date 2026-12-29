import { monotonicMilliseconds } from "../../time/clock.c";
import { pie_nodes } from "../tests/pie.c";
import "../x-bars.c";
import "../x-lines.c";
import "../x-frame.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const data = [],
  events = [],
  expected = [],
  results: number[] = [];
for (let i = 0; i < 1024; i++) {
  data.push({ value: 1, id: i });
}
for (let i = 0; i < 256; i++) {
  const row = (i * 337 + 91) % data.length;
  const angle = ((row + 0.5) * 2 * Math.PI) / data.length;
  events.push({
    clientX: 250 + 100 * Math.sin(angle),
    clientY: 150 - 100 * Math.cos(angle)
  });
  expected.push(row);
}
const props = {
  width: 500,
  height: 300,
  series: [{ data, innerRadius: 40 }],
  onItemClick: (_event: unknown, item: { dataIndex: number }) =>
    results.push(item.dataIndex)
};
const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  results.length = 0;
  const start = monotonicMilliseconds();
  const scene: any = pie_nodes(props);
  for (const event of events) {
    scene[0].props.onClick(event);
  }
  const elapsed = monotonicMilliseconds() - start;
  if (results.length !== events.length) {
    throw Error("missing picks " + results.length);
  }
  digest = 0;
  for (let i = 0; i < results.length; i++) {
    if (results[i] !== expected[i]) {
      throw Error("wrong row " + i + " " + results[i]);
    }
    digest = (digest * 31 + results[i]) | 0;
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("pie scene and 256 picks", digest, "median ms", times[3]);
