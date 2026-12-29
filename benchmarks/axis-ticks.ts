// Time the full axis scene and check each tick transform outside the timer.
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

function measure(labels: boolean) {
  const data = [];
  const n = 1024;
  for (let i = 0; i < n; i++) {
    data.push(i);
  }
  const props = {
    width: 40 + 8 * (n - 1),
    height: 300,
    series: [{ data: [] }],
    xAxis: [
      {
        scaleType: "point" as const,
        data,
        tickLabelInterval: () => labels,
        tickLabelStyle: {
          fontSize: 12,
          fontWeight: 500,
          fill: "#123",
          letterSpacing: 1
        }
      }
    ],
    yAxis: [{ position: "none" as const }]
  };
  let ticks = 0,
    texts = 0;
  function visit(node: any) {
    if (Array.isArray(node)) {
      for (const child of node) {
        visit(child);
      }
    } else if (node && node.tag) {
      if (node.props.className === "MuiChartsAxis-tickContainer") {
        if (node.props.transform !== `translate(${20 + ticks * 8}, 0)`) {
          throw new Error("wrong position " + node.props.transform);
        }
        ticks++;
      }
      if (node.props.className === "MuiChartsAxis-tickLabel") {
        texts++;
      }
      visit(node.children);
    }
  }
  const times: number[] = [];
  for (let i = 0; i < 8; i++) {
    const start = monotonicMilliseconds();
    const scene = line_nodes(props);
    const elapsed = monotonicMilliseconds() - start;
    ticks = 0;
    texts = 0;
    visit(scene);
    if (Number(ticks) !== n || Number(texts) !== (labels ? n : 0)) {
      throw new Error("missing ticks or labels " + ticks + "/" + texts);
    }
    if (i) {
      times.push(elapsed);
    }
  }
  times.sort((a, b) => a - b);
  console.log(ticks, "ticks", texts, "labels, median ms", times[3]);
}

measure(false);
measure(true);
