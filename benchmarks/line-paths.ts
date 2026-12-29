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

// Validate both SVG paths outside the timed scene construction.
function measure(gaps: boolean) {
  const data = [],
    categories = [];
  for (let i = 0; i < 4096; i++) {
    categories.push(i);
    data.push(gaps && i % 4 === 3 ? null : 1 + (i % 11));
  }
  const props = {
    width: 4200,
    height: 300,
    series: [{ data, area: true, curve: "linear" as const, showMark: false }],
    xAxis: [
      { data: categories, scaleType: "point" as const, position: "none" as const }
    ],
    yAxis: [{ position: "none" as const, min: 0, max: 12 }]
  };
  const paths: string[] = [];
  let count = 0;
  function visit(node: any) {
    if (Array.isArray(node)) {
      for (const child of node) {
        visit(child);
      }
    } else if (node && node.tag) {
      if (
        node.props.className === "MuiLineChart-line" ||
        node.props.className === "MuiLineChart-area"
      ) {
        const d = node.props.d;
        if (!d || (count < paths.length && paths[count] !== d)) {
          throw new Error("path changed");
        }
        if (count === paths.length) {
          paths.push(d);
        }
        count++;
      }
      visit(node.children);
    }
  }
  const times: number[] = [];
  for (let i = 0; i < 8; i++) {
    const start = monotonicMilliseconds();
    const scene = line_nodes(props);
    const elapsed = monotonicMilliseconds() - start;
    count = 0;
    visit(scene);
    if (Number(count) !== 2) {
      throw new Error("missing paths");
    }
    if (i) {
      times.push(elapsed);
    }
  }
  let digest = 0;
  for (const path of paths) {
    for (let i = 0; i < path.length; i++) {
      digest = (digest * 31 + path.charCodeAt(i)) | 0;
    }
  }
  times.sort((a, b) => a - b);
  console.log(
    gaps ? "gaps" : "continuous",
    paths[0].length,
    paths[1].length,
    "digest",
    digest,
    "median ms",
    times[3]
  );
}

measure(false);
measure(true);
