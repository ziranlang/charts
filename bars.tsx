import { chart_bars_view } from "./bars.c";
import "./chart.c";
import "./geometry.c";
import "./inspection.c";
import "./view.c";
import { Tooltip } from "../ui/tooltip";
import "./charts.css";

interface BarChartProps {
  id: string;
  label: () => string;
  values: () => number[];
  labels: () => string[];
  width: () => number;
  color: () => string;
  height?: number;
  ticks?: () => string[];
  colors?: () => string[];
  maximum?: () => number;
}

const render = chart_bars_view as (
  props: BarChartProps,
  tooltip: unknown
) => JSX.Element;

export function BarChart(props: BarChartProps): JSX.Element {
  return render(props, Tooltip);
}
