import {
  chart_current_inspection,
  chart_set_inspection,
  chart_clear_inspection
} from "./inspection.c";
import "./chart.c";

export const inspection = chart_current_inspection as (chart: string) => {
  key: string;
  index: number;
  pinned: boolean;
};

export const inspectChart = chart_set_inspection as (
  chart: string,
  key: string,
  index: number,
  pinned: boolean
) => boolean;

export const clearInspection = chart_clear_inspection as (
  chart: string,
  hoverOnly: boolean
) => boolean;
