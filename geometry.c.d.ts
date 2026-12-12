import type { ChartPoint, ChartBand, ChartRectangle, ChartGeometry } from "./geometry";

export function chart_y(
  value: number,
  minimum: number,
  maximum: number,
  height: number
): number;

export function chart_pick_mark(
  geometry: ChartGeometry,
  x: number,
  y: number,
  bars: boolean
): number;

export function chart_geometry(
  points: ChartPoint[],
  bands: ChartBand[],
  slots: number,
  mode: string,
  minimum: number,
  maximum: number,
  width: number,
  height: number
): ChartGeometry;

export function chart_average_line(
  points: ChartPoint[],
  geometry: ChartGeometry,
  slots: number,
  minimum: number,
  maximum: number,
  height: number
): string;

export function chart_rectangle_points(rectangles: ChartRectangle[]): string;

export function chart_colored_bars(
  geometry: ChartGeometry,
  points: ChartPoint[],
  good: boolean
): string;

export function chart_grid_points(separators: number[], height: number): string;
