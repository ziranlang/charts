import { native } from "ziran";
import { Tooltip } from "../ui/tooltip";
import type { ChartPoint, ChartBand } from "./geometry";
import "./values.css";

interface ValueChartProps {
  id: string;
  label: () => string;
  width: () => number;
  color: () => string;
  points: () => ChartPoint[];
  bands: () => ChartBand[];
  minimum: () => number;
  maximum: () => number;
  topLabel: () => string;
  bottomLabel: () => string;
  firstLabel: () => string;
  lastLabel: () => string;
  mode: string;
  slots: number | (() => number);
  selected: () => number;
  onSelect: (index: number) => void;
  height?: number;
  averages?: boolean;
}

const render = native("charts.valueChart") as (
  props: ValueChartProps,
  tooltip: unknown
) => JSX.Element;

export function ValueChart(props: ValueChartProps): JSX.Element {
  return render(props, Tooltip);
}
