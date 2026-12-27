/** Settings, the simulated replay buffer and text formatting. No DOM. */
import {
  DEFAULT_BUTTON_COUNT,
  DEFAULT_FILENAME_TEMPLATE,
  DEFAULT_TITLE_FALLBACK,
  MAX_BUFFER_LENGTH,
  saveButtonSlots,
} from '../../data/demo';
import type { Combo } from './hotkeys';

export interface SaveButton {
  seconds: number;
  /** Empty shows the default "Last ..." text */
  label: string;
}

/** Hotkey slots are the button slots, then Save Replay Buffer. */
export const FULL_BUFFER = saveButtonSlots.length;

export interface Settings {
  buttons: SaveButton[];
  hotkeys: (Combo | null)[];
  inMemoryClips: boolean;
  customFilenames: boolean;
  filenameTemplate: string;
  titleFallback: string;
  /** The media source finished clips load into, or empty for none */
  clipSource: string;
}

export function defaultSettings(): Settings {
  return {
    buttons: saveButtonSlots.slice(0, DEFAULT_BUTTON_COUNT).map(({ seconds }) => ({ seconds, label: '' })),
    hotkeys: Array.from({ length: FULL_BUFFER + 1 }, () => null),
    inMemoryClips: false,
    customFilenames: false,
    filenameTemplate: DEFAULT_FILENAME_TEMPLATE,
    titleFallback: DEFAULT_TITLE_FALLBACK,
    clipSource: '',
  };
}

export function clampInt(value: string, min: number, max: number, fallback: number): number {
  const n = Number.parseInt(value, 10);
  return Number.isNaN(n) ? fallback : Math.max(min, Math.min(max, n));
}

export const clampDuration = (value: string, fallback: number) => clampInt(value, 1, MAX_BUFFER_LENGTH, fallback);

/** formatDurationValue in src/utils/duration-format.cpp */
export function formatDurationValue(seconds: number): string {
  const clamped = Math.max(1, seconds);
  const unit = (value: number, name: string) => `${value} ${name}${value === 1 ? '' : 's'}`;
  if (clamped >= 3600 && clamped % 3600 === 0) return unit(clamped / 3600, 'Hour');
  if (clamped >= 60 && clamped % 60 === 0) return unit(clamped / 60, 'Minute');
  return unit(clamped, 'Second');
}

export const formatDurationLabel = (seconds: number) => `Last ${formatDurationValue(seconds)}`;

export function formatClock(seconds: number): string {
  const whole = Math.floor(seconds);
  const h = Math.floor(whole / 3600);
  const m = Math.floor((whole % 3600) / 60);
  const s = String(whole % 60).padStart(2, '0');
  return h ? `${h}:${String(m).padStart(2, '0')}:${s}` : `${m}:${s}`;
}

/** The held time is worked out from a start timestamp, so it never drifts. Times are in ms. */
export class ReplayBuffer {
  private startedAt: number | null;
  length: number;

  constructor(length: number, held: number, now: number) {
    this.length = length;
    this.startedAt = now - held * 1000;
  }

  get running(): boolean {
    return this.startedAt !== null;
  }

  /** Seconds held, capped at the buffer length */
  held(now: number): number {
    return this.startedAt === null ? 0 : Math.min(this.length, (now - this.startedAt) / 1000);
  }

  start(now: number): void {
    this.startedAt ??= now;
  }

  stop(): void {
    this.startedAt = null;
  }
}
