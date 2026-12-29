import type { AxisValueFormatterContext } from "../x-charts";
import { scatter_nodes } from "./scatter.c";
import { line_nodes } from "./line.c";
import { bar_nodes } from "./bar.c";
import "../x-frame.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

function find(root: any, name: string) {
  const found: any[] = [];
  function visit(node: any) {
    if (Array.isArray(node)) {
      for (const item of node) {
        visit(item);
      }
    } else if (node && node.tag) {
      const cls = node.props.className || "";
      if (cls === name || cls.startsWith(name + " ")) {
        found.push(node.props);
      }
      visit(node.children);
    }
  }
  visit(root);
  return found;
}

const plot = scatter_nodes({
  xAxis: [{ scaleType: "log", reverse: true }],
  yAxis: [{ scaleType: "log" }],
  grid: { horizontal: true },
  series: [
    {
      line: true,
      data: [
        { x: 1, y: 0.1 },
        { x: 10, y: 1, radius: 7 },
        { x: 0, y: 1000 },
        { x: 10000, y: -1 },
        { x: 100, y: 10 }
      ]
    }
  ]
});
const lines = line_nodes({
  xAxis: [{ scaleType: "log", data: [1, 10, 100] }],
  yAxis: [{ scaleType: "log", min: 1, max: 100 }],
  series: [{ area: true, curve: "linear", data: [1, 10, 100] }]
});
const bars = bar_nodes({
  xAxis: [{ scaleType: "band", data: [1, 2, 3] }],
  yAxis: [{ scaleType: "log", min: 1, max: 100 }],
  series: [{ baseline: "min", data: [10, 0, 100] }]
});
const path = find(plot, "MuiScatterChart-line");
const marks = find(plot, "MuiScatterChart-marker");
const grid = find(plot, "MuiChartsGrid-line MuiChartsGrid-horizontalLine");
if (
  path.length !== 1 ||
  path[0].d !== "M380,255L222.5,137.5M65,20" ||
  marks.length !== 3 ||
  marks[1].r !== 7
) {
  throw new Error("reversed log x, log y, bubble radius or invalid coordinate gap");
}
if (
  grid.length !== 19 ||
  grid[0].y1 !== 255 ||
  grid[9].y1 !== 137.5 ||
  grid[18].y1 !== 20
) {
  throw new Error("grid must align with decades");
}
const area = find(lines, "MuiLineChart-area");
if (
  area.length !== 1 ||
  area[0].d !== "M65,255L222.5,137.5L380,20L380,255L222.5,255L65,255Z"
) {
  throw new Error("log area must close at the lower bound");
}
const rects = find(bars, "MuiBarChart-element");
if (rects.length !== 2 || rects[0].height !== 117 || rects[1].height !== 235) {
  throw new Error("log bars must start at min and skip zero");
}
const labels: string[] = [];
const custom = scatter_nodes({
  xAxis: [
    {
      scaleType: "log",
      min: 0.01,
      max: 1,
      tickInterval: [-1, 0, 0.01, 0.1, 1],
      valueFormatter: (v: number, ctx: AxisValueFormatterContext) => {
        labels.push(v + "=" + ctx.defaultTickLabel);
        return ctx.defaultTickLabel;
      }
    }
  ],
  series: [{ data: [{ x: 0.1, y: 2 }] }]
});
if (
  labels.join(",") !== "0.01=10m,0.1=100m,1=1" ||
  find(custom, "MuiScatterChart-marker")[0].transform !== "translate(222.5, 137.5)"
) {
  throw new Error("custom ticks and formatters must use original data units");
}
const invalid = scatter_nodes({
  yAxis: [{ scaleType: "log", min: 0 }],
  series: [{ data: [{ x: 1, y: 10 }] }]
});
if (find(invalid, "MuiScatterChart-marker").length) {
  throw new Error("invalid log domain must not draw points");
}
const horizontal = bar_nodes({
  layout: "horizontal",
  xAxis: [{ scaleType: "log" }],
  yAxis: [{ scaleType: "band", data: [1, 2] }],
  series: [{ data: [1, 100] }]
});
const widths = find(horizontal, "MuiBarChart-element");
if (widths.length !== 0) {
  throw new Error("a zero baseline is outside the logarithmic domain");
}
console.log("log axis checks passed");
