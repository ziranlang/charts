import { native } from "ziran";

export const inspection = native("charts.inspection") as (chart: string) => {
  key: string;
  index: number;
  pinned: boolean;
};

export const inspectChart = native("charts.inspectChart") as (
  chart: string,
  key: string,
  index: number,
  pinned: boolean
) => boolean;

export const clearInspection = native("charts.clearInspection") as (
  chart: string,
  hoverOnly: boolean
) => boolean;
