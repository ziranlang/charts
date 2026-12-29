// Measure SVG scene construction separately from validation and display painting.
import { monotonicMilliseconds } from "../../time/clock.c";
import type { ScatterChartProps } from "../x-charts";
import { scatter_nodes } from "../tests/scatter.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-lines.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

function markers(node: any): number {
  if (Array.isArray(node)) {
    let count = 0;
    for (const child of node) {
      count += markers(child);
    }
    return count;
  }
  if (!node || !node.tag) {
    return 0;
  }
  if (node.props.className === "MuiScatterChart-marker") {
    return 1;
  }
  return markers(node.children);
}

const points = [];
for (let i = 0; i < 4096; i++) {
  points.push({ x: i, y: (i * 47) % 101 });
}

function measure(label: string, props: ScatterChartProps) {
  const times: number[] = [];
  for (let i = 0; i < 10; i++) {
    const start = monotonicMilliseconds();
    const scene = scatter_nodes(props);
    const elapsed = monotonicMilliseconds() - start;
    if (markers(scene) !== points.length) {
      throw new Error("incomplete scatter scene");
    }
    if (i > 0) {
      times.push(elapsed);
    }
  }
  times.sort((a, b) => a - b);
  console.log(label, "4096 markers, median ms", times[4]);
}

measure("points", { series: [{ data: points }], grid: { horizontal: true } });
measure("mapped", {
  dataset: points,
  series: [
    {
      datasetKeys: { x: "x", y: "y" },
      colorGetter: (item) => (item.value.y > 50 ? "#00bb00" : "#bb0000")
    }
  ],
  grid: { horizontal: true }
});
