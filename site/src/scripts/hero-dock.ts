import type { DemoEventMap } from './demo/events';

const KEYS = 13; // most buttons on a panel: every save button and Save Replay Buffer. Must match KEYS in hero-dock.wgsl.
const RIPPLES = 4; // and `rings` in hero-dots.wgsl
const RIPPLE_SPEED = 620; // CSS px per second
const RIPPLE_LIFE = 1.3; // seconds
const GLOW_AFTER = 0.4; // seconds until a new clip has mostly faded in, clip-in in PluginDemo.astro
const SWEEP = 1.55; // seconds a light takes to pass over a new clip
const KEY_RADIUS = 10; // corners of a button or a clip, --glass-key-radius in PluginDemo.astro
export const CLIPS = 2; // most saved clips on the list, MAX_CLIPS in plugin-demo.ts
const LAMP_LEAVE = 120; // CSS px from the glass where the lamp lets go of the pointer and heads home
const LAMP_RETURN = 90; // and where it takes it up again
const LAMP_DRIFT = 36; // CSS px a second the lamp may move and still count as drifting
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

// How far a point is from a box, 0 inside it.
const distance = ({ x, y }: Point, [left, top, width, height]: Box) =>
  Math.hypot(Math.max(left - x, x - left - width, 0), Math.max(top - y, y - top - height, 0));

// One sheet of glass and the buttons on it.
interface Panel {
  el: HTMLElement;
  buttons: HTMLButtonElement[];
  states: { press: number; speed: number; hover: number; on: number; held: number }[];
  radius: number; // of its corners, as in PluginDemo.astro
  bevel: number;
  box: Box;
  keys: Box[]; // its buttons, from its corner
  alpha: number;
  shadow: number;
  canvas: HTMLCanvasElement | null; // its own, if it can lie over the page's text
}

