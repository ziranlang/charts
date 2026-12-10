import { native } from "ziran";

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

export const seriesX = native("charts.seriesX") as (
  point: LinePoint,
  width: number
) => number;

export const seriesY = native("charts.seriesY") as (
  series: LineSeries,
  point: LinePoint,
  height: number
) => number;

export const seriesStrokes = native("charts.seriesStrokes") as (
  rows: LineSeries[],
  width: number,
  height: number
) => SeriesStroke[];

export const segmentDistance = native("charts.segmentDistance") as (
  x: number,
  y: number,
  x1: number,
  y1: number,
  x2: number,
  y2: number
) => number;

export const nearestSeries = native("charts.nearestSeries") as (
  rows: LineSeries[],
  selected: SeriesSelection,
  x: number,
  y: number,
  width: number,
  height: number,
  radius: number
) => SeriesSelection;

export const seriesSelection = native("charts.seriesSelection") as (
  rows: LineSeries[],
  selection: SeriesSelection
) => number;

export const seriesKey = native("charts.seriesKey") as (
  rows: LineSeries[],
  selection: SeriesSelection,
  key: string
) => SeriesSelection;
