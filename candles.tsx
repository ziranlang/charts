import { native } from "ziran";
import { Tooltip } from "../ui/tooltip";
import type { SeriesSelection } from "./series";
import "./charts.css";

export interface Candle {
  time: string;
  open: number;
  high: number;
  low: number;
  close: number;
  volume?: number;
}

interface CandlesProps {
  children?: unknown;
  id: string;
  label: () => string;
  help: () => string;
  width: () => number;
  rows: () => Candle[];
  selected: () => SeriesSelection;
  onSelect: (selection: SeriesSelection) => void;
  firstLabel: () => string;
  lastLabel: () => string;
  volume?: () => boolean;
  up?: () => string;
  down?: () => string;
}

const render = native("charts.candleChart") as (
  props: CandlesProps,
  tooltip: unknown
) => JSX.Element;

export function CandleChart(props: CandlesProps): JSX.Element {
  return render(props, Tooltip);
}
