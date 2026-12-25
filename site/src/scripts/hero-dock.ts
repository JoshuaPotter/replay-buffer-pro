import type { DemoEventMap } from './demo/events';

const KEYS = 13; // most buttons on a panel: every save button and Save Replay Buffer. Must match KEYS in hero-dock.wgsl.
const RIPPLES = 4; // and `rings` in hero-dots.wgsl
const RIPPLE_SPEED = 620; // CSS px per second
const RIPPLE_LIFE = 1.3; // seconds
const GLOW_AFTER = 0.75; // seconds until a new clip has opened into its row, clip-out in PluginDemo.astro
const MOVE_TIME = 0.35; // seconds the page may still animate after a layout event

type Box = [number, number, number, number]; // left, top, width, height in CSS px
type Point = { x: number; y: number };

const NONE: Box = [0, 0, 0, 0];
// Moves `from` toward `to`, covering most of the way in 1 / rate seconds.
const approach = (from: number, to: number, rate: number, dt: number) => {
  const next = to + (from - to) * Math.exp(-dt * rate);
  return Math.abs(next - to) < 0.002 ? to : next;
};

// The same, on a spring that swings a little past `to` before it settles.
const spring = (s: { press: number; speed: number }, to: number, dt: number) => {
  if (!Number.isFinite(dt)) [s.press, s.speed] = [to, 0];
  // In small steps, so a slow frame can't make it overshoot.
  for (let left = Math.min(dt, 0.1); left > 0; left -= 0.008) {
    const step = Math.min(left, 0.008);
    s.speed += ((to - s.press) * 700 - s.speed * 26) * step;
    s.press += s.speed * step;
  }
  if (Math.abs(to - s.press) < 0.002 && Math.abs(s.speed) < 0.05) [s.press, s.speed] = [to, 0];
};

// One sheet of glass and the buttons on it.
interface Panel {
  el: HTMLElement;
  buttons: HTMLButtonElement[];
  states: { press: number; speed: number; hover: number; on: number; held: number }[];
  radius: number; // of its corners, as in PluginDemo.astro
  bevel: number;
  box: Box;
  keys: Box[]; // its buttons, from its corner
}

const panelOf = (el: HTMLElement, buttons: string, radius: number, bevel: number): Panel => {
  const found = [...el.querySelectorAll<HTMLButtonElement>(buttons)].slice(0, KEYS);
  const states = found.map(() => ({ press: 0, speed: 0, hover: 0, on: 1, held: 0 }));
  return { el, buttons: found, states, radius, bevel, box: NONE, keys: [] };
};

// A button's box from its panel's corner. Offsets ignore the scale of a button being pressed.
const keyBox = (button: HTMLElement, panel: HTMLElement): Box => {
  if (button.hidden) return NONE;
  let [x, y] = [panel.clientLeft, panel.clientTop];
  for (let el: HTMLElement | null = button; el && el !== panel; el = el.offsetParent as HTMLElement | null) {
    x += el.offsetLeft;
    y += el.offsetTop;
  }
  return [x, y, button.offsetWidth, button.offsetHeight];
};

