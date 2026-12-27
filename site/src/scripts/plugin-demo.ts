/**
 * The homepage's simulation of the plugin (components/PluginDemo.astro): the dock, the clips it
 * saves and the properties window. Its replay buffer is always running and full, and unlike in OBS
 * its length can change meanwhile. Everything is kept in memory.
 */
import { messages, START_BUFFER_LENGTH } from '../data/demo';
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
  type Settings,
} from './demo/state';

const WRITE_MS = 450;
const MEMORY_WRITE_MS = 120;
const MAX_CLIPS = 2; // rows .clip-list has room for
const CLIP_STAYS_MS = 10_000;
const CLIP_FADE_MS = 600; // .clip-chip.is-leaving's transition in PluginDemo.astro

function initDemo(root: HTMLElement) {
  const find = <T extends HTMLElement = HTMLElement>(selector: string) => root.querySelector<T>(selector)!;

  const stage = find('[data-demo]');
  const dock = find('.plugin-ui-demo');
  const lengthInput = find<HTMLInputElement>('#buffer-length-input');
  const clipButtons = [...dock.querySelectorAll<HTMLButtonElement>('.clip-btn')];
  const fullButton = find<HTMLButtonElement>('.save-buffer-btn');
  const gear = find<HTMLButtonElement>('#properties-btn');
  const list = find('#demo-clips');
  const status = find('[role="status"]');
  const messageBox = find<HTMLDialogElement>('#demo-message');

  const emitter = createEmitter(stage);
  const nameClip = createNamer();
  const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
  const narrow = matchMedia('(max-width: 47.99rem)');
  let settings: Settings = defaultSettings();
  let bufferLength = START_BUFFER_LENGTH;

  function announce(text: string) {
    // Emptied first, so the same message is read again
    status.textContent = '';
    requestAnimationFrame(() => (status.textContent = text));
  }

  // Message box

  let messageReturn: Element | null = null;
  function showMessage(text: string) {
    if (messageBox.open) return;
    messageReturn = document.activeElement;
    messageBox.querySelector('[data-message-title]')!.textContent = messages.warning;
    messageBox.querySelector('[data-message-text]')!.textContent = text;
    messageBox.showModal();
  }
  messageBox.querySelectorAll('button').forEach((b) => b.addEventListener('click', () => messageBox.close()));
  messageBox.addEventListener('close', () => {
    if (messageReturn instanceof HTMLElement) messageReturn.focus({ preventScroll: true });
  });

  // Buffer length

  function updateButtonStates() {
    clipButtons.forEach((button, i) => (button.disabled = (settings.buttons[i]?.seconds ?? 0) > bufferLength));
  }

  function setLength(seconds: number) {
    bufferLength = seconds;
    updateButtonStates();
    emitter.layout();
  }

  function commitLength() {
    setLength(clampDuration(lengthInput.value, bufferLength));
    lengthInput.value = String(bufferLength);
  }

  lengthInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') commitLength();
  });
  lengthInput.addEventListener('input', () => {
    const value = Number.parseInt(lengthInput.value, 10);
    if (value >= 1) setLength(clampDuration(lengthInput.value, bufferLength));
  });
  lengthInput.addEventListener('blur', commitLength);

  // Saving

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

  /** Adds a clip's row, which leaves after a while */
  function addClip(item: HTMLElement) {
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

  /** `slot` is a save button's index, or FULL_BUFFER */
  function save(slot: number) {
    const full = slot === FULL_BUFFER;
    const key = full ? fullButton : clipButtons[slot];
    emitter.emit('demo:press', { key });

    // A real clip starts on the keyframe before the point asked for, so it can run a little long. The
    // demo leaves that out.
    const seconds = full ? bufferLength : settings.buttons[slot].seconds;
    // Only a hotkey gets here: the button of a clip that is too long is disabled
    if (seconds > bufferLength) return showMessage(messages.cannotSaveSegment(seconds, bufferLength));

    const delay = reducedMotion.matches ? 0 : !full && settings.inMemoryClips ? MEMORY_WRITE_MS : WRITE_MS;
    const request = {
      at: new Date(),
      segment: !full,
      custom: settings.customFilenames
        ? { format: settings.filenameTemplate, titleFallback: settings.titleFallback }
        : null,
    };

    window.setTimeout(() => {
      // Each clip replaces the last one in the source. The full buffer never loads into it.
      const source = full ? '' : settings.clipSource;
      if (source) list.querySelectorAll('.clip-source').forEach((old) => old.remove());
      const item = chip(nameClip(request), formatClock(seconds), source);
      addClip(item);
      emitter.emit('demo:saved', { key });
      announce(full ? messages.replaySaved : messages.trimSuccess(formatDurationValue(seconds)));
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

  addEventListener('resize', () => emitter.layout());

  renderButtons();
}

export function initPluginDemo() {
  document.querySelectorAll<HTMLElement>('[data-demo-root]').forEach(initDemo);
}
