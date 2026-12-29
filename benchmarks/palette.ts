import { monotonicMilliseconds } from "../../time/clock.c";
import { palette_scene } from "./palette.c";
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
  data.push({ value: 1 + (i % 11) });
}

function colors(mode: "light" | "dark") {
  const result = [];
  for (let i = 0; i < 64; i++) {
    result.push("rgb(" + (mode === "dark" ? 210 : 50) + "," + i * 4 + ",90)");
  }
  return result;
}

const props = {
  width: 500,
  height: 300,
  colors,
  series: [{ data }]
};
let count = 0,
  digest = 0;

function check(node: any) {
  if (Array.isArray(node)) {
    for (const child of node) {
      check(child);
    }
  } else if (node && node.tag) {
    if (node.props.className === "MuiPieChart-arc") {
      const fill = node.props.fill;
      if (fill !== "rgb(50," + (count % 64) * 4 + ",90)") {
        throw Error("wrong fill " + count + " " + fill);
      }
      for (let i = 0; i < fill.length; i++) {
        digest = (digest * 31 + fill.charCodeAt(i)) | 0;
      }
      count++;
    }
    check(node.children);
  }
}

const times = [];
for (let sample = 0; sample < 8; sample++) {
  const start = monotonicMilliseconds();
  const scene = palette_scene(props);
  const elapsed = monotonicMilliseconds() - start;
  count = 0;
  digest = 0;
  check(scene);
  if (Number(count) !== 1024) {
    throw Error("missing arcs");
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("1024 arcs", digest, "median ms", times[3]);
