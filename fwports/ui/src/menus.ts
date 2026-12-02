// The pedal's menus as waveod Studio draws them (studio/ui/src/lib/menus.ts): colour and line icon per tag.

export const MENU: Record<string, { color: string; icon: string }> = {
  DYN: { color: '#17D0D8', icon: 'M12 3v6M9 6l3 3 3-3M12 21v-6M9 18l3-3 3 3M4 12h16' },
  FX: { color: '#E698DF', icon: 'M3 8h7c3 0 4 2 5 5s2 5 6 5' },
  WAH: { color: '#FE93A4', icon: 'M5 20l3-15h8l3 15zM9.5 10h5' },
  DRV: { color: '#FF958D', icon: 'M3 12h2l3-6h3v12h3l3-6h4' },
  AMP: { color: '#F4A25C', icon: 'M3 6h18v12H3zM3 10h18M7 14v.5M11 14v.5M15 14v.5' },
  CAB: { color: '#D1B64A', icon: 'M4 4h16v16H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0' },
  IR: { color: '#D1B64A', icon: 'M4 4h16v16H4zM8 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0' },
  EQ: { color: '#80CD82', icon: 'M6 4v16M12 4v16M18 4v16M4 9h4M10 15h4M16 7h4' },
  MOD: { color: '#C4A4FE', icon: 'M2 12c2-5 4-5 6 0s4 5 6 0 4-5 6 0' },
  DLY: { color: '#73BDFF', icon: 'M3 12a4 4 0 1 0 8 0a4 4 0 1 0-8 0M14 9a3 3 0 0 1 0 6M18 10a2 2 0 0 1 0 4' },
  RVB: { color: '#36D2BA', icon: 'M4 20A16 16 0 0 1 20 4M4 20a10 10 0 0 1 10-10M4 20a4 4 0 0 1 4-4' },
  CLN: { color: '#FD9976', icon: 'M3 6h18v12H3zM3 10h18M7 14v.5M11 14v.5M15 14v.5' },
  VOL: { color: '#B5C159', icon: 'M4 9h4l5-4v14l-5-4H4zM17 9c1.5 1.5 1.5 4.5 0 6' },
};

export const ICON = {
  file: 'M6 3h8l4 4v14H6zM14 3v4h4M9 13h6M9 17h4',
  folder: 'M3 7h6l2 2h10v10H3z',
  check: 'M5 12l5 5 9-10',
  close: 'M6 6l12 12M18 6L6 18',
  chip: 'M7 7h10v10H7zM9 3v4M15 3v4M9 17v4M15 17v4M3 9h4M3 15h4M17 9h4M17 15h4',
  back: 'M15 5l-7 7 7 7',
};

export function menu(tag: string | null) {
  return (tag && MENU[tag]) || { color: '#8A8780', icon: 'M12 7v10M7 12h10' };
}
