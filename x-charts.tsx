import { x_bar_chart } from "./x-bars.c";
import "./x-stack.c";
import "./x-frame.c";
import "./x-scale.c";
import "./chart.c";
import "./geometry.c";
import "./inspection.c";
import "./view.c";
import "./x-charts.css";
import type { ClickEvent } from "ziran";

// The charts of MUI X Charts, with its names and its look. What it can do and is not
// here yet has no type, so a program that uses it does not compile.

type AxisId = string | number;
type SeriesId = string | number;
type Row = Record<string, unknown>;

/** Text that a chart draws. `angle` turns it around its anchor, in degrees. */
export interface ChartsTextStyle {
  fontSize?: number;
  fontWeight?: number;
  fill?: string;
  letterSpacing?: number;
  angle?: number;
  textAnchor?: "start" | "middle" | "end";
  dominantBaseline?:
    "auto" | "hanging" | "middle" | "central" | "text-before-edge" | "text-after-edge";
}

export interface AxisValueFormatterContext {
  location: "tick" | "tooltip" | "legend";
  tickNumber?: number;
  defaultTickLabel: string;
}

interface CommonAxis<V> {
  id?: AxisId;
  data?: readonly V[];
  dataKey?: string;
  /** The rows of the dataset, which the original leaves untyped. */
  valueGetter?: (item: any) => V;
  valueFormatter?: (value: V, context: AxisValueFormatterContext) => string;
  label?: string;
  labelStyle?: ChartsTextStyle;
  reverse?: boolean;
  disableLine?: boolean;
  disableTicks?: boolean;
  tickSize?: number;
  tickLabelStyle?: ChartsTextStyle;
  tickLabelInterval?: "auto" | ((value: V, index: number) => boolean);
  tickInterval?: "auto" | readonly V[] | ((value: V, index: number) => boolean);
  tickSpacing?: number;
}

interface BandAxis {
  scaleType?: "band";
  categoryGapRatio?: number;
  barGapRatio?: number;
  tickPlacement?: "start" | "end" | "middle" | "extremities";
  tickLabelPlacement?: "middle" | "tick";
}

interface LinearAxis {
  scaleType?: "linear";
  min?: number;
  max?: number;
  domainLimit?: "nice" | "strict";
  tickNumber?: number;
  tickMinStep?: number;
  tickMaxStep?: number;
}

type Scales<V> = CommonAxis<V> &
  Omit<BandAxis, "scaleType"> &
  Omit<LinearAxis, "scaleType"> & { scaleType?: "band" | "linear" };

export type XAxis<V = any> = Scales<V> & {
  position?: "top" | "bottom" | "none";
  height?: number;
  tickLabelMinGap?: number;
};

export type YAxis<V = any> = Scales<V> & {
  position?: "left" | "right" | "none";
  width?: number;
};

export type StackOrderType =
  "none" | "reverse" | "appearance" | "ascending" | "descending" | "insideOut";

export interface BarItem {
  seriesId: SeriesId;
  dataIndex: number;
  value: number | null;
}

export interface BarLabelContext {
  bar: { height: number; width: number };
}

export interface BarItemIdentifier {
  type: "bar";
  seriesId: SeriesId;
  dataIndex: number;
}

export interface BarSeries {
  type?: "bar";
  id?: SeriesId;
  data?: readonly (number | null)[];
  dataKey?: string;
  /** The rows of the dataset, which the original leaves untyped. */
  valueGetter?: (item: any) => number | null;
  valueFormatter?: (
    value: number | null,
    context: { dataIndex: number }
  ) => string | null;
  label?: string | ((location: "tooltip" | "legend") => string);
  color?: string;
  layout?: "horizontal" | "vertical";
  xAxisId?: AxisId;
  yAxisId?: AxisId;
  stack?: string;
  stackOffset?: "none" | "diverging" | "expand" | "silhouette";
  stackOrder?: StackOrderType;
  baseline?: number | "min" | "max";
  minBarSize?: number;
  barLabel?:
    "value" | ((item: BarItem, context: BarLabelContext) => string | null | undefined);
  barLabelPlacement?: "center" | "outside";
}

export interface ChartsMargin {
  top?: number;
  right?: number;
  bottom?: number;
  left?: number;
}

interface CommonChartProps {
  id?: string;
  className?: string;
  /** Without it the chart is as wide as the element around it. */
  width?: number;
  height?: number;
  margin?: number | ChartsMargin;
  colors?: readonly string[];
  dataset?: readonly Row[];
  /** What a screen reader calls the chart. Without it, it reads the values. */
  title?: string;
  desc?: string;
  hideLegend?: boolean;
  loading?: boolean;
  grid?: { vertical?: boolean; horizontal?: boolean };
  /** Nothing moves yet, with or without it. */
  skipAnimation?: boolean;
}

export interface BarChartProps extends CommonChartProps {
  series: readonly BarSeries[];
  xAxis?: readonly XAxis[];
  yAxis?: readonly YAxis[];
  layout?: "horizontal" | "vertical";
  borderRadius?: number;
  onItemClick?: (event: ClickEvent, item: BarItemIdentifier) => void;
}

export const BarChart = x_bar_chart as (props: BarChartProps) => JSX.Element;
