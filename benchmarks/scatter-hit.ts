import { monotonicMilliseconds } from "../../time/clock.c";
import { scatter_queries } from "./scatter-hit.c";

const data: number[][] = [],
  queries: number[][] = [],
  expected: number[] = [];
for (let i = 0; i < 4096; i++) {
  data.push([8 + 16 * (i % 64), 8 + 16 * Math.floor(i / 64), 3 + (i % 3)]);
}
for (let i = 0; i < 128; i++) {
  const index = (i * 1171 + 17) % 4096;
  const point = data[index];
  queries.push([point[0] + (i % 2 ? 6 : -2), point[1] + 1]);
  expected.push(index);
}

function measure(radius?: number | "item") {
  const times = [];
  let digest = 0;
  for (let i = 0; i < 8; i++) {
    const start = monotonicMilliseconds();
    const picked = scatter_queries(data, queries, radius);
    const elapsed = monotonicMilliseconds() - start;
    if (picked.length !== queries.length) {
      throw Error("lost queries");
    }
    digest = 0;
    for (let j = 0; j < picked.length; j++) {
      const wanted = radius !== undefined && j % 2 ? -1 : expected[j];
      if (picked[j] !== wanted) {
        throw Error("wrong scatter pick at " + j);
      }
      digest = (digest * 31 + picked[j]) | 0;
    }
    if (i) {
      times.push(elapsed);
    }
  }
  times.sort((a, b) => a - b);
  console.log(radius ?? "unbounded", digest, "median ms", times[3]);
}

measure();
measure("item");
measure(5);
