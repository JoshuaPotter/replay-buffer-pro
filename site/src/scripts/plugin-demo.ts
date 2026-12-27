/**
 * The homepage's interactive dock (components/PluginDemo.astro): its buffer length, save buttons and
 * the toasts they show. demo/properties.ts drives the properties window. Nothing outlives the page.
 */
import { START_BUFFER_LENGTH } from '../data/demo';
import { createNamer } from './demo/filename';
import { listenHotkeys, sameCombo } from './demo/hotkeys';
import { createPropertiesWindow } from './demo/properties';
import { clampDuration, defaultSettings, formatDurationLabel, FULL_BUFFER, type Settings } from './demo/state';

const TOAST_MS = 4000;
const TOAST_FADE_MS = 300; // .clip-toast's transition in PluginDemo.astro
const MAX_TOASTS = 3;

export function initPluginDemo() {
  const root = document.querySelector<HTMLElement>('[data-plugin-demo]');
  if (!root) return;
  const find = <T extends HTMLElement>(selector: string) => root.querySelector<T>(selector)!;

  const dock = find('.plugin-ui-demo');
  const lengthInput = find<HTMLInputElement>('#buffer-length-input');
  const clipButtons = [...dock.querySelectorAll<HTMLButtonElement>('.clip-btn')];
  const fullButton = find<HTMLButtonElement>('.save-buffer-btn');
  const gear = find<HTMLButtonElement>('#properties-btn');
  const dialog = find<HTMLDialogElement>('#demo-properties');

  const nameClip = createNamer();
  let settings: Settings = defaultSettings();
  let bufferLength = START_BUFFER_LENGTH;

  /** Shows a dock button per save button, disabled when it is longer than the buffer */
  function renderButtons() {
    clipButtons.forEach((button, i) => {
      const config = settings.buttons[i];
      button.hidden = !config;
      if (!config) return;
      // A custom label keeps the duration as its tooltip, as in the plugin
      button.textContent = config.label || formatDurationLabel(config.seconds);
      button.title = config.label ? formatDurationLabel(config.seconds) : '';
      button.disabled = config.seconds > bufferLength;
    });
  }

  function setLength(seconds: number) {
    bufferLength = seconds;
    renderButtons();
  }

  function commitLength() {
    setLength(clampDuration(lengthInput.value, bufferLength));
    lengthInput.value = String(bufferLength);
  }

  // Not clamped in the field until editing is done
  lengthInput.addEventListener('input', () => setLength(clampDuration(lengthInput.value, bufferLength)));
  lengthInput.addEventListener('blur', commitLength);
  for (const [id, delta] of [['#buffer-step-up', 1], ['#buffer-step-down', -1]] as const) {
    find(id).addEventListener('click', () => {
      lengthInput.value = String(bufferLength + delta);
      commitLength();
    });
  }

  const toasts = document.createElement('div');
  toasts.className = 'toast-container';
  toasts.setAttribute('role', 'status');
  document.body.append(toasts);

  function showToast(title: string, fileName: string) {
    const toast = document.createElement('div');
    toast.className = 'clip-toast';
    const heading = document.createElement('strong');
    heading.className = 'toast-title';
    heading.textContent = title;
    const file = document.createElement('div');
    file.className = 'toast-subtitle';
    file.textContent = fileName;
    toast.append(heading, file);
    toasts.append(toast);
    while (toasts.children.length > MAX_TOASTS) toasts.firstElementChild!.remove();

    window.setTimeout(() => {
      toast.classList.add('fade-out');
      window.setTimeout(() => toast.remove(), TOAST_FADE_MS);
    }, TOAST_MS);
  }

  /** `slot` is a save button's index, or FULL_BUFFER */
  function save(slot: number) {
    const full = slot === FULL_BUFFER;
    const { customFilenames, filenameTemplate: format, titleFallback } = settings;
    const name = nameClip({ at: new Date(), segment: !full, custom: customFilenames ? { format, titleFallback } : null });
    showToast(full ? 'Replay buffer saved' : 'Clip saved', name);
  }

  clipButtons.forEach((button, i) => button.addEventListener('click', () => save(i)));
  fullButton.addEventListener('click', () => save(FULL_BUFFER));

  listenHotkeys(dock, (combo) => {
    const slots = settings.hotkeys.flatMap((bound, slot) =>
      bound && sameCombo(bound, combo) && (slot === FULL_BUFFER || slot < settings.buttons.length) ? [slot] : [],
    );
    slots.filter((slot) => slot === FULL_BUFFER || !clipButtons[slot].disabled).forEach(save);
    return slots.length > 0;
  });

  const properties = createPropertiesWindow({
    dialog,
    dock,
    opener: gear,
    current: () => settings,
    apply: (next) => {
      settings = next;
      renderButtons();
    },
  });
  gear.addEventListener('click', () => properties.open());

  // On a phone the gear is only for show: the window has no room there
  const narrow = matchMedia('(max-width: 47.99rem)');
  const syncGear = () => {
    gear.inert = narrow.matches;
    if (narrow.matches) dialog.close();
  };
  narrow.addEventListener('change', syncGear);
  syncGear();

  renderButtons();
}
