import type { LinePoint, LineSeries, SeriesSelection, SeriesStroke } from "./series";

export function chart_series_x(point: LinePoint, width: number): number;

export function chart_series_y(
  series: LineSeries,
  point: LinePoint,
  height: number
): number;

export function chart_series_strokes(
  rows: LineSeries[],
  width: number,
  height: number
): SeriesStroke[];

export function chart_segment_distance(
  x: number,
  y: number,
  x1: number,
  y1: number,
  x2: number,
  y2: number
): number;

export function chart_nearest_series(
  rows: LineSeries[],
  selected: SeriesSelection,
  x: number,
  y: number,
  width: number,
  height: number,
  radius: number
): SeriesSelection;

export function chart_series_selection(
  rows: LineSeries[],
  selection: SeriesSelection
): number;

export function chart_series_key(
  rows: LineSeries[],
  selection: SeriesSelection,
  key: string
): SeriesSelection;
