import {
  chart_series_x,
  chart_series_y,
  chart_series_strokes,
  chart_segment_distance,
  chart_nearest_series,
  chart_series_selection,
  chart_series_key
} from "./series.c";
import "./chart.c";

export interface LinePoint {
  x: number;
  value: number;
  label: string;
}

export interface LineSeries {
  id: string;
  label: string;
  color: string;
  points: LinePoint[];
  minimum: number;
  maximum: number;
  bottomLabel: string;
  topLabel: string;
}

export interface SeriesSelection {
  id: string;
  index: number;
}

export interface SeriesStroke {
  color: string;
  path: string;
  width: number;
}

export const seriesX = chart_series_x as (point: LinePoint, width: number) => number;

export const seriesY = chart_series_y as (
  series: LineSeries,
  point: LinePoint,
  height: number
) => number;

export const seriesStrokes = chart_series_strokes as (
  rows: LineSeries[],
  width: number,
  height: number
) => SeriesStroke[];

export const segmentDistance = chart_segment_distance as (
  x: number,
  y: number,
  x1: number,
  y1: number,
  x2: number,
  y2: number
) => number;

export const nearestSeries = chart_nearest_series as (
  rows: LineSeries[],
  selected: SeriesSelection,
  x: number,
  y: number,
  width: number,
  height: number,
  radius: number
) => SeriesSelection;

export const seriesSelection = chart_series_selection as (
  rows: LineSeries[],
  selection: SeriesSelection
) => number;

export const seriesKey = chart_series_key as (
  rows: LineSeries[],
  selection: SeriesSelection,
  key: string
) => SeriesSelection;
