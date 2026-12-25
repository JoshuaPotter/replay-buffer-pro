/** The properties window: a draft of the settings, applied on Apply or OK. */
import { DEFAULT_FILENAME_TEMPLATE, DEFAULT_TITLE_FALLBACK, saveButtonSlots } from '../../data/demo';
import { clamp, makeDraggable } from './drag';
import type { DemoEmitter } from './events';
import { comboFromKey, comboFromMouse, formatCombo, isReservedKey, type Combo } from './hotkeys';
import { clampDuration, clampInt, formatDurationLabel, FULL_BUFFER, type Settings } from './state';

const SHEET = '(max-width: 47.99rem)';
const MARGIN = 16;
const PEEK = 200; // how much of the dock stays in view beside the window
const CHECK_MS = 700;

interface Options {
  dialog: HTMLDialogElement;
  /** What the window opens beside */
  dock: HTMLElement;
  opener: HTMLElement;
  emitter: DemoEmitter;
  current: () => Settings;
  apply: (settings: Settings) => void;
}

export function createPropertiesWindow({ dialog, dock, opener, emitter, current, apply }: Options) {
  const one = <T extends HTMLElement = HTMLInputElement>(selector: string) => dialog.querySelector<T>(selector)!;
  const all = <T extends HTMLElement = HTMLInputElement>(selector: string) => [...dialog.querySelectorAll<T>(selector)];

  const count = one('[data-count]');
  const rows = all<HTMLElement>('[data-slot-row]');
  const durations = all('[data-duration]');
  const labels = all('[data-label]');
  const hotkeyFields = all('[data-hotkey]');
  const memory = one('[data-memory]');
  const custom = one('[data-custom]');
  const template = one('[data-template]');
  const fallback = one('[data-fallback]');
  const tabList = one<HTMLElement>('[role="tablist"]');
  const tabs = all<HTMLButtonElement>('[role="tab"]');
  const pages = all<HTMLElement>('[role="tabpanel"]');
  const checkButton = one<HTMLButtonElement>('[data-check]');
  const updateStatus = one<HTMLElement>('[data-update-status]');
  const titleBar = one<HTMLElement>('[data-title-bar]');
  const hero = dialog.closest<HTMLElement>('.hero') ?? document.body;
  const sheet = matchMedia(SHEET);

  let draftHotkeys: (Combo | null)[] = [];
  let checkTimer = 0;

  const rowCount = () => clampInt(count.value, 1, saveButtonSlots.length, current().buttons.length);
  const showRows = () => rows.forEach((row, i) => (row.hidden = i >= rowCount()));
  const updatePlaceholder = (i: number) => {
    labels[i].placeholder = formatDurationLabel(clampDuration(durations[i].value, saveButtonSlots[i].seconds));
  };
  const showHotkey = (i: number) => (hotkeyFields[i].value = formatCombo(draftHotkeys[i]));
  const syncCustom = () => {
    template.disabled = fallback.disabled = !custom.checked;
  };

  function selectTab(index: number, focus = false) {
    tabs.forEach((tab, i) => {
      tab.setAttribute('aria-selected', String(i === index));
      tab.tabIndex = i === index ? 0 : -1;
      pages[i].hidden = i !== index;
    });
    if (focus) tabs[index].focus();
  }

  function load() {
    const settings = current();
    count.value = String(settings.buttons.length);
    saveButtonSlots.forEach((slot, i) => {
      // Removed buttons lose their duration and label, but keep their hotkey
      const button = settings.buttons[i] ?? { seconds: slot.seconds, label: '' };
      durations[i].value = String(button.seconds);
      labels[i].value = button.label;
      updatePlaceholder(i);
    });
    draftHotkeys = [...settings.hotkeys];
    draftHotkeys.forEach((_, i) => showHotkey(i));
    memory.checked = settings.inMemoryClips;
    custom.checked = settings.customFilenames;
    template.value = settings.filenameTemplate;
    fallback.value = settings.titleFallback;
    syncCustom();
    showRows();
    clearTimeout(checkTimer);
    checkButton.removeAttribute('aria-disabled');
    updateStatus.textContent = '';
    selectTab(0);
    pages.forEach((page) => (page.scrollTop = 0));
  }

  function commit() {
    const visible = rowCount();
    count.value = String(visible);
    const settings = current();
    const buttons = saveButtonSlots.slice(0, visible).map((slot, i) => {
      const button = { seconds: clampDuration(durations[i].value, slot.seconds), label: labels[i].value.trim() };
      durations[i].value = String(button.seconds);
      labels[i].value = button.label;
      updatePlaceholder(i);
      return button;
    });
    if (!template.value.trim()) template.value = DEFAULT_FILENAME_TEMPLATE;
    if (!fallback.value.trim()) fallback.value = DEFAULT_TITLE_FALLBACK;
    // An edit on a hidden row stays pending until its row is shown and applied
    const hotkeys = settings.hotkeys.map((hotkey, i) => (i < visible || i === FULL_BUFFER ? draftHotkeys[i] : hotkey));
    apply({
      buttons,
      hotkeys,
      inMemoryClips: memory.checked,
      customFilenames: custom.checked,
      filenameTemplate: template.value,
      titleFallback: fallback.value,
    });
  }

  function ok() {
    commit();
    dialog.close();
  }

  /** Over the dock, but clear of its right side, inside the hero and, where it fits, the viewport */
  function place() {
    tabList.setAttribute('aria-orientation', sheet.matches ? 'horizontal' : 'vertical');
    if (sheet.matches) {
      dialog.style.cssText = '';
      return;
    }
    const area = heroArea();
    const width = Math.min(820, area.width - 2 * MARGIN);
    const height = Math.min(560, area.height - 48, innerHeight - 2 * MARGIN);
    const anchor = dock.getBoundingClientRect();
    const left = clamp(anchor.right + scrollX - PEEK - width, area.left + MARGIN, area.left + area.width - MARGIN - width);
    let top = anchor.top + scrollY + (anchor.height - height) / 2;
    top = clamp(top, scrollY + MARGIN, scrollY + innerHeight - MARGIN - height);
    top = clamp(top, area.top + MARGIN, area.top + area.height - MARGIN - height);
    Object.assign(dialog.style, { width: `${width}px`, height: `${height}px`, left: `${left}px`, top: `${top}px` });
  }

  /** The hero in document coordinates, which an absolute modal dialog is placed in */
  function heroArea() {
    const rect = hero.getBoundingClientRect();
    return { left: rect.left + scrollX, top: rect.top + scrollY, width: rect.width, height: rect.height };
  }

  makeDraggable(
    titleBar,
    () => {
      if (sheet.matches) return null;
      const area = heroArea();
      return {
        x: dialog.offsetLeft,
        y: dialog.offsetTop,
        minX: area.left + MARGIN,
        maxX: area.left + area.width - MARGIN - dialog.offsetWidth,
        minY: area.top + MARGIN,
        maxY: area.top + area.height - MARGIN - dialog.offsetHeight,
      };
    },
    (x, y) => {
      dialog.style.left = `${x}px`;
      dialog.style.top = `${y}px`;
      emitter.layout();
    },
  );

  tabs.forEach((tab, i) => {
    tab.addEventListener('click', () => selectTab(i));
    tab.addEventListener('keydown', (e) => {
      const last = tabs.length - 1;
      const to = {
        ArrowUp: i ? i - 1 : last,
        ArrowLeft: i ? i - 1 : last,
        ArrowDown: i < last ? i + 1 : 0,
        ArrowRight: i < last ? i + 1 : 0,
        Home: 0,
        End: last,
      }[e.key];
      if (to === undefined) return;
      e.preventDefault();
      selectTab(to, true);
    });
  });

  count.addEventListener('input', () => {
    showRows();
    emitter.layout();
  });
  count.addEventListener('change', () => (count.value = String(rowCount())));
  durations.forEach((input, i) => {
    input.addEventListener('input', () => updatePlaceholder(i));
    input.addEventListener('change', () => (input.value = String(clampDuration(input.value, saveButtonSlots[i].seconds))));
  });
  custom.addEventListener('change', syncCustom);

  hotkeyFields.forEach((field, i) => {
    const record = (combo: Combo | null) => {
      if (!combo) return;
      draftHotkeys[i] = combo;
      showHotkey(i);
    };
    field.addEventListener('keydown', (e) => {
      if (isReservedKey(e)) return;
      e.preventDefault();
      record(comboFromKey(e));
    });
    field.addEventListener('mousedown', (e) => {
      const combo = comboFromMouse(e);
      if (!combo) return;
      e.preventDefault();
      field.focus();
      record(combo);
    });
    for (const type of ['mouseup', 'auxclick'] as const) {
      field.addEventListener(type, (e) => {
        if (comboFromMouse(e)) e.preventDefault();
      });
    }
  });
  all<HTMLButtonElement>('[data-clear]').forEach((button) =>
    button.addEventListener('click', () => {
      const i = Number(button.dataset.clear);
      draftHotkeys[i] = null;
      showHotkey(i);
    }),
  );

  // The demo makes no request: it only shows what the button does
  checkButton.addEventListener('click', () => {
    if (checkButton.hasAttribute('aria-disabled')) return;
    checkButton.setAttribute('aria-disabled', 'true');
    updateStatus.textContent = 'Checking…';
    checkTimer = window.setTimeout(() => {
      checkButton.removeAttribute('aria-disabled');
      updateStatus.textContent = 'You have the latest version.';
    }, CHECK_MS);
  });

  dialog.addEventListener('keydown', (e) => {
    const target = e.target as HTMLElement;
    if (e.key !== 'Enter' || e.defaultPrevented || !target.matches('input')) return;
    e.preventDefault();
    if (!target.matches('[data-hotkey]')) ok();
  });
  one<HTMLButtonElement>('[data-ok]').addEventListener('click', ok);
  one<HTMLButtonElement>('[data-apply]').addEventListener('click', commit);
  all<HTMLButtonElement>('[data-dismiss]').forEach((b) => b.addEventListener('click', () => dialog.close()));

  const reposition = () => {
    if (!dialog.open) return;
    place();
    emitter.layout();
  };
  addEventListener('resize', reposition);

  dialog.addEventListener('close', () => {
    opener.focus({ preventScroll: true });
    emitter.layout();
  });
  dialog.addEventListener('animationend', () => emitter.layout());

  return {
    open() {
      load();
      dialog.showModal();
      place();
      tabs[0].focus({ preventScroll: true });
      emitter.layout();
    },
  };
}
