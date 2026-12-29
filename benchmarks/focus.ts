import { monotonicMilliseconds } from "../../time/clock.c";
import { focus_messages } from "./focus.c";
import "../x-lines.c";
import "../x-frame.c";
import "../x-bars.c";
import "../x-stack.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

const dataset = [],
  rows = [];
for (let i = 0; i < 4096; i++) {
  dataset.push({ day: "day" + i, value: i % 113 });
}
for (let i = 0; i < 128; i++) {
  rows.push((i * 337 + 19) % 4096);
}
const props = {
  dataset,
  xAxis: [
    {
      dataKey: "day",
      scaleType: "point" as const,
      valueFormatter: (value: unknown) => String(value)
    }
  ],
  series: [
    {
      label: "Load",
      dataKey: "value",
      valueFormatter: (value: number | null, context: { dataIndex: number }) =>
        context.dataIndex + "/" + value
    }
  ]
};
const times = [];
let digest = 0;
for (let sample = 0; sample < 8; sample++) {
  const start = monotonicMilliseconds();
  const messages = focus_messages(props, rows);
  const elapsed = monotonicMilliseconds() - start;
  digest = 0;
  for (let i = 0; i < rows.length; i++) {
    const row = rows[i],
      text = messages[i];
    if (text !== "day" + row + "; Load; " + row + "/" + (row % 113)) {
      throw Error("wrong announcement " + text);
    }
    for (let j = 0; j < text.length; j++) {
      digest = (digest * 31 + text.charCodeAt(j)) | 0;
    }
  }
  if (sample) {
    times.push(elapsed);
  }
}
times.sort((a, b) => a - b);
console.log("128 focused rows", digest, "median ms", times[3]);
