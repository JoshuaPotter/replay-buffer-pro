/**
 * Clip file names. The custom format is a port of src/utils/filename-format.cpp, after the
 * few patterns of OBS's formatter that the demo supports. No DOM.
 */
import { DEMO_PROGRAM, TRIMMED_SUFFIX } from '../../data/demo';

export type FilenameTokens = typeof DEMO_PROGRAM;

const EXTENSION = '.mkv';
/** NTFS's 255, less the extension, the ".rbp-partial" suffix and room for a number */
const MAX_NAME_BYTES = 235;

const PLUGIN_TOKENS: [string, keyof FilenameTokens][] = [
  ['%TITLE', 'title'],
  ['%WINDOW_TITLE', 'title'],
  ['%EXECUTABLE', 'executable'],
  ['%CAPTURE_SOURCE', 'captureSource'],
  ['%SCENE', 'scene'],
];

const two = (n: number) => String(n).padStart(2, '0');

function datePatterns(at: Date): [string, string][] {
  const name = (options: Intl.DateTimeFormatOptions) => at.toLocaleDateString('en-US', options);
  return [
    ['%%', '%'],
    ['%CCYY', String(at.getFullYear())],
    ['%YY', two(at.getFullYear() % 100)],
    ['%MM', two(at.getMonth() + 1)],
    ['%DD', two(at.getDate())],
    ['%hh', two(at.getHours())],
    ['%mm', two(at.getMinutes())],
    ['%ss', two(at.getSeconds())],
    ['%A', name({ weekday: 'long' })],
    ['%B', name({ month: 'long' })],
  ];
}

const tokenAt = (text: string, at: number) => PLUGIN_TOKENS.find(([token]) => text.startsWith(token, at));

/** Adds a % before the plugin's tokens, so the date patterns leave them alone */
function escapeTokens(format: string): string {
  let escaped = '';
  for (let at = 0; at < format.length; at++) {
    if (tokenAt(format, at)) escaped += '%';
    escaped += format[at];
  }
  return escaped;
}

function expandDatePatterns(format: string, date: Date): string {
  const patterns = datePatterns(date);
  let out = '';
  for (let at = 0; at < format.length; ) {
    const match = patterns.find(([pattern]) => format.startsWith(pattern, at));
    out += match ? match[1] : format[at];
    at += match ? match[0].length : 1;
  }
  return out;
}

const bytes = (text: string) => new TextEncoder().encode(text).length;

/** Cuts to at most `max` UTF-8 bytes without splitting a character */
function truncateUtf8(text: string, max: number): string {
  let out = '';
  let size = 0;
  for (const char of text) {
    size += bytes(char);
    if (size > max) break;
    out += char;
  }
  return out;
}

function expand(format: string, tokens: FilenameTokens): string {
  let name = '';
  for (let at = 0; at < format.length; ) {
    const match = tokenAt(format, at);
    name += match ? tokens[match[1]] || 'Unknown' : format[at];
    at += match ? match[0].length : 1;
  }
  return name.replace(/[<>:"/\\|?*\u0000-\u001f]/g, '_');
}

export function expandFilenameFormat(format: string, tokens: FilenameTokens, maxBytes: number): string {
  let name = expand(format, tokens);
  if (bytes(name) > maxBytes) {
    const excess = bytes(name) - maxBytes;
    if (bytes(tokens.title) > excess) {
      const title = truncateUtf8(tokens.title, bytes(tokens.title) - excess);
      name = expand(format, { ...tokens, title });
    }
    name = truncateUtf8(name, maxBytes);
  }
  // Windows drops trailing dots and spaces
  return name.replace(/[. ]+$/, '');
}

export interface NameRequest {
  at: Date;
  /** A save button's clip rather than the full buffer */
  segment: boolean;
  /** Null when custom filenames are off */
  custom: { format: string; titleFallback: string } | null;
}

/** A clip's name without its extension */
export function clipStem({ at, segment, custom }: NameRequest, program: FilenameTokens = DEMO_PROGRAM): string {
  const stem = `Replay ${expandDatePatterns('%CCYY-%MM-%DD %hh-%mm-%ss', at)}${segment ? TRIMMED_SUFFIX : ''}`;
  // Save Replay Buffer is never renamed (ReplayBufferManager::dispatchCompletion)
  if (!segment || !custom) return stem;
  const format = expandDatePatterns(escapeTokens(custom.format), at);
  const fallback = expandDatePatterns(escapeTokens(custom.titleFallback), at);
  const title = program.title || expandFilenameFormat(fallback, program, MAX_NAME_BYTES);
  return expandFilenameFormat(format, { ...program, title }, MAX_NAME_BYTES) || stem;
}

/** Hands out file names, numbering the ones already taken in this session */
export function createNamer() {
  const taken = new Set<string>();
  return (request: NameRequest): string => {
    const stem = clipStem(request);
    let name = stem + EXTENSION;
    for (let number = 2; taken.has(name); number++) name = `${stem}_${number}${EXTENSION}`;
    taken.add(name);
    return name;
  };
}

export const usesTitle = (format: string) => format.includes('%TITLE') || format.includes('%WINDOW_TITLE');

function findWrongCase(format: string): string | null {
  const upper = format.toUpperCase();
  for (let at = 0; at < format.length; at++) {
    if (format.startsWith('%%', at)) {
      at++; // an escaped percent sign
      continue;
    }
    const match = tokenAt(upper, at);
    if (match && !tokenAt(format, at)) return match[0];
  }
  return null;
}

/**
 * The first token written in the wrong case, as it should be written. The plugin also points out
 * tokens with nothing to show, but the demo's program fills them all.
 */
export const wrongCaseToken = (format: string, titleFallback: string) =>
  findWrongCase(format) ?? (usesTitle(format) ? findWrongCase(titleFallback) : null);