const panelOf = (el: HTMLElement, buttons: string, radius: number, bevel: number): Panel => {
  const found = [...el.querySelectorAll<HTMLButtonElement>(buttons)].slice(0, KEYS);
  const states = found.map(() => ({ press: 0, speed: 0, hover: 0, on: 1, held: 0 }));
  return { el, buttons: found, states, radius, bevel, box: NONE, keys: [], alpha: 1, shadow: 0.6, canvas: el.querySelector('.glass-canvas') };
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
// that moves and puts the rest straight in its final state. `onChange` hears of input, and whether that
// alone calls for a redraw.
export function followDock(demo: HTMLElement, canvas: HTMLCanvasElement, still: boolean, onChange: (redraw?: boolean) => void) {
  const hero = demo.closest<HTMLElement>('.hero') ?? demo;
  const root = demo.parentElement!;
  const clips = demo.querySelector<HTMLElement>('#demo-clips')!;
  const properties = root.querySelector<HTMLDialogElement>('#demo-properties')!;
  const message = root.querySelector<HTMLDialogElement>('#demo-message')!;
  const dock = panelOf(demo.querySelector('.plugin-ui-demo')!, '.clip-btn, .save-buffer-btn', 24, 42);
  const window_ = panelOf(properties, '.button-box .push', 24, 42);
  const box = panelOf(message, '.message-buttons .push', 24, 42);
  const panels = [dock, window_, box];
  let saved: Panel[] = []; // the clips on the list, newest first
  const isOpen = (panel: Panel) =>
    panel === window_ ? properties.open : panel === box ? message.open : true;

  let now = 0;
  let movingUntil = MOVE_TIME;
  let clipsMove = true; // whether CSS may be animating the clips
  let origin: Point = { x: 0, y: 0 }; // the canvas's corner on the page
  let chipGlow = 0; // how brightly a light shines on the newest clip
  let steady = false; // whether the last step changed nothing on the panels but the lamp
  let swept = 0; // how far across the clip that light is, 0..1
  let hovered: Element | null = null;
  let ripples: { x: number; y: number; span: number; start: number }[] = [];
  let savedAt = -Infinity;

  const lamp: Point = { x: 0, y: 0 };
  let pointer: Point | undefined; // on the page
  let lit = false; // whether the lamp has been placed yet
  let near = false; // whether the pointer is close enough to the glass to hold the lamp
  let hold = 0; // how firmly it does, 0..1

  const wake = () => {
    movingUntil = now + MOVE_TIME;
    clipsMove = true;
    onChange();
  };

  // An element's box on the canvas.
  const boxOf = (el: Element): Box => {
    const r = el.getBoundingClientRect();
    return [r.left + scrollX - origin.x, r.top + scrollY - origin.y, r.width, r.height];
  };
  const readPanels = () => {
    const r = canvas.getBoundingClientRect();
    origin = { x: r.left + scrollX, y: r.top + scrollY };
    demo.classList.add('is-lit');
    for (const panel of [window_, box]) panel.el.classList.toggle('is-lit', isOpen(panel));
    for (const panel of panels) {
      if (!isOpen(panel)) continue;
      panel.box = boxOf(panel.el);
      panel.keys = panel.buttons.map((button) => keyBox(button, panel.el));
    }
  };

  // CSS animates the clips, and their glass follows.
  const readClips = () => {
    saved = [...clips.children].slice(0, CLIPS).map((el) => {
      const panel = saved.find((clip) => clip.el === el) ?? panelOf(el as HTMLElement, 'button', KEY_RADIUS, 10);
      panel.box = boxOf(el);
      panel.alpha = Number(getComputedStyle(el).opacity);
      panel.shadow = 0; // it would darken the next clip
      return panel;
    });
  };

  // A save's ring of light spreads from the button that asked for it.
  const ripple = (key: HTMLElement) => {
    const [x, y, width, height] = boxOf(key);
    ripples = [...ripples, { x: x + width / 2, y: y + height / 2, span: width / 2, start: now }].slice(-RIPPLES);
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
  on('demo:saved', ({ key }) => {
    if (still) return;
    savedAt = now;
    ripple(key);
  });

  // The lamp follows the mouse, a touch, or keyboard focus, while they're near the glass.
  hero.addEventListener('pointermove', (e) => {
    if (e.pointerType !== 'mouse') return;
    pointer = { x: e.pageX, y: e.pageY };
    if (!still) onChange(false);
  });
  hero.addEventListener('pointerdown', (e) => {
    pointer = { x: e.pageX, y: e.pageY };
    if (!still) onChange(false);
  });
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

  // The glass the lamp lights: the window in front, or the dock.
  const front = () => [box, window_].find(isOpen) ?? dock;

  return {
    // Reads the page again before the next frame, for changes that fire no event here.
    wake,

    // Moves everything on to time `t`. Returns whether anything but the lamp's own drift is moving,
    // so the caller can draw less often when not.
    step(t: number): boolean {
      const dt = still ? Infinity : Math.min(t - now, 0.1);
      now = t;
      const pageMoves = now <= movingUntil || still;
      const moving = pageMoves || clipsMove;
      if (pageMoves) readPanels();
      if (moving) readClips();
      // The clips are read once more after their last animation has ended.
      clipsMove = clips.childElementCount !== saved.length || (clipsMove && saved.length > 0 && clips.getAnimations({ subtree: true }).length > 0);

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
      // Once a new clip has faded in, a light passes over it as the pointer would.
      const age = now - savedAt - GLOW_AFTER;
      const glowed = chipGlow;
      chipGlow = approach(chipGlow, age > 0 && age < SWEEP ? 1 : 0, age < SWEEP ? 12 : 5, dt);
      const passed = still ? 0.5 : Math.min(Math.max(age / SWEEP, 0), 1);
      swept = passed * passed * (3 - 2 * passed);
      busy ||= chipGlow !== glowed || age < SWEEP;
      steady = !busy;
      busy ||= ripples.length > 0;

      // Left alone, or with the pointer far from the glass, the lamp drifts slowly by the top right corner of the panel in front.
      const drift = still ? 0 : now;
      const glass = front().box;
      const rest = {
        x: glass[0] + glass[2] * (0.86 + Math.sin(drift * 0.31) * 0.1),
        y: glass[1] + glass[3] * (0.02 + Math.sin(drift * 0.43) * 0.1),
      };
      let goal = rest;
      if (pointer && !still) {
        const at = { x: pointer.x - origin.x, y: pointer.y - origin.y };
        const away = distance(at, front().box);
        near = away < (near ? LAMP_LEAVE : LAMP_RETURN);
        if (near) goal = at;
      } else {
        near = false;
      }
      // It glides home, and picks up speed as it comes back to the pointer.
      hold = near ? approach(hold, 1, 4, dt) : 0;
      const ease = !lit || still ? Infinity : dt * (1.6 + 7.4 * hold);
      lit = true;
      const dx = (goal.x - lamp.x) * (1 - Math.exp(-ease));
      const dy = (goal.y - lamp.y) * (1 - Math.exp(-ease));
      lamp.x += dx;
      lamp.y += dy;
      return busy || Math.hypot(dx, dy) > LAMP_DRIFT * dt;
    },

    // Every panel on screen, back to front, for hero-dock.wgsl. One that can lie over the page's text
    // has a canvas of its own, which moves with it.
    get panels() {
      return [dock, ...saved, ...[window_, box].filter(isOpen)].map((panel) => ({
        canvas: panel.canvas,
        box: panel.box,
        buttons: panel.buttons.length,
        // Packing the buttons for the GPU costs more than the rest of an idle frame, so leave out what stays.
        uniforms: steady ? { lamp: [lamp.x, lamp.y] } : {
          box: panel.box,
          lamp: [lamp.x, lamp.y],
          radius: panel.radius,
          bevel: panel.bevel,
          glow: panel === saved[0] ? chipGlow : 0,
          alpha: panel.alpha,
          shadow: panel.shadow,
          sweep: [panel.box[0] + panel.box[2] * swept, panel.box[1] + panel.box[3] * 0.4],
          keys: Array.from({ length: KEYS }, (_, i) => panel.keys[i] ?? NONE),
          states: Array.from({ length: KEYS }, (_, i) => {
            const s = panel.states[i];
            return s ? [s.press, s.hover, s.on, 0] : [0, 0, 0, 0];
          }),
        },
      }));
    },
    canvases: [window_, box].map((panel) => panel.canvas!),
    // The glass that throws rays.
    get rays() {
      const { box, radius } = front();
      return { lamp: [lamp.x, lamp.y], panel: box, radius };
    },
    // The box that holds every panel: x0, y0, x1, y1.
    get bounds() {
      const boxes = [dock, ...saved, ...[window_, box].filter(isOpen)].map((panel) => panel.box);
      return [
        Math.min(...boxes.map((b) => b[0])), Math.min(...boxes.map((b) => b[1])),
        Math.max(...boxes.map((b) => b[0] + b[2])), Math.max(...boxes.map((b) => b[1] + b[3])),
      ];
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
