import { monotonicMilliseconds } from "../../time/clock.c";
import { category_positions } from "./categories.c";
import "../x-scale.c";
import "../chart.c";
import "../geometry.c";
import "../inspection.c";
import "../view.c";

function measure(band: boolean) {
  const data = [];
  const count = 16384;
  let expected = 0;
  for (let i = 0; i < count; i++) {
    data.push(i);
    const step = 16384 / (band ? count : count - 1);
    expected += 4 * (i + 1) * (count - 1 - i + (band ? 0.1 : 0)) * step;
  }
  const times: number[] = [];
  for (let i = 0; i < 8; i++) {
    const start = monotonicMilliseconds();
    const sum = category_positions(data, band);
    const elapsed = monotonicMilliseconds() - start;
    if (!(Math.abs(sum - expected) < 0.01 * count)) {
      throw new Error("category positions changed");
    }
    if (i) {
      times.push(elapsed);
    }
  }
  times.sort((a, b) => a - b);
  console.log(
    band ? "band" : "point",
    count,
    "categories, 4 series, median ms",
    times[3]
  );
}

measure(true);
measure(false);
