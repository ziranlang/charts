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

const data = [];
for (let i = 0; i < 1024; i++) {
  data.push({ value: 1000 + (i % 100), label: "row" + i, id: i });
}
const props = {
  width: 500,
  height: 300,
  series: [{ data, arcLabel: "formattedValue" as const }]
};
let count = 0;

function check(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      check(child);
    }
  } else if (node && node.tag) {
    if (node.props.className === "MuiPieChart-arcLabel") {
      const n = count % 100;
      if (node.children[0] !== "1,0" + (n < 10 ? "0" : "") + n) {
        throw Error("wrong label " + count);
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
  check(scene);
  if (Number(count) !== 1024) {
    throw Error("missing labels");
  }
  if (i) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("1024 formatted pie labels, median ms", times[4]);
