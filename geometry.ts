import {
  chart_y,
  chart_pick_mark,
  chart_geometry,
  chart_average_line,
  chart_rectangle_points,
  chart_colored_bars,
  chart_grid_points
} from "./geometry.c";
import "./chart.c";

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

export const chartY = chart_y as (
  value: number,
  minimum: number,
  maximum: number,
  height: number
) => number;

export const nearestMark = chart_pick_mark as (
  geometry: ChartGeometry,
  x: number,
  y: number,
  bars: boolean
) => number;

export const chartGeometry = chart_geometry as (
  points: ChartPoint[],
  bands: ChartBand[],
  slots: number,
  mode: string,
  minimum: number,
  maximum: number,
  width: number,
  height: number
) => ChartGeometry;

export const averageLine = chart_average_line as (
  points: ChartPoint[],
  geometry: ChartGeometry,
  slots: number,
  minimum: number,
  maximum: number,
  height: number
) => string;

export const rectanglePoints = chart_rectangle_points as (
  rectangles: ChartRectangle[]
) => string;

export const barPoints = chart_colored_bars as (
  geometry: ChartGeometry,
  points: ChartPoint[],
  good: boolean
) => string;

export const gridPoints = chart_grid_points as (
  separators: number[],
  height: number
) => string;