// Follows the simulated plugin (PluginDemo.astro) for the hero's shaders: where its panels and their
// buttons are, what is pressed or hovered, where the lamp is, and the rings and light that a save
// sets off. It reads the page only when something there may have moved. `still` leaves out everything
// that moves and puts the rest straight in its final state.
export function followDock(demo: HTMLElement, canvas: HTMLCanvasElement, still: boolean, onChange: () => void) {
  const hero = demo.closest<HTMLElement>('.hero') ?? demo;
  const root = demo.parentElement!;
  const clips = demo.querySelector<HTMLElement>('#demo-clips')!;
  const slice = demo.querySelector<HTMLElement>('[data-buffer-lit]')!;
  const properties = root.querySelector<HTMLDialogElement>('#demo-properties')!;
  const message = root.querySelector<HTMLDialogElement>('#demo-message')!;
  const dock = panelOf(demo.querySelector('.plugin-ui-demo')!, '.clip-btn, .save-buffer-btn', 24, 28);
  const strip = panelOf(demo.querySelector('#demo-buffer')!, '.strip-btn', 16, 20);
  const window_ = panelOf(properties, '.button-box .push', 24, 28);
  const box = panelOf(message, '.message-buttons .push', 24, 28);
  const panels = [dock, strip, window_, box];
  const phone = matchMedia('(max-width: 47.99rem)');
  // The bottom sheet the window becomes on a phone paints itself.
  const isOpen = (panel: Panel) =>
    panel === window_ ? properties.open && !phone.matches : panel === box ? message.open : true;

  let now = 0;
  let movingUntil = MOVE_TIME;
  let apart = false; // whether the dock floats, on a canvas of its own
  let clipBox = NONE;
  let opened = 0; // how far the newest clip's edge has lit up
  let chipGlow = 0;
  let hovered: Element | null = null;
  let ripples: { x: number; y: number; span: number; start: number }[] = [];
  let savedAt = -Infinity;

  const lamp: Point = { x: 0, y: 0 };
  let pointer: Point | undefined; // on the page
  let lit = false; // whether the lamp has been placed yet

  const wake = () => {
    movingUntil = now + MOVE_TIME;
    onChange();
  };

  const read = () => {
    const origin = canvas.getBoundingClientRect();
    const boxOf = (el: Element): Box => {
      const r = el.getBoundingClientRect();
      return [r.left - origin.left, r.top - origin.top, r.width, r.height];
    };
    for (const panel of panels) {
      if (!isOpen(panel)) continue;
      panel.box = boxOf(panel.el);
      panel.keys = panel.buttons.map((button) => keyBox(button, panel.el));
    }
    const list = boxOf(clips);
    clipBox = [list[0], list[1], list[2], clips.querySelector<HTMLElement>('.clip-chip')?.offsetHeight ?? 36];
  };

  // A save's ring of light spreads from the part of the track it lit.
  const ripple = () => {
    const origin = canvas.getBoundingClientRect();
    const track = slice.offsetParent!.getBoundingClientRect(); // the slice itself is still sweeping open
    const span = slice.offsetWidth / 2;
    ripples = [...ripples, { x: track.left + slice.offsetLeft + span - origin.left, y: track.top + track.height / 2 - origin.top, span, start: now }].slice(-RIPPLES);
  };
  const on = <K extends keyof DemoEventMap>(name: K, run: (detail: DemoEventMap[K]['detail']) => void) => {
    demo.addEventListener(name, (e) => {
      run((e as DemoEventMap[K]).detail);
      wake();
    });
  };
  on('demo:layout', () => {});
  on('demo:press', ({ key }) => {
    if (still) return;
    // Long enough to see when a hotkey or a tap presses it.
    const state = dock.states[dock.buttons.indexOf(key as HTMLButtonElement)];
    if (state) state.held = now + 0.12;
  });
  on('demo:saved', () => {
    if (still) return;
    savedAt = now;
    ripple();
  });

  // The lamp follows the mouse, a touch, or keyboard focus.
  hero.addEventListener('pointermove', (e) => {
    if (e.pointerType === 'mouse') pointer = { x: e.pageX, y: e.pageY };
  });
  hero.addEventListener('pointerdown', (e) => { pointer = { x: e.pageX, y: e.pageY }; });
  hero.addEventListener('pointerleave', () => { pointer = undefined; });
  hero.addEventListener('focusin', (e) => {
    const el = e.target as Element;
    if (!el.matches(':focus-visible')) return;
    const r = el.getBoundingClientRect();
    pointer = { x: r.left + r.width / 2 + scrollX, y: r.top + r.height / 2 + scrollY };
    onChange();
  });
  root.addEventListener('pointerover', (e) => {
    hovered = e.pointerType === 'mouse' ? (e.target as Element).closest('button') : null;
    onChange();
  });
  root.addEventListener('pointerleave', () => { hovered = null; onChange(); });

  const top = () => [box, window_].find(isOpen) ?? dock;

  return {
    // Reads the page again before the next frame, for changes that fire no event here.
    wake,

    // Moves everything on to time `t`. Returns whether anything but the lamp's own drift is moving,
    // so the caller can draw less often when not.
    step(t: number): boolean {
      const dt = still ? Infinity : Math.min(t - now, 0.1);
      now = t;
      const moving = now <= movingUntil || still;
      if (moving) read();

      demo.classList.add('is-lit');
      apart = dock.el.matches('.is-floating, .is-settling');
      demo.classList.toggle('is-apart', apart);
      for (const panel of [window_, box]) panel.el.classList.toggle('is-lit', isOpen(panel));

      let busy = moving;
      for (const panel of panels) {
        panel.states.forEach((state, i) => {
          const button = panel.buttons[i];
          const before = state.press + state.hover + state.on;
          const down = now < state.held || (button === hovered && button.matches(':active'));
          spring(state, down && !button.disabled ? 1 : 0, dt);
          state.hover = approach(state.hover, button === hovered ? 1 : 0, 16, dt);
          state.on = approach(state.on, button.disabled ? 0 : 1, 14, dt);
          if (state.press + state.hover + state.on !== before || state.speed !== 0 || now < state.held) busy = true;
        });
      }

      ripples = ripples.filter((r) => now - r.start < RIPPLE_LIFE);
      // The new clip's edge lights once it has opened, then fades with the lit slice of the buffer,
      // whose CSS sets the pace for both.
      const sliceGlow = slice.classList.contains('is-on') || chipGlow > 0 ? Number(getComputedStyle(slice).opacity) : 0;
      opened = approach(opened, now - savedAt > GLOW_AFTER ? 1 : 0, 12, dt);
      chipGlow = sliceGlow * opened;
      busy ||= ripples.length > 0 || sliceGlow > 0;

      // Left alone, the lamp drifts slowly by the top right corner of the panel in front.
      const drift = still ? 0 : now;
      const glass = top().box;
      const rest = {
        x: glass[0] + glass[2] * (0.86 + Math.sin(drift * 0.31) * 0.1),
        y: glass[1] + glass[3] * (0.02 + Math.sin(drift * 0.43) * 0.1),
      };
      let goal = rest;
      if (pointer && !still) {
        const origin = canvas.getBoundingClientRect();
        goal = { x: pointer.x - scrollX - origin.left, y: pointer.y - scrollY - origin.top };
      }
      const ease = !lit || still ? Infinity : dt * (pointer ? 9 : 1.6);
      lit = true;
      const dx = (goal.x - lamp.x) * (1 - Math.exp(-ease));
      const dy = (goal.y - lamp.y) * (1 - Math.exp(-ease));
      lamp.x += dx;
      lamp.y += dy;
      return busy || Math.hypot(dx, dy) > 0.4;
    },

    // Every panel on screen, back to front, for hero-dock.wgsl. One that can lie over the page's text
    // has a canvas of its own, which moves with it.
    get panels() {
      return panels.filter(isOpen).map((panel) => ({
        canvas: panel === dock && !apart ? null : panel.el.querySelector<HTMLCanvasElement>('.glass-canvas'),
        uniforms: {
          box: panel.box,
          chip: clipBox,
          lamp: [lamp.x, lamp.y],
          radius: panel.radius,
          bevel: panel.bevel,
          chipGlow: panel === strip ? chipGlow : 0,
          keys: Array.from({ length: KEYS }, (_, i) => panel.keys[i] ?? NONE),
          states: Array.from({ length: KEYS }, (_, i) => {
            const s = panel.states[i];
            return s ? [s.press, s.hover, s.on, 0] : [0, 0, 0, 0];
          }),
        },
      }));
    },
    canvases: [dock, window_, box].map((panel) => panel.el.querySelector<HTMLCanvasElement>('.glass-canvas')!),
    // The glass that throws rays: the window in front, or the dock and the strip under it.
    get rays() {
      const front = top();
      const sources = front === dock ? [dock, strip] : [front];
      return {
        lamp: [lamp.x, lamp.y],
        panels: [sources[0].box, sources[1]?.box ?? NONE],
        radii: [sources[0].radius, sources[1]?.radius ?? 0],
      };
    },
    // Half the width each ring starts from, for `spans` in hero-dots.wgsl.
    get spans() {
      return Array.from({ length: RIPPLES }, (_, i) => ripples[i]?.span ?? 0);
    },
    get ripples() {
      return Array.from({ length: RIPPLES }, (_, i) => {
        const r = ripples[i];
        if (!r) return [0, 0, 0, 0];
        const age = now - r.start;
        return [r.x, r.y, age * RIPPLE_SPEED, (1 - age / RIPPLE_LIFE) ** 2];
      });
    },
  };
}
