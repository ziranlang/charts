import type {
  ChartOptions,
  IChartApi,
  ISeriesApi,
  SeriesMarker
} from "./lightweight-charts";

export function lw_create_chart(host: HTMLElement, options?: ChartOptions): IChartApi;

export function lw_markers(series: ISeriesApi, markers: SeriesMarker[]): void;

export function lw_constants(): {
  colors: { Solid: string };
  modes: { Normal: number };
  styles: { Solid: number; Dotted: number; Dashed: number };
};
