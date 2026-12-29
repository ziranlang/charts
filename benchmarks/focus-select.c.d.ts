import type { BarChartProps } from "../x-charts";

export function select_rows(
  props: BarChartProps,
  focus: { kind: string; current: number[] },
  ids: (number | null)[]
): number[];
