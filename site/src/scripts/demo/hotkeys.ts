/** Key combinations: reading them from events, showing them, and firing the bound ones. */
import { detectOS } from '../os';

export interface Combo {
  /** KeyboardEvent.code, or "Mouse3" and up */
  code: string;
  name: string;
  ctrl: boolean;
  alt: boolean;
  shift: boolean;
  meta: boolean;
}

const BARE_MODIFIERS = new Set(['Shift', 'Control', 'Alt', 'Meta', 'AltGraph', 'OS', 'Dead', 'Process', 'Unidentified']);

const modifiers = (e: KeyboardEvent | MouseEvent) => ({
  ctrl: e.ctrlKey,
  alt: e.altKey,
  shift: e.shiftKey,
  meta: e.metaKey,
});

function keyName(e: KeyboardEvent): string {
  if (/^[a-z]$/i.test(e.key)) return e.key.toUpperCase();
  const match = /^(Key|Digit|Numpad|Arrow)(.+)$/.exec(e.code);
  if (match) return match[1] === 'Numpad' ? `Num ${match[2]}` : match[2];
  if (e.key === ' ') return 'Space';
  return e.key.length === 1 ? e.key.toUpperCase() : e.key;
}

export function comboFromKey(e: KeyboardEvent): Combo | null {
  if (e.repeat || BARE_MODIFIERS.has(e.key)) return null;
  return { code: e.code || e.key, name: keyName(e), ...modifiers(e) };
}

/** Middle and side buttons; left and right stay ordinary clicks */
export function comboFromMouse(e: MouseEvent): Combo | null {
  if (e.button === 0 || e.button === 2) return null;
  const number = e.button === 1 ? 3 : e.button + 1;
  return { code: `Mouse${number}`, name: `Mouse ${number}`, ...modifiers(e) };
}

/** Keys a hotkey field must leave alone, so the keyboard can still move, close and confirm */
export function isReservedKey(e: KeyboardEvent): boolean {
  if (e.key === 'Tab') return !e.ctrlKey && !e.altKey && !e.metaKey;
  if (e.key === 'Escape') return true;
  return e.key === 'Enter' && !e.ctrlKey && !e.altKey && !e.metaKey && !e.shiftKey;
}

export function formatCombo(combo: Combo | null): string {
  if (!combo) return '';
  const os = detectOS();
  const parts = [
    combo.ctrl && 'Ctrl',
    combo.alt && (os === 'macos' ? 'Option' : 'Alt'),
    combo.shift && 'Shift',
    combo.meta && (os === 'macos' ? 'Cmd' : os === 'linux' ? 'Super' : 'Win'),
    combo.name,
  ];
  return parts.filter(Boolean).join(' + ');
}

export const sameCombo = (a: Combo, b: Combo) =>
  a.code === b.code && a.ctrl === b.ctrl && a.alt === b.alt && a.shift === b.shift && a.meta === b.meta;

const TEXT_FIELDS = 'input:not([type="checkbox"]), textarea, select, [contenteditable]:not([contenteditable="false"])';

/**
 * Calls `fire` for presses anywhere on the page while `onScreen` is, unless a text field has
 * focus or a dialog is open. The press is swallowed only when `fire` found a binding.
 */
export function listenHotkeys(onScreen: Element, fire: (combo: Combo) => boolean): void {
  let visible = false;
  new IntersectionObserver(([entry]) => (visible = entry.isIntersecting)).observe(onScreen);

  const ready = () =>
    visible && !document.querySelector('dialog[open]') && !document.activeElement?.matches(TEXT_FIELDS);

  addEventListener('keydown', (e) => {
    if (!ready()) return;
    const combo = comboFromKey(e);
    if (combo && fire(combo)) e.preventDefault();
  });

  const swallowed = new Set<number>();
  addEventListener('mousedown', (e) => {
    const combo = ready() ? comboFromMouse(e) : null;
    if (combo && fire(combo)) {
      e.preventDefault();
      swallowed.add(e.button);
    }
  });
  // Side buttons navigate on release, and a middle click opens links
  for (const type of ['mouseup', 'auxclick'] as const) {
    addEventListener(type, (e) => {
      if (!swallowed.has(e.button)) return;
      e.preventDefault();
      if (type === 'auxclick') swallowed.delete(e.button);
    });
  }
}
