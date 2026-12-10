import { native } from "ziran";

export interface ChartPoint {
  slot: number;
  value: number;
  good: number;
  label: string;
}

export interface ChartBand {
  from: number;
  low: number;
  high: number;
  hasLow: boolean;
  hasHigh: boolean;
  wraps: boolean;
}

export interface ChartRectangle {
  x: number;
  y: number;
  width: number;
  height: number;
}

export interface ChartMark extends ChartRectangle {
  index: number;
  cx: number;
  cy: number;
}

export interface ChartGeometry {
  marks: ChartMark[];
  bands: ChartRectangle[];
  separators: number[];
  line: string;
}

export const chartY = native("charts.chartY") as (
  value: number,
  minimum: number,
  maximum: number,
  height: number
) => number;

export const nearestMark = native("charts.nearestMark") as (
  geometry: ChartGeometry,
  x: number,
  y: number,
  bars: boolean
) => number;

export const chartGeometry = native("charts.chartGeometry") as (
  points: ChartPoint[],
  bands: ChartBand[],
  slots: number,
  mode: string,
  minimum: number,
  maximum: number,
  width: number,
  height: number
) => ChartGeometry;

export const averageLine = native("charts.averageLine") as (
  points: ChartPoint[],
  geometry: ChartGeometry,
  slots: number,
  minimum: number,
  maximum: number,
  height: number
) => string;

export const rectanglePoints = native("charts.rectanglePoints") as (
  rectangles: ChartRectangle[]
) => string;

export const barPoints = native("charts.barPoints") as (
  geometry: ChartGeometry,
  points: ChartPoint[],
  good: boolean
) => string;

export const gridPoints = native("charts.gridPoints") as (
  separators: number[],
  height: number
) => string;
