import { monotonicMilliseconds } from "../../time/clock.c";
import { tooltip_table } from "./tooltips.c";
import "../x-lines.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const dataset = [];
for (let i = 0; i < 4096; i++) {
  dataset.push({ day: "Day" + i, load: i % 113, other: i % 79 });
}
const props = {
  dataset,
  xAxis: [{ id: "t", dataKey: "day", scaleType: "point" as const }],
  series: [
    { id: "a", label: "Load", dataKey: "load" },
    { id: "b", label: "Other", dataKey: "other" }
  ],
  slotProps: { tooltip: { sort: "desc" as const } },
  tooltipAxis: [{ axisId: "t", dataIndex: 0 }]
};

function text(node: any): string {
  if (Array.isArray(node)) {
    let out = "";
    for (const child of node) {
      out += text(child);
    }
    return out;
  }
  if (typeof node === "string") {
    return node;
  }
  return node && node.tag ? text(node.children) : "";
}

const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  const tables = [];
  const start = monotonicMilliseconds();
  for (let i = 0; i < 48; i++) {
    props.tooltipAxis[0].dataIndex = (i * 337 + 19) % 4096;
    tables.push(tooltip_table(props));
  }
  const elapsed = monotonicMilliseconds() - start;
  digest = 0;
  for (let i = 0; i < 48; i++) {
    const row = (i * 337 + 19) % 4096,
      a = row % 113,
      b = row % 79;
    const expected =
      "Day" + row + (a >= b ? "Load" + a + "Other" + b : "Other" + b + "Load" + a);
    const actual = text(tables[i]);
    if (actual !== expected) {
      throw Error("wrong tooltip " + actual + " expected " + expected);
    }
    for (let j = 0; j < actual.length; j++) {
      digest = (digest * 31 + actual.charCodeAt(j)) | 0;
    }
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("48 tooltips", digest, "median ms", times[3]);
