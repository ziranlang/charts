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

// Many short traces share a longer numeric timeline.
const timeline = [],
  series = [];
for (let i = 0; i < 8192; i++) {
  timeline.push(i * 2);
}
for (let i = 0; i < 192; i++) {
  const data = [];
  for (let j = 0; j < 16; j++) {
    data.push((i + j) % 10);
  }
  series.push({ data, curve: "linear" as const, shape: "circle" as const });
}
const props = {
  width: 1200,
  height: 400,
  xAxis: [
    {
      id: "t",
      data: timeline,
      scaleType: "linear" as const,
      domainLimit: "strict" as const,
      position: "none" as const
    }
  ],
  yAxis: [{ min: 0, max: 10, position: "none" as const }],
  highlightedAxis: [{ axisId: "t", dataIndex: 8 }],
  series
};
let guides = 0,
  marks = 0,
  lines = 0,
  digest = 0;

function visit(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      visit(child);
    }
  } else if (node && node.tag) {
    const p = node.props;
    if (p.className === "MuiChartsAxisHighlight-root") {
      guides++;
    }
    if (p.className === "MuiLineChart-highlight") {
      marks++;
    }
    if (p.className === "MuiLineChart-line") {
      lines++;
    }
    const text = p.d || p.transform || "";
    for (let j = 0; j < text.length; j++) {
      digest = (digest * 31 + text.charCodeAt(j)) | 0;
    }
    visit(node.children);
  }
}

const times = [];
for (let i = 0; i < 10; i++) {
  const start = monotonicMilliseconds();
  const scene = line_nodes(props);
  const elapsed = monotonicMilliseconds() - start;
  guides = 0;
  marks = 0;
  lines = 0;
  digest = 0;
  visit(scene);
  if (Number(guides) !== 1 || Number(marks) !== 192 || Number(lines) !== 192) {
    throw Error("missing line or highlight");
  }
  if (i) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("192 highlighted lines, digest", digest, "median ms", times[4]);
