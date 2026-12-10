import { native } from "ziran";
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

const render = native("charts.barChart") as (
  props: BarChartProps,
  tooltip: unknown
) => JSX.Element;

export function BarChart(props: BarChartProps): JSX.Element {
  return render(props, Tooltip);
}
