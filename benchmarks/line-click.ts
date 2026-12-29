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
  domain = [],
  events = [],
  wanted = [],
  rows: number[] = [];
for (let i = 0; i <= 8192; i++) {
  domain.push(i - 4096);
  data.push(i % 1024 === 0 ? 5 : null);
}
const span = Math.log1p(4096 / 4);
for (let i = 0; i < 256; i++) {
  const row = (i * 1171 + 37) % 8193,
    value = row - 4096;
  const position = (Math.sign(value) * Math.log1p(Math.abs(value) / 4)) / span;
  events.push({ clientX: 532 + 512 * position, clientY: 150 });
  wanted.push(row);
}
const props = {
  width: 1064,
  height: 300,
  xAxis: [
    {
      scaleType: "symlog" as const,
      constant: 4,
      min: -4096,
      max: 4096,
      position: "none" as const,
      data: domain
    }
  ],
  yAxis: [{ position: "none" as const, min: 0, max: 10 }],
  series: [
    { id: "a", data, connectNulls: true, showMark: false, curve: "linear" as const }
  ],
  onLineClick: (_event: unknown, item: { dataIndex: number }) =>
    rows.push(item.dataIndex)
};

function handler(node: any): any {
  if (Array.isArray(node)) {
    for (const child of node) {
      const fn = handler(child);
      if (fn) {
        return fn;
      }
    }
  } else if (node && node.tag) {
    if (node.tag === "path" && node.props.onClick) {
      return node.props.onClick;
    }
    return handler(node.children);
  }
}

const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  rows.length = 0;
  const start = monotonicMilliseconds();
  const click = handler(line_nodes(props));
  if (!click) {
    throw Error("missing line handler");
  }
  for (const event of events) {
    click(event);
  }
  const elapsed = monotonicMilliseconds() - start;
  if (rows.length !== events.length) {
    throw Error("lost click " + rows.length);
  }
  digest = 0;
  for (let i = 0; i < rows.length; i++) {
    if (rows[i] !== wanted[i]) {
      throw Error("wrong index " + rows[i] + " expected " + wanted[i]);
    }
    digest = (31 * digest + rows[i]) | 0;
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("scene and 256 line clicks", digest, "median ms", times[3]);
