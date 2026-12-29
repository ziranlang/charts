// Time scene construction. Compare every path across trials outside the timer.
import { monotonicMilliseconds } from "../../time/clock.c";
import { bar_nodes } from "../tests/bar.c";
import "../x-lines.c";
import "../x-frame.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

function measure(rows: number) {
  const series = [];
  for (let i = 0; i < 8; i++) {
    const data = [];
    for (let j = 0; j < rows; j++) {
      data.push((j % 2 ? 1 : -1) * (1 + ((i + j) % 5)));
    }
    series.push({ stack: "all", data });
  }
  const categories = [];
  for (let i = 0; i < rows; i++) {
    categories.push(i);
  }
  const props = {
    width: rows * 16,
    height: 300,
    series,
    borderRadius: 6,
    xAxis: [
      { data: categories, scaleType: "band" as const, position: "none" as const }
    ],
    yAxis: [{ min: -32, max: 32 }]
  };
  const paths: string[] = [];
  let count = 0;
  function check(node: any) {
    if (Array.isArray(node)) {
      for (const child of node) {
        check(child);
      }
    } else if (node && node.tag) {
      if ((node.props.className || "").startsWith("MuiBarChart-element")) {
        const path = node.props.d;
        if (!path || (count < paths.length && paths[count] !== path)) {
          throw new Error("bar geometry changed");
        }
        if (count === paths.length) {
          paths.push(path);
        }
        count++;
      }
      check(node.children);
    }
  }
  const times: number[] = [];
  for (let i = 0; i < 6; i++) {
    const start = monotonicMilliseconds();
    const scene = bar_nodes(props);
    const elapsed = monotonicMilliseconds() - start;
    count = 0;
    check(scene);
    if (count !== rows * series.length) {
      throw new Error("missing bars");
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
  console.log(count, "bars, median ms", times[2], "path digest", digest);
}

measure(256);
measure(512);
