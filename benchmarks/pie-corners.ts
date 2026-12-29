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

const series = [];
for (let i = 0; i < 32; i++) {
  const data = [];
  for (let j = 0; j < 32; j++) {
    data.push({ value: 1 + ((i + j) % 5) });
  }
  series.push({
    data,
    innerRadius: 100 + 20 * i,
    outerRadius: 118 + 20 * i,
    cornerRadius: 4,
    paddingAngle: 0.5
  });
}
const props = { width: 1600, height: 1600, series };
let count = 0,
  digest = 0;

function check(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      check(child);
    }
  } else if (node && node.tag) {
    if (node.props.className === "MuiPieChart-arc") {
      const path = node.props.d;
      let arcs = 0;
      for (let i = 0; i < path.length; i++) {
        const code = path.charCodeAt(i);
        if (code === 65) {
          arcs++;
        }
        digest = (digest * 31 + code) | 0;
      }
      if (arcs < 2 || arcs > 6) {
        throw Error("invalid ring segment");
      }
      count++;
    }
    check(node.children);
  }
}

const times = [];
for (let i = 0; i < 10; i++) {
  const start = monotonicMilliseconds();
  const scene = pie_nodes(props);
  const elapsed = monotonicMilliseconds() - start;
  count = 0;
  digest = 0;
  check(scene);
  if (Number(count) !== 1024) {
    throw Error("missing arcs");
  }
  if (i) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("1024 rounded slices, digest", digest, "median ms", times[4]);
