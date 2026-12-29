import { monotonicMilliseconds } from "../../time/clock.c";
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

const history = [],
  recent = [];
for (let i = 0; i < 32768; i++) {
  history.push({ x: i, y: i % 101 });
}
for (let i = 0; i < 17; i++) {
  recent.push({ x: i, y: 16 - i });
}
const props = {
  width: 360,
  height: 360,
  xAxis: [
    {
      position: "none" as const,
      domainSeries: "visible" as const,
      domainLimit: "strict" as const
    }
  ],
  yAxis: [
    {
      position: "none" as const,
      domainSeries: "visible" as const,
      domainLimit: "strict" as const
    }
  ],
  series: [
    { id: "recent", data: recent },
    { id: "history", data: history }
  ],
  hiddenItems: [{ seriesId: "history" }]
};
let markers = 0;

function check(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      check(child);
    }
  } else if (node && node.tag) {
    if (node.props.className === "MuiScatterChart-marker") {
      const pos = 20 + markers * 20;
      if (node.props.transform !== "translate(" + pos + ", " + pos + ")") {
        throw Error("wrong scale " + node.props.transform);
      }
      markers++;
    }
    check(node.children);
  }
}

const times = [];
for (let i = 0; i < 10; i++) {
  const start = monotonicMilliseconds();
  const scenes = [];
  for (let j = 0; j < 24; j++) {
    scenes.push(scatter_nodes(props));
  }
  const elapsed = monotonicMilliseconds() - start;
  for (const scene of scenes) {
    markers = 0;
    check(scene);
    if (Number(markers) !== 17) {
      throw Error("wrong count");
    }
  }
  if (i) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("24 visible-domain scatter scenes, median ms", times[4]);
