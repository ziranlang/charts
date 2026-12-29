import { x_bar_chart, x_bar_plot } from "./x-bars.c";
import {
  x_line_chart,
  x_line_plot,
  x_area_plot,
  x_mark_plot,
  x_charts_axis_x,
  x_charts_axis_y,
  x_charts_grid,
  x_charts_container
} from "./x-lines.c";
import { x_pie_chart } from "./x-pies.c";
import { x_scatter_chart } from "./x-scatters.c";
import { x_radar_chart } from "./x-radars.c";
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

type LabelMarkType = "circle" | "square" | "line" | "line+mark";

type ColorGetter<T> = (item: { value: T; dataIndex: number }) => string;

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

type DiscreteMap<V> =
  | { type: "ordinal"; values?: readonly V[] }
  | { type: "piecewise"; thresholds: readonly number[] };

type ContinuousMap = { type: "continuous"; min?: number; max?: number };
type ColorMap<V> = { unknownColor?: string } & (
  | (DiscreteMap<V> & { colors: readonly string[] })
  | (ContinuousMap & { color: readonly [string, string] | ((t: number) => string) })
);

interface AxisLineProps {
  className?: string;
  x1?: number;
  x2?: number;
  y1?: number;
  y2?: number;
  stroke?: string;
  strokeWidth?: number;
}

interface AxisTextProps {
  className?: string;
  x?: number;
  y?: number;
  style?: ChartsTextStyle;
}

interface AxisPresentation {
  sx?: ChartSx;
  className?: string;
  classes?: Partial<
    Record<
      | "root"
      | "directionX"
      | "directionY"
      | "left"
      | "right"
      | "top"
      | "bottom"
      | "line"
      | "tick"
      | "tickContainer"
      | "tickLabel"
      | "label",
      string
    >
  >;
  offset?: number;
  slots?: {
    axisLine?: (props: AxisLineProps) => unknown;
    axisTick?: (props: AxisLineProps) => unknown;
    axisLabel?: (props: AxisTextProps & { text: string }) => unknown;
    axisTickLabel?: (props: AxisTextProps & { text: string }) => unknown;
  };
  slotProps?: {
    axisLine?: AxisLineProps & Record<string, unknown>;
    axisTick?: AxisLineProps & Record<string, unknown>;
    axisLabel?: AxisTextProps & Record<string, unknown>;
    axisTickLabel?: AxisTextProps & Record<string, unknown>;
  };
}

interface CommonAxis<V> extends AxisPresentation {
  groups?: readonly {
    getValue: (value: V, index: number) => string | number;
    tickSize?: number;
    tickLabelStyle?: ChartsTextStyle;
  }[];
  ordinalTimeTicks?: readonly (
    | "years"
    | { isTick: (previous: V, value: V) => boolean; format: (value: V) => string }
  )[];
  hideTooltip?: boolean;
  ignoreTooltip?: boolean;
  colorMap?: ColorMap<V>;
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
  /** Positive transition constant for the symmetric log scale. Defaults to 1. */
  constant?: number;
  scaleType?: "linear" | "log" | "symlog" | "point";
  min?: number;
  max?: number;
  domainSeries?: "visible" | "all";
  domainLimit?: "nice" | "strict";
  tickNumber?: number;
  tickMinStep?: number;
  tickMaxStep?: number;
}

type Scales<V> = CommonAxis<V> &
  Omit<BandAxis, "scaleType"> &
  Omit<LinearAxis, "scaleType"> & {
    scaleType?: "band" | "linear" | "log" | "symlog" | "point";
  };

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

export interface HighlightScope {
  highlight?: "none" | "item" | "series";
  fade?: "none" | "series" | "global";
}

