import { monotonicMilliseconds } from "../../time/clock.c";
import { line_nodes } from "../tests/line.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const data = [],
  timeline = [],
  events = [],
  wanted = [],
  rows: number[] = [];
for (let i = 0; i < 2048; i++) {
  data.push(1 + (i % 10));
  timeline.push(i);
}
for (let i = 0; i < 512; i++) {
  const row = (i * 337 + 19) % 2048;
  events.push({ clientX: 20 + row, clientY: 280 - 20 * (1 + (row % 10)) });
  wanted.push(row);
}
const props = {
  width: 2087,
  height: 300,
  xAxis: [
    {
      position: "none" as const,
      scaleType: "linear" as const,
      data: timeline,
      min: 0,
      max: 2047
    }
  ],
  yAxis: [{ position: "none" as const, min: 0, max: 13 }],
  series: [{ id: "load", data, showMark: true, curve: "linear" as const }],
  __setItemHover: (item: { dataIndex: number }) => rows.push(item.dataIndex)
};
const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  rows.length = 0;
  const start = monotonicMilliseconds();
  const scene: any = line_nodes(props);
  for (const event of events) {
    scene[0].props.onPointerMove(event);
  }
  const elapsed = monotonicMilliseconds() - start;
  if (rows.length !== events.length) {
    throw Error("missing hover " + rows.length);
  }
  digest = 0;
  for (let i = 0; i < rows.length; i++) {
    if (rows[i] !== wanted[i]) {
      throw Error("wrong mark " + rows[i] + " expected " + wanted[i]);
    }
    digest = (digest * 31 + rows[i]) | 0;
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("line scene and 512 moves", digest, "median ms", times[3]);
