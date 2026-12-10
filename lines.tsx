import { native } from "ziran";
import { Tooltip } from "../ui/tooltip";
import type { LineSeries, SeriesSelection } from "./series";
import "./values.css";

interface LinesProps {
  children?: unknown;
  id: string;
  label: () => string;
  help: () => string;
  width: () => number;
  rows: () => LineSeries[];
  selected: () => SeriesSelection;
  onSelect: (selection: SeriesSelection) => void;
  firstLabel: () => string;
  lastLabel: () => string;
}

const render = native("charts.lineChart") as (
  props: LinesProps,
  tooltip: unknown
) => JSX.Element;

export function LineChart(props: LinesProps): JSX.Element {
  return render(props, Tooltip);
}