export interface BarSeries {
  highlightScope?: HighlightScope;
  colorGetter?: ColorGetter<number | null>;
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
  labelMarkType?: LabelMarkType;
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

type ChartStyle = Partial<
  Record<
    | "p"
    | "px"
    | "py"
    | "pl"
    | "pr"
    | "pt"
    | "pb"
    | "padding"
    | "m"
    | "mx"
    | "my"
    | "ml"
    | "mr"
    | "mt"
    | "mb"
    | "margin"
    | "gap"
    | "columnGap"
    | "rowGap"
    | "borderRadius"
    | "borderWidth",
    string | number
  >
> & {
  bgcolor?: string;
  backgroundColor?: string;
  color?: string;
  opacity?: number;
  borderColor?: string;
  borderStyle?: string;
  display?: string;
  overflow?: string;
  alignItems?: string;
  justifyContent?: string;
  flexDirection?: string;
  flexWrap?: string;
};
type ChartSx = ChartStyle | readonly (ChartStyle | false)[];

export interface ChartsLegendProps {
  sx?: ChartSx;
  toggleVisibilityOnClick?: boolean;
  direction?: "horizontal" | "vertical";
  className?: string;
  classes?: Partial<
    Record<
      | "root"
      | "horizontal"
      | "vertical"
      | "item"
      | "series"
      | "mark"
      | "label"
      | "hidden",
      string
    >
  >;
  tabIndex?: number;
  onItemClick?: (
    event: ClickEvent,
    item: {
      type: "series";
      label: string;
      color: string;
      seriesId: SeriesId;
      dataIndex?: number;
    },
    index: number
  ) => void;
}

interface CommonChartProps {
  seriesConfig?: Partial<
    Record<
      "bar" | "line" | "pie" | "scatter" | "radar",
      {
        getSeriesWithDefaultValues?: (
          series: any,
          index: number,
          colors: string[],
          theme: "light" | "dark"
        ) => any;
        seriesProcessor?: (
          group: any,
          dataset: readonly Row[] | undefined,
          isItemVisible: (item: { seriesId: SeriesId }) => boolean
        ) => { series: Record<string, unknown>; seriesOrder: SeriesId[] };
      }
    >
  >;
  sx?: ChartSx;
  disableKeyboardNavigation?: boolean;
  focusItemOnClick?: boolean;
  experimentalFeatures?: { keyboardActivation?: boolean };
  highlightedItem?: {
    type?: "bar" | "line" | "scatter" | "pie" | "radar";
    seriesId: SeriesId;
    dataIndex?: number;
  } | null;
  children?: unknown;
  id?: string;
  className?: string;
  /** Without it the chart is as wide as the element around it. */
  width?: number;
  height?: number;
  margin?: number | ChartsMargin;
  colors?: readonly string[] | ((mode: "light" | "dark") => readonly string[]);
  dataset?: readonly Row[];
  /** What a screen reader calls the chart. Without it, it reads the values. */
  title?: string;
  desc?: string;
  hideLegend?: boolean;
  showToolbar?: boolean;
  slots?: AxisPresentation["slots"] & {
    toolbar?: (props: Record<string, unknown>) => unknown;
    legend?: (props: ChartsLegendProps) => unknown;
  };
  slotProps?: AxisPresentation["slotProps"] & {
    legend?: ChartsLegendProps;
    tooltip?: {
      anchor?: "node" | "pointer";
      position?: "top" | "bottom" | "left" | "right";
      slots?: { root?: string };
      slotProps?: { root?: Record<string, unknown> };
      trigger?: "axis" | "item" | "none";
      sort?: "asc" | "desc" | "none";
      classes?: Partial<
        Record<
          | "root"
          | "paper"
          | "table"
          | "row"
          | "cell"
          | "labelCell"
          | "valueCell"
          | "mark"
          | "markContainer",
          string
        >
      >;
    };
    toolbar?: Record<string, unknown>;
  };
  loading?: boolean;
  localeText?: {
    loading?: string;
    noData?: string;
    a11yConnector?: string;
    a11yNoValue?: string;
  };
  grid?: { vertical?: boolean; horizontal?: boolean };
  /** Nothing moves yet, with or without it. */
  skipAnimation?: boolean;
}

export interface AxisInteraction {
  axisId: AxisId;
  dataIndex: number;
}

interface AxisHighlights {
  brushConfig?: {
    enabled?: boolean;
    preventHighlight?: boolean;
    preventTooltip?: boolean;
  };
  tooltipAxis?: readonly AxisInteraction[];
  disableAxisListener?: boolean;
  onAxisClick?: (
    event: ClickEvent,
    data: {
      dataIndex: number;
      axisValue: string | number;
      seriesValues: Record<SeriesId, number | null | undefined>;
    }
  ) => void;
  onHighlightedAxisChange?: (axes: AxisInteraction[]) => void;
  onTooltipAxisChange?: (axes: AxisInteraction[]) => void;
  highlightedAxis?: readonly AxisInteraction[];
  axisHighlight?: { x?: "line" | "band" | "none"; y?: "line" | "band" | "none" };
}

export interface BarChartProps
  extends CommonChartProps, AxisHighlights, SeriesVisibility<"bar"> {
  renderer?: "svg-single" | "svg-batch";
  axesGap?: number;
  series: readonly BarSeries[];
  xAxis?: readonly XAxis[];
  yAxis?: readonly YAxis[];
  layout?: "horizontal" | "vertical";
  borderRadius?: number;
  onHighlightChange?: (item: BarItemIdentifier | null) => void;
  tooltipItem?: { type?: "bar"; seriesId: SeriesId; dataIndex: number } | null;
  onTooltipItemChange?: (item: BarItemIdentifier | null) => void;
  onItemClick?: (event: ClickEvent, item: BarItemIdentifier) => void;
}

export const BarChart = x_bar_chart as (props: BarChartProps) => JSX.Element;

/** How a line bends between its points, which the original names after d3. */
export type CurveType =
  | "catmullRom"
  | "linear"
  | "monotoneX"
  | "monotoneY"
  | "natural"
  | "step"
  | "stepAfter"
  | "stepBefore"
  | "bumpX"
  | "bumpY";

export interface LineItemIdentifier {
  type: "line";
  seriesId: SeriesId;
  dataIndex: number;
}

export interface LineSeries {
  highlightScope?: HighlightScope;
  colorGetter?: ColorGetter<number | null>;
  type?: "line";
  id?: SeriesId;
  data?: readonly (number | null)[];
  dataKey?: string;
  /** The rows of the dataset, which the original leaves untyped. */
  valueGetter?: (item: any) => number | null;
  valueFormatter?: (value: number | null, context: { dataIndex: number }) => string;
  labelMarkType?: LabelMarkType;
  label?: string | ((location: "tooltip" | "legend") => string);
  color?: string;
  xAxisId?: AxisId;
  yAxisId?: AxisId;
  stack?: string;
  stackOffset?: "none" | "diverging" | "expand" | "silhouette";
  stackOrder?: StackOrderType;
  /** Whether the line fills the ground under it, which its presence alone gives. */
  area?: boolean;
  /** Where that ground is. A name of an end keeps it out of the domain. */
  baseline?: number | "min" | "max";
  curve?: CurveType;
  strictStepCurve?: boolean;
  /** Whether a missing value is skipped instead of cutting the line. */
  connectNulls?: boolean;
  disableHighlight?: boolean;
  showMark?:
    | "start"
    | "end"
    | boolean
    | ((item: {
        x: number;
        y: number;
        index: number;
        position: unknown;
        value: number;
      }) => boolean);
  shape?: "circle" | "cross" | "diamond" | "square" | "star" | "triangle" | "wye";
}

type SeriesHover<T> = { type: T; seriesId: SeriesId; dataIndex?: number } | null;

export interface LineChartProps
  extends CommonChartProps, AxisHighlights, SeriesVisibility<"line"> {
  onHighlightChange?: (item: SeriesHover<"line">) => void;
  tooltipItem?: { type?: "line"; seriesId: SeriesId; dataIndex: number } | null;
  onTooltipItemChange?: (item: SeriesHover<"line">) => void;
  disableLineItemHighlight?: boolean;
  axesGap?: number;
  series: readonly LineSeries[];
  xAxis?: readonly XAxis[];
  yAxis?: readonly YAxis[];
  onLineClick?: (event: ClickEvent, item: LineItemIdentifier) => void;
  onAreaClick?: (event: ClickEvent, item: LineItemIdentifier) => void;
  /** Where a mark of a line stands, which a chart of lines draws last. */
  onMarkClick?: (event: ClickEvent, item: LineItemIdentifier) => void;
}

export const LineChart = x_line_chart as (props: LineChartProps) => JSX.Element;

/** One plot of a composed chart, which the container holds with the rest. */
export interface ChartsContainerProps extends CommonChartProps {
  xAxis?: readonly XAxis[];
  yAxis?: readonly YAxis[];
}

export const ChartsContainer = x_charts_container as (
  props: ChartsContainerProps
) => JSX.Element;

export const BarPlot = x_bar_plot as (props?: Record<string, never>) => JSX.Element;
export const LinePlot = x_line_plot as (props?: Record<string, never>) => JSX.Element;
export const AreaPlot = x_area_plot as (props?: Record<string, never>) => JSX.Element;
export const MarkPlot = x_mark_plot as (props?: Record<string, never>) => JSX.Element;

export interface ChartsAxisProps extends AxisPresentation {
  axisId?: AxisId;
  position?: "top" | "bottom" | "left" | "right" | "none";
}

export const ChartsXAxis = x_charts_axis_x as (props: ChartsAxisProps) => JSX.Element;
export const ChartsYAxis = x_charts_axis_y as (props: ChartsAxisProps) => JSX.Element;

export interface ChartsGridProps {
  vertical?: boolean;
  horizontal?: boolean;
}

export const ChartsGrid = x_charts_grid as (props: ChartsGridProps) => JSX.Element;

/** One slice of a pie, which the chart of the original turns into an arc. */
export interface PieItem {
  id?: SeriesId;
  value: number;
  labelMarkType?: LabelMarkType;
  label?: string | ((location: "arc" | "tooltip" | "legend") => string);
  color?: string;
}

interface PieArcOverride {
  cornerRadius?: number;
  paddingAngle?: number;
  color?: string;
  additionalRadius?: number;
  innerRadius?: number;
  outerRadius?: number;
  arcLabelRadius?: number;
}

interface PieDatum extends PieItem {
  index: number;
  hidden: boolean;
  startAngle: number;
  endAngle: number;
  padAngle: number;
}

export interface PieSeries {
  cornerRadius?: number;
  colorGetter?: ColorGetter<PieItem>;
  sortingValues?: "asc" | "desc" | "none" | ((a: number, b: number) => number);
  highlighted?: PieArcOverride;
  faded?: PieArcOverride;
  highlightScope?: HighlightScope;
  labelMarkType?: LabelMarkType;
  type?: "pie";
  id?: SeriesId;
  data: readonly PieItem[];
  /** The corner of the pie that the slices stand on, in degrees. */
  startAngle?: number;
  endAngle?: number;
  paddingAngle?: number;
  innerRadius?: number | string;
  outerRadius?: number | string;
  /** How far from the center the labels of the slices stand, in pixels. */
  arcLabelMinAngle?: number;
  arcLabelRadius?: number | string;
  /** What the slices write: their name, their value, or whatever a function says. */
  arcLabel?:
    | "label"
    | "value"
    | "formattedValue"
    | ((
        item: PieDatum & { dataIndex: number; formattedValue: string }
      ) => string | null | undefined);
  valueFormatter?: (item: PieDatum, context: { dataIndex: number }) => string;
  color?: string;
  cx?: number | string;
  cy?: number | string;
}

export interface PieItemIdentifier {
  type: "pie";
  seriesId: SeriesId;
  dataIndex: number;
}

interface PieVisibility {
  type?: "pie";
  seriesId: SeriesId;
  dataIndex?: number;
}

export interface PieChartProps extends CommonChartProps {
  dataset?: readonly Row[];
  hiddenItems?: readonly PieVisibility[];
  initialHiddenItems?: readonly PieVisibility[];
  onHiddenItemsChange?: (items: PieItemIdentifier[]) => void;
  onHighlightChange?: (item: PieItemIdentifier | null) => void;
  tooltipItem?: { type?: "pie"; seriesId: SeriesId; dataIndex: number } | null;
  onTooltipItemChange?: (item: PieItemIdentifier | null) => void;
  onItemClick?: (
    event: ClickEvent,
    item: PieItemIdentifier,
    slice: PieDatum & {
      dataIndex: number;
      formattedValue: string;
    }
  ) => void;
  series: readonly PieSeries[];
}

export const PieChart = x_pie_chart as (props: PieChartProps) => JSX.Element;

/** One point of a chart of scattered points. */
export interface ScatterItem {
  id?: SeriesId;
  x: number;
  y: number;
  z?: number;
  colorValue?: number;
  sizeValue?: number;
  /** Radius in SVG units, overriding markerSize. Zero hides the mark. */
  radius?: number;
}

export interface ScatterSeries {
  highlightScope?: HighlightScope;
  colorAxisId?: AxisId;
  sizeAxisId?: AxisId;
  zAxisId?: AxisId;
  colorGetter?: ColorGetter<ScatterItem>;
  type?: "scatter";
  id?: SeriesId;
  data?: readonly ScatterItem[];
  valueGetter?: (item: any) => ScatterItem;
  /** Join consecutive points in data order with straight segments. */
  line?: boolean;
  /** Default radius in SVG units (4). Set to zero for a line-only series. */
  markerSize?: number;
  labelMarkType?: LabelMarkType;
  label?: string | ((location: "tooltip" | "legend") => string);
  color?: string;
  xAxisId?: AxisId;
  yAxisId?: AxisId;
  valueFormatter?: (
    value: ScatterItem,
    context: { dataIndex: number }
  ) => string | null;
  /** The keys of the dataset that hold the x and y of every point. */
  datasetKeys?: {
    x: string;
    y: string;
    id?: string;
    z?: string;
    colorValue?: string;
    sizeValue?: string;
  };
}

export interface ScatterItemIdentifier {
  type: "scatter";
  seriesId: SeriesId;
  dataIndex: number;
}

interface SeriesVisibility<T extends string> {
  hiddenItems?: readonly { type?: T; seriesId: SeriesId }[];
  initialHiddenItems?: readonly { type?: T; seriesId: SeriesId }[];
  onHiddenItemsChange?: (
    items: { type: T; seriesId: SeriesId; dataIndex?: number }[]
  ) => void;
}

export interface ScatterChartProps
  extends CommonChartProps, AxisHighlights, SeriesVisibility<"scatter"> {
  renderer?: "svg-single" | "svg-batch";
  hitAreaRadius?: number | "item";
  disableHitArea?: boolean;
  /** @deprecated MUI 9.20 uses disableHitArea. */
  disableClosestPoint?: boolean;
  /** @deprecated MUI 9.20 uses disableHitArea. */
  disableVoronoi?: boolean;
  onHighlightChange?: (item: ScatterItemIdentifier | null) => void;
  tooltipItem?: { type?: "scatter"; seriesId: SeriesId; dataIndex: number } | null;
  onTooltipItemChange?: (item: ScatterItemIdentifier | null) => void;
  onItemClick?: (event: ClickEvent, item: ScatterItemIdentifier) => void;
  zAxis?: readonly {
    id?: AxisId;
    data?: readonly (string | number)[];
    dataKey?: string;
    valueGetter?: (item: any) => string | number;
    colorMap?: ColorMap<string | number>;
    min?: number;
    max?: number;
    sizeMap?:
      | (ContinuousMap & {
          size: readonly [number, number] | ((t: number) => number);
          interpolator?: "linear" | "log" | "sqrt";
        })
      | (DiscreteMap<string | number> & {
          sizes: readonly number[];
          unknownSize?: number;
        });
  }[];
  axesGap?: number;
  series: readonly ScatterSeries[];
  xAxis?: readonly (XAxis<number> & { scaleType?: "linear" | "log" | "symlog" })[];
  yAxis?: readonly (YAxis<number> & { scaleType?: "linear" | "log" | "symlog" })[];
}

export const ScatterChart = x_scatter_chart as (
  props: ScatterChartProps
) => JSX.Element;

/** One metric of a radar, which a plain name in `metrics` also gives. */
export interface RadarMetric {
  name: string;
  min?: number;
  max?: number;
}

/** The metrics that a radar shows around its circle. */
export interface RadarConfig {
  metrics: readonly (string | RadarMetric)[];
  /** The top of every metric that does not name its own. */
  max?: number;
  /** Where the first metric stands, in degrees from the top. */
  startAngle?: number;
  /** How far the names stand from the corners of the grid, in pixels. */
  labelGap?: number;
  labelFormatter?: (name: string, context: { location: "tick" | "tooltip" }) => string;
}

export interface RadarSeries {
  valueFormatter?: (
    value: number | null,
    context: { dataIndex: number }
  ) => string | null;
  highlightScope?: HighlightScope;
  colorGetter?: ColorGetter<number | null>;
  type?: "radar";
  id?: SeriesId;
  data: readonly (number | null)[];
  labelMarkType?: LabelMarkType;
  label?: string | ((location: "tooltip" | "legend") => string);
  color?: string;
  /** Whether the line of the series carries a mark on every metric. */
  hideMark?: boolean;
  /** Whether the area of the series takes its color. */
  fillArea?: boolean;
}

export interface RadarItemIdentifier {
  type: "radar";
  seriesId: SeriesId;
  dataIndex: number;
}

export interface RadarChartProps extends CommonChartProps, SeriesVisibility<"radar"> {
  apiRef?: { current: object | null };
  onAxisClick?: AxisHighlights["onAxisClick"];
  onHighlightChange?: (item: SeriesHover<"radar">) => void;
  highlight?: "axis" | "series" | "none";
  onAreaClick?: (event: ClickEvent, item: RadarItemIdentifier) => void;
  onMarkClick?: (event: ClickEvent, item: RadarItemIdentifier) => void;
  series: readonly RadarSeries[];
  radar: RadarConfig;
  /** How many rings the grid holds. */
  divisions?: number;
  shape?: "sharp" | "circular";
  /** What fills every second band, or nothing at all. */
  stripeColor?: ((index: number) => string) | null;
}

export const RadarChart = x_radar_chart as (props: RadarChartProps) => JSX.Element;
