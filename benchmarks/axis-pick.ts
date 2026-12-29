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
  events = [],
  wanted = [],
  rows: number[] = [];
for (let i = 0; i < 8192; i++) {
  data.push(2 * i);
}
for (let i = 0; i < 256; i++) {
  const row = (i * 1171 + 37) % 8192;
  events.push({ clientX: 20 + (1024 * row) / 8191, clientY: 150 });
  wanted.push(row);
}
const props = {
  width: 1064,
  height: 300,
  xAxis: [
    {
      id: "time",
      scaleType: "linear" as const,
      min: 0,
      max: 16382,
      position: "none" as const,
      data
    }
  ],
  yAxis: [{ position: "none" as const, min: 0, max: 10 }],
  series: [{ id: "a", data: [1, 2, 3], showMark: false }],
  onAxisClick: (_event: unknown, item: { dataIndex: number }) =>
    rows.push(item.dataIndex)
};
const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  rows.length = 0;
  const start = monotonicMilliseconds();
  const scene: any = line_nodes(props);
  for (const event of events) {
    scene[0].props.onClick(event);
  }
  const elapsed = monotonicMilliseconds() - start;
  if (rows.length !== events.length) {
    throw Error("lost clicks " + rows.length);
  }
  digest = 0;
  for (let i = 0; i < rows.length; i++) {
    if (rows[i] !== wanted[i]) {
      throw Error("wrong row " + i + " " + rows[i] + " expected " + wanted[i]);
    }
    digest = (31 * digest + rows[i]) | 0;
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("axis scene and clicks", digest, "median ms", times[3]);
