/**
 * The homepage's simulation of the plugin (components/PluginDemo.astro): the dock, a stand-in
 * replay buffer, the clips it saves and the properties window. Everything is kept in memory.
 */
import { messages, START_BUFFER_LENGTH, START_HELD_SECONDS } from '../data/demo';
import { clamp, makeDraggable } from './demo/drag';
import { createEmitter } from './demo/events';
import { createNamer } from './demo/filename';
import { listenHotkeys, sameCombo } from './demo/hotkeys';
import { createPropertiesWindow } from './demo/properties';
import {
  clampDuration,
  defaultSettings,
  formatClock,
  formatDurationLabel,
  formatDurationValue,
  FULL_BUFFER,
  ReplayBuffer,
  type Settings,
} from './demo/state';

const WRITE_MS = 450;
const MEMORY_WRITE_MS = 120;
const FLOAT_MS = 240;
const MAX_CLIPS = 2; // rows .clip-list has room for
const LIT_MS = 1800; // how long the saved slice of the buffer and the light on the new clip last
const CLIP_STAYS_MS = 10_000;
const CLIP_FADE_MS = 600; // .clip-chip.is-leaving's transition in PluginDemo.astro

function initDemo(root: HTMLElement) {
  const find = <T extends HTMLElement = HTMLElement>(selector: string) => root.querySelector<T>(selector)!;

  const stage = find('[data-demo]');
  const dock = find('.plugin-ui-demo');
  const titleBar = find('.plugin-header');
  const lengthInput = find<HTMLInputElement>('#buffer-length-input');
  const lengthSteps = [...dock.querySelectorAll<HTMLButtonElement>('[data-step]')];
  const clipButtons = [...dock.querySelectorAll<HTMLButtonElement>('.clip-btn')];
  const fullButton = find<HTMLButtonElement>('.save-buffer-btn');
  const gear = find<HTMLButtonElement>('#properties-btn');
  const floatButton = find<HTMLButtonElement>('[data-float]');
  const strip = find('#demo-buffer');
  const stateText = find('[data-buffer-state]');
  const timeText = find('[data-buffer-time]');
  const toggleButton = find<HTMLButtonElement>('[data-buffer-toggle]');
  const fill = find('[data-buffer-fill]');
  const lit = find('[data-buffer-lit]');
  const track = find('[data-buffer-track]');
  const list = find('#demo-clips');
  const status = find('[role="status"]');
  const messageBox = find<HTMLDialogElement>('#demo-message');

  const emitter = createEmitter(stage);
  const buffer = new ReplayBuffer(START_BUFFER_LENGTH, START_HELD_SECONDS, performance.now());
  const nameClip = createNamer();
  const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
  const narrow = matchMedia('(max-width: 47.99rem)');
  const coarse = matchMedia('(pointer: coarse)');
  let settings: Settings = defaultSettings();

  function announce(text: string) {
    // Emptied first, so the same message is read again
    status.textContent = '';
    requestAnimationFrame(() => (status.textContent = text));
  }

  // Message box

  let messageReturn: Element | null = null;
  function showMessage(title: string, text: string) {
    if (messageBox.open) return;
    messageReturn = document.activeElement;
    messageBox.querySelector('[data-message-title]')!.textContent = title;
    messageBox.querySelector('[data-message-text]')!.textContent = text;
    messageBox.showModal();
  }
  messageBox.querySelectorAll('button').forEach((b) => b.addEventListener('click', () => messageBox.close()));
  messageBox.addEventListener('close', () => {
    if (messageReturn instanceof HTMLElement) messageReturn.focus({ preventScroll: true });
  });

  // Buffer strip

  function renderBuffer() {
    const held = buffer.held(performance.now());
    timeText.textContent = `${formatClock(held)} / ${formatClock(buffer.length)}`;
    fill.style.transform = `scaleX(${held / buffer.length})`;
  }

  function renderLock() {
    const locked = buffer.running;
    lengthInput.readOnly = locked;
    for (const control of [lengthInput, ...lengthSteps]) {
      if (locked) control.setAttribute('aria-disabled', 'true');
      else control.removeAttribute('aria-disabled');
    }
    strip.classList.toggle('is-running', locked);
    stateText.textContent = locked ? 'running' : 'stopped';
    toggleButton.textContent = locked ? 'Stop buffer' : 'Start buffer';
  }

  let stripVisible = false;
  let ticker = 0;
  function syncTicker() {
    clearInterval(ticker);
    if (!stripVisible || document.hidden) return;
    renderBuffer();
    ticker = window.setInterval(renderBuffer, 1000);
  }
  new IntersectionObserver(([entry]) => {
    stripVisible = entry.isIntersecting;
    syncTicker();
  }).observe(strip);
  document.addEventListener('visibilitychange', syncTicker);

  toggleButton.addEventListener('click', () => {
    if (buffer.running) buffer.stop();
    else {
      commitLength();
      buffer.start(performance.now());
    }
    renderLock();
    renderBuffer();
  });

  // Buffer length

  function updateButtonStates() {
    clipButtons.forEach((button, i) => (button.disabled = (settings.buttons[i]?.seconds ?? 0) > buffer.length));
  }

  function setLength(seconds: number) {
    buffer.length = seconds;
    updateButtonStates();
    renderBuffer();
    emitter.layout();
  }

  function commitLength() {
    setLength(clampDuration(lengthInput.value, buffer.length));
    lengthInput.value = String(buffer.length);
  }

  const warnLocked = () => showMessage(messages.warning, messages.bufferActive);
  lengthInput.addEventListener('click', () => {
    if (buffer.running) warnLocked();
  });
  lengthInput.addEventListener('keydown', (e) => {
    const edits = e.key.length === 1 || ['Backspace', 'Delete', 'ArrowUp', 'ArrowDown'].includes(e.key);
    if (buffer.running && edits && !e.ctrlKey && !e.metaKey && !e.altKey) {
      e.preventDefault();
      warnLocked();
    } else if (e.key === 'Enter') commitLength();
  });
  lengthInput.addEventListener('input', () => {
    const value = Number.parseInt(lengthInput.value, 10);
    if (value >= 1) setLength(clampDuration(lengthInput.value, buffer.length));
  });
  lengthInput.addEventListener('blur', commitLength);
  // The spin box component leaves a read-only field alone
  lengthSteps.forEach((step) =>
    step.addEventListener('click', () => {
      if (buffer.running) warnLocked();
    }),
  );

  // Saving

  let litTimer = 0;

  /** `source` is the media source the clip was loaded into, if any */
  function chip(main: string, side: string, source: string) {
    const item = document.createElement('li');
    item.className = 'clip-chip';
    const name = document.createElement('span');
    name.className = 'clip-name';
    name.textContent = main;
    name.title = main;
    const aside = document.createElement('span');
    aside.className = 'clip-length';
    aside.textContent = side;
    item.append(name);
    if (source) {
      const loaded = document.createElement('span');
      loaded.className = 'clip-source';
      loaded.textContent = `In ${source}`;
      item.append(loaded);
    }
    item.append(aside);
    return item;
  }

  /** Adds a clip's row, which grows out of the lit part of the track, then leaves after a while */
  function addClip(item: HTMLElement) {
    const left = Math.max(0, track.getBoundingClientRect().left - list.getBoundingClientRect().left + lit.offsetLeft);
    item.style.setProperty('--from-left', `${left}px`);
    item.style.setProperty('--from-right', `${Math.max(0, list.offsetWidth - left - lit.offsetWidth)}px`);
    list.querySelectorAll('.is-new').forEach((old) => old.classList.remove('is-new'));
    item.classList.add('is-new');
    list.prepend(item);
    trimList();

    const leave = () => {
      // Not while someone is reading it
      if (item.matches(':hover')) return void window.setTimeout(leave, 1000);
      item.classList.add('is-leaving');
      emitter.emit('demo:layout', null);
      window.setTimeout(() => {
        item.remove();
        emitter.emit('demo:layout', null);
      }, CLIP_FADE_MS);
    };
    window.setTimeout(leave, CLIP_STAYS_MS);
  }

  function trimList() {
    const clips = [...list.querySelectorAll('.clip-chip')];
    clips.slice(MAX_CLIPS).forEach((old) => old.remove());
  }

  function lightTrack(held: number, seconds: number) {
    const end = held / buffer.length;
    lit.style.right = `${(1 - end) * 100}%`;
    lit.style.width = `${Math.min(seconds / buffer.length, end) * 100}%`;
    lit.classList.remove('is-on');
    void lit.offsetWidth; // so a second save sweeps again
    lit.classList.add('is-on');
    clearTimeout(litTimer);
    litTimer = window.setTimeout(() => lit.classList.remove('is-on'), LIT_MS);
  }

  /** `slot` is a save button's index, or FULL_BUFFER */
  function save(slot: number) {
    const full = slot === FULL_BUFFER;
    const key = full ? fullButton : clipButtons[slot];
    emitter.emit('demo:press', { key });

    const refuse = (title: string, text: string) => {
      emitter.emit('demo:refused', { key });
      showMessage(title, text);
    };
    // The plugin calls this an error for Save Replay Buffer and a warning for a save button
    if (!buffer.running) return refuse(full ? messages.error : messages.warning, messages.bufferNotActive);
    const requested = full ? buffer.length : settings.buttons[slot].seconds;
    if (requested > buffer.length) {
      return refuse(messages.warning, messages.cannotSaveSegment(requested, buffer.length));
    }

    const held = buffer.held(performance.now());
    // A real clip starts on the keyframe before the point asked for, so it can run a little long. The
    // demo leaves that out. A buffer that just started still saves what little it has.
    const seconds = Math.max(1, Math.floor(full ? held : Math.min(requested, held)));
    const delay = reducedMotion.matches ? 0 : !full && settings.inMemoryClips ? MEMORY_WRITE_MS : WRITE_MS;
    const request = {
      at: new Date(),
      segment: !full,
      custom: settings.customFilenames
        ? { format: settings.filenameTemplate, titleFallback: settings.titleFallback }
        : null,
    };
    emitter.emit('demo:save', { key, seconds: full ? seconds : requested, held, delay });

    window.setTimeout(() => {
      // Each clip replaces the last one in the source. The full buffer never loads into it.
      const source = full ? '' : settings.clipSource;
      if (source) list.querySelectorAll('.clip-source').forEach((old) => old.remove());
      const item = chip(nameClip(request), formatClock(seconds), source);
      lightTrack(held, seconds);
      addClip(item);
      emitter.emit('demo:saved', { chip: item, seconds });
      announce(full ? messages.replaySaved : messages.trimSuccess(formatDurationValue(requested)));
    }, delay);
  }

  clipButtons.forEach((button, i) => button.addEventListener('click', () => save(i)));
  fullButton.addEventListener('click', () => save(FULL_BUFFER));

  listenHotkeys(root.closest('.hero') ?? stage, (combo) => {
    const slots = settings.hotkeys.flatMap((bound, slot) =>
      bound && sameCombo(bound, combo) && (slot === FULL_BUFFER || slot < settings.buttons.length) ? [slot] : [],
    );
    for (const slot of slots) {
      const key = slot === FULL_BUFFER ? fullButton : clipButtons[slot];
      key.classList.add('is-pressed');
      window.setTimeout(() => key.classList.remove('is-pressed'), 150);
      save(slot);
    }
    return slots.length > 0;
  });

  // Properties

  function renderButtons() {
    clipButtons.forEach((button, i) => {
      const config = settings.buttons[i];
      button.hidden = !config;
      if (!config) return;
      button.textContent = config.label || formatDurationLabel(config.seconds);
      button.title = config.label ? formatDurationLabel(config.seconds) : '';
    });
    updateButtonStates();
    emitter.layout();
  }

  const properties = createPropertiesWindow({
    dialog: find<HTMLDialogElement>('#demo-properties'),
    dock,
    opener: gear,
    emitter,
    current: () => settings,
    running: () => buffer.running,
    apply: (next) => {
      settings = next;
      renderButtons();
    },
  });
  gear.addEventListener('click', () => {
    emitter.emit('demo:press', { key: gear });
    properties.open();
  });
  // On a phone the button is only for show: the window has no room there.
  const syncGear = () => {
    gear.inert = narrow.matches;
    if (narrow.matches) find<HTMLDialogElement>('#demo-properties').close();
  };
  narrow.addEventListener('change', syncGear);
  syncGear();

  // Floating, closing and reopening the dock

  let floating = false;
  let offset = { x: 0, y: 0 };
  let settle = 0;

  function moveDock(x: number, y: number) {
    offset = { x, y };
    dock.style.transform = x || y ? `translate(${x}px, ${y}px)` : '';
    emitter.layout();
  }

  function bounds() {
    const area = (root.closest('.hero') ?? document.body).getBoundingClientRect();
    const rect = dock.getBoundingClientRect();
    return {
      minX: area.left + 8 - (rect.left - offset.x),
      maxX: area.right - 8 - (rect.right - offset.x),
      minY: area.top + 8 - (rect.top - offset.y),
      maxY: area.bottom - 8 - (rect.bottom - offset.y),
    };
  }

  function setFloating(next: boolean) {
    floating = next;
    floatButton.setAttribute('aria-pressed', String(next));
    floatButton.setAttribute('aria-label', next ? 'Re-dock' : 'Float dock');
    floatButton.title = next ? 'Re-dock' : 'Float dock';
    dock.classList.toggle('is-floating', next);
    dock.classList.toggle('is-settling', !next); // still above the page on its way back
    const limit = bounds();
    // Lifted a little, so floating is visible before the first drag
    moveDock(next ? clamp(-16, limit.minX, limit.maxX) : 0, next ? clamp(-16, limit.minY, limit.maxY) : 0);
    clearTimeout(settle);
    settle = window.setTimeout(() => {
      dock.classList.remove('is-settling');
      emitter.layout();
    }, reducedMotion.matches ? 0 : FLOAT_MS + 20);
  }
  floatButton.addEventListener('click', () => setFloating(!floating));

  makeDraggable(
    titleBar,
    () => {
      if (!floating) return null;
      dock.classList.add('is-dragging');
      return { ...offset, ...bounds() };
    },
    moveDock,
    () => dock.classList.remove('is-dragging'),
  );

  const redockWhereFloatIsHidden = () => {
    if (floating && (narrow.matches || coarse.matches)) setFloating(false);
  };
  narrow.addEventListener('change', redockWhereFloatIsHidden);
  coarse.addEventListener('change', redockWhereFloatIsHidden);
  addEventListener('resize', () => {
    if (!floating) return emitter.layout();
    const limit = bounds();
    moveDock(clamp(offset.x, limit.minX, limit.maxX), clamp(offset.y, limit.minY, limit.maxY));
  });

  renderLock();
  renderButtons();
  renderBuffer();
}

export function initPluginDemo() {
  document.querySelectorAll<HTMLElement>('[data-demo-root]').forEach(initDemo);
}
