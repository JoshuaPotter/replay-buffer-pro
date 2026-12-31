/** The properties window: a draft of the settings, applied on Apply or OK. */
import { DEFAULT_FILENAME_TEMPLATE, DEFAULT_TITLE_FALLBACK, messages, saveButtonSlots } from '../../data/demo';
import { clipStem, usesTitle, wrongCaseToken } from './filename';
import { comboFromKey, comboFromMouse, formatCombo, isReservedKey, sameCombo, type Combo } from './hotkeys';
import { clampDuration, clampInt, formatDurationLabel, FULL_BUFFER, type Settings } from './state';

const MARGIN = 16;
const PEEK = 200; // how much of the dock stays in view beside the window
const CHECK_MS = 700;

const clamp = (value: number, min: number, max: number) => Math.max(min, Math.min(max, value));

interface Options {
  dialog: HTMLDialogElement;
  /** What the window opens beside */
  dock: HTMLElement;
  opener: HTMLElement;
  current: () => Settings;
  apply: (settings: Settings) => void;
}

export function createPropertiesWindow({ dialog, dock, opener, current, apply }: Options) {
  const one = <T extends HTMLElement = HTMLInputElement>(selector: string) => dialog.querySelector<T>(selector)!;
  const all = <T extends HTMLElement = HTMLInputElement>(selector: string) => [...dialog.querySelectorAll<T>(selector)];

  const count = one('[data-count]');
  const rows = all<HTMLElement>('[data-slot-row]');
  const durations = all('[data-duration]');
  const labels = all('[data-label]');
  const hotkeyFields = all('[data-hotkey]');
  const countNote = one<HTMLElement>('[data-count-note]');
  const throughObs = one('[data-through-obs]');
  const memory = one('[data-memory]');
  const memoryStatus = one<HTMLElement>('[data-memory-status]');
  const memoryDetails = one<HTMLElement>('[data-memory-details]');
  const custom = one('[data-custom]');
  const template = one('[data-template]');
  const fallback = one('[data-fallback]');
  const templateReset = one<HTMLButtonElement>('[data-template-reset]');
  const fallbackReset = one<HTMLButtonElement>('[data-fallback-reset]');
  const fallbackNote = one<HTMLElement>('[data-fallback-note]');
  const preview = one<HTMLElement>('[data-preview]');
  const editor = one<HTMLElement>('[data-editor]');
  const templateNote = one<HTMLElement>('[data-template-note]');
  const source = one<HTMLSelectElement>('[data-source]');
  const sourceSetup = one<HTMLElement>('[data-source-setup]');
  const sourceDetails = one<HTMLElement>('[data-source-details]');
  const okButton = one<HTMLButtonElement>('[data-ok]');
  const applyButton = one<HTMLButtonElement>('[data-apply]');
  const tabs = all<HTMLButtonElement>('[role="tab"]');
  const pages = all<HTMLElement>('[role="tabpanel"]');
  const startupCheck = one('[data-startup-check]');
  const checkButton = one<HTMLButtonElement>('[data-check]');
  const checkNote = one<HTMLElement>('[data-check-note]');
  const hero = dialog.closest<HTMLElement>('.hero') ?? document.body;

  let draftHotkeys: (Combo | null)[] = [];
  let checkTimer = 0;

  const rowCount = () => clampInt(count.value, 1, saveButtonSlots.length, current().buttons.length);
  const showRows = () => {
    rows.forEach((row, i) => (row.hidden = i >= rowCount()));
    showNote(countNote, rowCount() < current().buttons.length ? messages.removedButtons : messages.buttonCount);
  };
  const updatePlaceholder = (i: number) => {
    labels[i].placeholder = formatDurationLabel(clampDuration(durations[i].value, saveButtonSlots[i].seconds));
  };
  const showHotkey = (i: number) => (hotkeyFields[i].value = formatCombo(draftHotkeys[i]));

  /** What the window holds, as Apply would store it */
  function draft(): Settings {
    const visible = rowCount();
    return {
      buttons: saveButtonSlots.slice(0, visible).map((slot, i) => ({
        seconds: clampDuration(durations[i].value, slot.seconds),
        label: labels[i].value.trim(),
      })),
      // An edit on a hidden row stays pending until its row is shown and applied
      hotkeys: current().hotkeys.map((hotkey, i) => (i < visible || i === FULL_BUFFER ? draftHotkeys[i] : hotkey)),
      inMemoryClips: memory.checked,
      customFilenames: custom.checked,
      filenameTemplate: template.value.trim() ? template.value : DEFAULT_FILENAME_TEMPLATE,
      titleFallback: fallback.value.trim() ? fallback.value : DEFAULT_TITLE_FALLBACK,
      clipSource: source.value,
      checkUpdatesAtStartup: startupCheck.checked,
    };
  }

  function hasChanges({ buttons, hotkeys, ...rest }: Settings): boolean {
    const stored = current();
    const same = <T>(a: T | null, b: T | null, equal: (a: T, b: T) => boolean) => (a && b ? equal(a, b) : a === b);
    return buttons.length !== stored.buttons.length
      || buttons.some((b, i) => b.seconds !== stored.buttons[i].seconds || b.label !== stored.buttons[i].label)
      || hotkeys.some((hotkey, i) => !same(hotkey, stored.hotkeys[i], sameCombo))
      || Object.entries(rest).some(([key, value]) => value !== stored[key as keyof typeof rest]);
  }

  /** Sets the line under a setting, which says what it does or its current state */
  function showNote(note: HTMLElement, text: string, tone = '') {
    if (note.textContent !== text) note.textContent = text;
    note.classList.toggle('is-good', tone === 'good');
    note.classList.toggle('is-warning', tone === 'warning');
  }

  /** Brings what each page shows, and Apply, in line with its fields */
  function refresh() {
    const next = draft();
    const { inMemoryClips, customFilenames, filenameTemplate: format, titleFallback, clipSource } = next;
    showNote(memoryStatus, inMemoryClips ? messages.memorySupported : '', 'good');
    memoryDetails.hidden = !inMemoryClips;

    preview.textContent = clipStem({
      at: new Date(),
      segment: true,
      custom: customFilenames ? { format, titleFallback } : null,
    });
    editor.hidden = !customFilenames;
    const wrongCase = wrongCaseToken(format, titleFallback);
    if (wrongCase) showNote(templateNote, messages.wrongCase(wrongCase), 'warning');
    else showNote(templateNote, messages.filenameFormat);
    templateReset.disabled = format === DEFAULT_FILENAME_TEMPLATE;
    const titled = usesTitle(format);
    fallback.disabled = !titled;
    fallbackReset.disabled = !titled || titleFallback === DEFAULT_TITLE_FALLBACK;
    fallbackNote.textContent = titled ? messages.defaultTitle : messages.defaultTitleUnused;

    sourceSetup.hidden = !!clipSource;
    sourceDetails.hidden = !clipSource;

    applyButton.disabled = !hasChanges(next);
  }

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
    (settings.inMemoryClips ? memory : throughObs).checked = true;
    custom.checked = settings.customFilenames;
    template.value = settings.filenameTemplate;
    fallback.value = settings.titleFallback;
    // Tokens go in at the cursor, which starts at the beginning
    for (const input of [template, fallback]) input.setSelectionRange(0, 0);
    source.value = settings.clipSource;
    startupCheck.checked = settings.checkUpdatesAtStartup;
    showRows();
    refresh();
    clearTimeout(checkTimer);
    checkButton.removeAttribute('aria-disabled');
    checkButton.textContent = messages.check;
    showNote(checkNote, messages.checkNote);
    selectTab(0);
    pages.forEach((page) => (page.scrollTop = 0));
  }

  function commit() {
    const next = draft();
    count.value = String(next.buttons.length);
    next.buttons.forEach(({ seconds, label }, i) => {
      durations[i].value = String(seconds);
      labels[i].value = label;
      updatePlaceholder(i);
    });
    template.value = next.filenameTemplate;
    fallback.value = next.titleFallback;
    apply(next);
    showRows();
    // Apply is about to be greyed out, so move the focus on
    if (document.activeElement === applyButton) okButton.focus();
    refresh();
  }

  function ok() {
    commit();
    dialog.close();
  }

  /** Over the dock, but clear of its right side, inside the hero and, where it fits, the viewport */
  function place() {
    const area = heroArea();
    const width = Math.min(820, area.width - 2 * MARGIN);
    const height = Math.min(600, area.height - 48, innerHeight - 2 * MARGIN);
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

  count.addEventListener('input', showRows);
  count.addEventListener('change', () => (count.value = String(rowCount())));
  durations.forEach((input, i) => {
    input.addEventListener('input', () => updatePlaceholder(i));
    input.addEventListener('change', () => (input.value = String(clampDuration(input.value, saveButtonSlots[i].seconds))));
  });
  for (const type of ['input', 'change']) dialog.querySelector('.content')!.addEventListener(type, refresh);

  for (const [button, input, value] of [
    [templateReset, template, DEFAULT_FILENAME_TEMPLATE],
    [fallbackReset, fallback, DEFAULT_TITLE_FALLBACK],
  ] as const) {
    button.addEventListener('click', () => {
      input.value = value;
      input.focus();
      refresh();
    });
  }
  all<HTMLButtonElement>('[data-token]').forEach((button) =>
    button.addEventListener('click', () => {
      template.setRangeText(button.dataset.token!, template.selectionStart!, template.selectionEnd!, 'end');
      template.focus();
      refresh();
    }),
  );

  hotkeyFields.forEach((field, i) => {
    const record = (combo: Combo | null) => {
      if (!combo) return;
      draftHotkeys[i] = combo;
      showHotkey(i);
      refresh();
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
      refresh();
    }),
  );

  // The demo makes no request: it only shows what the button does
  checkButton.addEventListener('click', () => {
    if (checkButton.hasAttribute('aria-disabled')) return;
    checkButton.setAttribute('aria-disabled', 'true');
    checkButton.textContent = messages.checking;
    showNote(checkNote, messages.checkNote);
    checkTimer = window.setTimeout(() => {
      checkButton.removeAttribute('aria-disabled');
      checkButton.textContent = messages.check;
      showNote(checkNote, messages.upToDate, 'good');
    }, CHECK_MS);
  });

  dialog.addEventListener('keydown', (e) => {
    const target = e.target as HTMLElement;
    if (e.key !== 'Enter' || e.defaultPrevented || !target.matches('input')) return;
    e.preventDefault();
    if (!target.matches('[data-hotkey]')) ok();
  });
  okButton.addEventListener('click', ok);
  applyButton.addEventListener('click', commit);
  all<HTMLButtonElement>('[data-dismiss]').forEach((b) => b.addEventListener('click', () => dialog.close()));

  addEventListener('resize', () => {
    if (dialog.open) place();
  });
  // The page can't be used while the window is open, so a click outside closes it
  dialog.addEventListener('mousedown', (e) => {
    if (e.target === dialog) dialog.close();
  });

  dialog.addEventListener('close', () => opener.focus({ preventScroll: true }));

  return {
    open() {
      load();
      place(); // first, because opening scrolls to wherever it is
      dialog.showModal();
      tabs[0].focus({ preventScroll: true });
    },
  };
}
