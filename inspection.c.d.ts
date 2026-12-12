export function chart_current_inspection(chart: string): {
  key: string;
  index: number;
  pinned: boolean;
};

export function chart_set_inspection(
  chart: string,
  key: string,
  index: number,
  pinned: boolean
): boolean;

export function chart_clear_inspection(chart: string, hoverOnly: boolean): boolean;
