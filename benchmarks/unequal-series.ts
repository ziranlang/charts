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

// A long history and short comparison series sharing its category axis.
const data = [],
  categories = [];
for (let i = 0; i < 4096; i++) {
  categories.push(i);
  data.push(i % 11);
}
const series = [{ data, curve: "linear" as const, showMark: false }];
for (let i = 0; i < 128; i++) {
  const values = [];
  for (let j = 0; j < 8; j++) {
    values.push((i + j) % 11);
  }
  series.push({ data: values, curve: "linear" as const, showMark: false });
}
const props = {
  width: 4200,
  height: 300,
  series,
  xAxis: [{ data: categories, scaleType: "point" as const, position: "none" as const }],
  yAxis: [{ position: "none" as const, min: 0, max: 12 }]
};
let count = 0,
  digest = 0;

function visit(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      visit(child);
    }
  } else if (node && node.tag) {
    if (node.props.className === "MuiLineChart-line") {
      const path = node.props.d;
      let points = 0;
      for (let i = 0; i < path.length; i++) {
        const c = path.charCodeAt(i);
        if (c === 77 || c === 76) {
          points++;
        }
        digest = (digest * 31 + c) | 0;
      }
      if (points !== series[count].data.length) {
        throw Error("wrong point count");
      }
      count++;
    }
    visit(node.children);
  }
}

const times = [];
for (let i = 0; i < 10; i++) {
  const start = monotonicMilliseconds();
  const scene = line_nodes(props);
  const elapsed = monotonicMilliseconds() - start;
  count = 0;
  digest = 0;
  visit(scene);
  if (Number(count) !== series.length) {
    throw Error("missing series");
  }
  if (i) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("129 unequal lines, digest", digest, "median ms", times[4]);
