// Time bar scene construction and verify every selection outside the timer.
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

function measure(active: boolean) {
  const data: number[] = [],
    categories = [];
  for (let i = 0; i < 4096; i++) {
    categories.push(i);
    data.push(1 + (i % 8));
  }
  const props = {
    width: 16424,
    height: 300,
    series: [
      {
        id: "sales",
        data,
        highlightScope: { highlight: "item" as const, fade: "global" as const }
      }
    ],
    xAxis: [
      {
        scaleType: "band" as const,
        position: "none" as const,
        data: categories,
        categoryGapRatio: 0
      }
    ],
    yAxis: [{ position: "none" as const, min: 0, max: 8 }],
    highlightedItem: active ? { seriesId: "sales", dataIndex: 2031 } : null
  };
  let count = 0;
  function visit(node: any) {
    if (Array.isArray(node)) {
      for (const child of node) {
        visit(child);
      }
    } else if (node && node.tag) {
      const p = node.props;
      if ((p.className || "").startsWith("MuiBarChart-element")) {
        if (
          p.x !== 20 + 4 * count ||
          p.width !== 4 ||
          p.height !== 280 - Math.round(280 - (260 * data[count]) / 8)
        ) {
          throw new Error("geometry " + count + " " + p.x + " " + p.height);
        }
        if (
          !!p["data-highlighted"] !== (active && count === 2031) ||
          !!p["data-faded"] !== (active && count !== 2031)
        ) {
          throw new Error("wrong selection");
        }
        count++;
      }
      visit(node.children);
    }
  }
  const times: number[] = [];
  for (let i = 0; i < 10; i++) {
    const start = monotonicMilliseconds();
    const scene = bar_nodes(props);
    const elapsed = monotonicMilliseconds() - start;
    count = 0;
    visit(scene);
    if (Number(count) !== 4096) {
      throw new Error("missing bars");
    }
    if (i) {
      times.push(elapsed);
    }
  }
  times.sort((a, b) => a - b);
  console.log(active ? "selected" : "plain", count, "bars, median ms", times[4]);
}

measure(false);
measure(true);
