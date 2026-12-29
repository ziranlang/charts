import { scatter_queries } from "../benchmarks/scatter-hit.c";

// Compare the indexed picker with an exhaustive search over irregular bubbles.
const points: number[][] = [],
  queries: number[][] = [];
let seed = 917;

function sample() {
  seed = (seed * 16807) % 2147483647;
  return seed / 2147483647;
}

for (let i = 0; i < 513; i++) {
  points.push([sample() * 1024, sample() * 1024, 1 + sample() * 39]);
}
for (let j = 0; j < 96; j++) {
  queries.push([sample() * 1024, sample() * 1024]);
}
for (const limit of [undefined, "item" as const, 12, 0]) {
  const picked = scatter_queries(points, queries, limit);
  for (let j = 0; j < queries.length; j++) {
    const [x, y] = queries[j];
    let row = -1,
      score = Infinity;
    for (let i = 0; i < points.length; i++) {
      const [px, py, r] = points[i];
      const d = Math.sqrt((px - x) * (px - x) + (py - y) * (py - y));
      if (limit === "item" ? d > r : limit !== undefined && d > limit) {
        continue;
      }
      const value = d <= r ? d - 2048 : d - r;
      if (value < score) {
        row = i;
        score = value;
      }
    }
    if (row !== picked[j]) {
      throw Error("scatter mismatch at " + j + " for " + limit);
    }
  }
}
console.log("irregular scatter checks passed");
