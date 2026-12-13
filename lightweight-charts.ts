import { lw_create_chart, lw_markers, lw_constants } from "./lightweight.c";
import "./lightweight-view.c";
import "./chart.c";
import "./geometry.c";
import "../time/time.c";

export type UTCTimestamp = number;
export type Time = string | UTCTimestamp;
export type AutoscaleInfo = { priceRange: { minValue: number; maxValue: number } };
export type SeriesKind = "Line" | "Candlestick" | "Histogram" | "Baseline";
export type SeriesValue = { time: Time; value: number; color?: string };
export type CandleValue = {
  time: Time;
  open: number;
  high: number;
  low: number;
  close: number;
  color?: string;
};
export type ChartRow = SeriesValue | CandleValue | { time: Time };
export type PriceLine = {
  price: number;
  color: string;
  title?: string;
  lineWidth?: number;
  lineStyle?: number;
  axisLabelVisible?: boolean;
};
export type SeriesMarker = {
  time: Time;
  position: string;
  shape: string;
  color: string;
  text?: string;
  size?: number;
};
export type LogicalRange = { from: number; to: number };
export type SeriesOptions = {
  priceScaleId?: string;
  priceFormat?: {
    type: string;
    minMove?: number;
    formatter?: (value: number) => string;
  };
  color?: string;
  lineWidth?: number;
  lineStyle?: number;
  lastValueVisible?: boolean;
  priceLineVisible?: boolean;
  upColor?: string;
  downColor?: string;
  wickUpColor?: string;
  wickDownColor?: string;
  borderVisible?: boolean;
  baseValue?: { type: string; price: number };
  topLineColor?: string;
  bottomLineColor?: string;
  topFillColor1?: string;
  topFillColor2?: string;
  bottomFillColor1?: string;
  bottomFillColor2?: string;
  autoscaleInfoProvider?: (
    original: () => AutoscaleInfo | null
  ) => AutoscaleInfo | null;
};
export type ChartOptions = {
  width?: number;
  height?: number;
  autoSize?: boolean;
  layout?: {
    background?: { type: string; color: string };
    textColor?: string;
    fontFamily?: string;
    attributionLogo?: boolean;
    panes?: { separatorColor?: string; separatorHoverColor?: string };
  };
  grid?: { vertLines?: { color: string }; horzLines?: { color: string } };
  rightPriceScale?: { borderColor?: string; minimumWidth?: number };
  timeScale?: {
    borderColor?: string;
    minBarSpacing?: number;
    lockVisibleTimeRangeOnResize?: boolean;
    timeVisible?: boolean;
    secondsVisible?: boolean;
  };
  crosshair?: { mode: number };
  localization?: { priceFormatter: (price: number) => string };
  handleScale?: {
    axisPressedMouseMove?: { price: boolean };
    axisDoubleClickReset?: { price: boolean };
  };
};
export type IPriceScaleApi = {
  applyOptions: (options: { scaleMargins: { top: number; bottom: number } }) => void;
  setVisibleRange: (range: LogicalRange) => void;
};
export type ISeriesApi = {
  setData: (data: ChartRow[]) => void;
  applyOptions: (options: SeriesOptions) => void;
  priceScale: () => IPriceScaleApi;
  priceToCoordinate: (price: number) => number | null;
  createPriceLine: (options: PriceLine) => PriceLine;
  removePriceLine: (line: PriceLine) => void;
};
export type TimeScaleApi = {
  fitContent: () => void;
  setVisibleRange: (range: { from: Time; to: Time }) => void;
  setVisibleLogicalRange: (range: LogicalRange) => void;
  subscribeVisibleLogicalRangeChange: (
    listener: (range: LogicalRange | null) => void
  ) => void;
  timeToCoordinate: (time: Time) => number | null;
  width: () => number;
};
export type ChartEvent = {
  time?: Time;
  sourceEvent?: { type: string; clientX: number; clientY: number };
  seriesData: { get: (series: ISeriesApi) => SeriesValue | CandleValue | undefined };
};
export type PaneApi = {
  setStretchFactor: (stretch: number) => void;
  getHeight: () => number;
};
export type IChartApi = {
  addSeries: (kind: SeriesKind, options?: SeriesOptions, pane?: number) => ISeriesApi;
  applyOptions: (options: ChartOptions) => void;
  panes: () => PaneApi[];
  priceScale: (id: string) => IPriceScaleApi;
  timeScale: () => TimeScaleApi;
  subscribeCrosshairMove: (listener: (event: ChartEvent) => void) => void;
  subscribeClick: (listener: (event: ChartEvent) => void) => void;
  setCrosshairPosition: (price: number, time: Time, series: ISeriesApi) => void;
  remove: () => void;
};
export const LineSeries: SeriesKind = "Line";
export const BaselineSeries: SeriesKind = "Baseline";
export const HistogramSeries: SeriesKind = "Histogram";
export const CandlestickSeries: SeriesKind = "Candlestick";
const constants = lw_constants() as {
  colors: { Solid: string };
  modes: { Normal: number };
  styles: { Solid: number; Dotted: number; Dashed: number };
};
export const ColorType = constants.colors;
export const CrosshairMode = constants.modes;
export const LineStyle = constants.styles;
export const createChart = lw_create_chart as (
  container: HTMLElement,
  options?: ChartOptions
) => IChartApi;
export const createSeriesMarkers = lw_markers as (
  series: ISeriesApi,
  markers: SeriesMarker[]
) => void;
