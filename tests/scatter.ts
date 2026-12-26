import type { ScatterChartProps } from "../x-charts";
import { scatter_nodes } from "./scatter.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-lines.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const a = { x: 1, y: 2, radius: 8 };
const b = { x: 3, y: 4, z: 25 };
function render(props: ScatterChartProps) {
  const result: any[] = [];
  function visit(node: any) {
    if (Array.isArray(node)) {
      for (const item of node) visit(item);
    } else if (node && node.tag) {
      const name = node.props.className;
      if (name === "MuiScatterChart-marker" || name === "MuiScatterChart-line") {
        result.push(node.props);
      }
      visit(node.children);
    }
  }
  visit(scatter_nodes(props));
  return result;
}

const marks = render({ series: [{ data: [a, b] }] });
if (marks.length !== 2 || marks[0].r !== 8 || marks[1].r !== 4) {
  throw new Error("point radius, default radius or independent z");
}
const gap = { x: 1000, y: NaN };
const joined = render({ series: [{ line: true, markerSize: 6,
  data: [b, a, gap, { x: 1, y: 2, radius: 0 }, b] }] });
if (joined.length !== 4 || joined[0].d !== "M380,20L65,255M65,255L380,20" ||
    joined[1].r !== 6 || joined[2].r !== 8 || joined[3].r !== 6) {
  throw new Error("input order, gap, hidden point or series radius");
}
const overlay = render({
  xAxis: [{ id: "time" }], yAxis: [{ id: "value" }],
  series: [
    { xAxisId: "time", yAxisId: "value", data: [a, b] },
    { xAxisId: "time", yAxisId: "value", line: true, markerSize: 0,
      color: "#123456", data: [{ x: 1, y: 2 }, b] }
  ]
});
if (overlay.length !== 3 || overlay[2].stroke !== "#123456" ||
    overlay[2].d !== "M65,255L380,20" || overlay[0].transform !== "translate(65, 255)" ||
    overlay[1].transform !== "translate(380, 20)") {
  throw new Error("trend line and points must share named axes");
}
console.log("scatter checks passed");
