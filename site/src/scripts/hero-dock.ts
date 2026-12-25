import type { DemoEventMap } from './demo/events';

const KEYS = 13; // save buttons, Save Replay Buffer included. Must match KEYS in hero-dock.wgsl.
const RIPPLES = 4; // and `rings` in hero-dots.wgsl
const RIPPLE_SPEED = 620; // CSS px per second
const RIPPLE_LIFE = 1.3; // seconds
const GLOW_AFTER = 0.75; // seconds until a new clip has opened into its row, clip-out in PluginDemo.astro
const GLOW = 0.6; // seconds its edge then stays lit before it fades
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
const smooth = (x: number) => x * x * (3 - 2 * x);

// Follows the simulated dock (PluginDemo.astro) for the hero's shaders: where it, its buttons and
// the properties window are, what is pressed or hovered, where the lamp is, and the rings and
// light that a save sets off. It reads the page only when something there may have moved. `still`
// leaves out everything that moves and puts the rest straight in its final state.
export function followDock(demo: HTMLElement, canvas: HTMLCanvasElement, still: boolean, onChange: () => void) {
  const hero = demo.closest<HTMLElement>('.hero') ?? demo;
  const panel = demo.querySelector<HTMLElement>('.plugin-ui-demo')!;
  const clips = demo.querySelector<HTMLElement>('#demo-clips')!;
  const window_ = document.querySelector<HTMLDialogElement>('#demo-properties')!;
  const floatCanvas = panel.querySelector<HTMLCanvasElement>('.dock-glass')!;
  const buttons = [...panel.querySelectorAll<HTMLButtonElement>('.clip-btn, .save-buffer-btn')].slice(0, KEYS);

  let now = 0;
  let movingUntil = MOVE_TIME;
  let box = NONE;
  let windowBox = NONE;
  let onHero = true; // whether the window lies on the hero
  let clipBox = NONE;
  let keys: Box[] = Array.from({ length: KEYS }, () => NONE);
  let windowShown = 0;
  let apart = false; // whether the dock floats, on a canvas of its own
  let chipGlow = 0;
  let hovered: Element | null = null;
  const states = buttons.map(() => ({ press: 0, speed: 0, hover: 0, on: 1, held: 0 }));
  let ripples: { x: number; y: number; start: number; strength: number }[] = [];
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
    box = boxOf(panel);
    // Offsets ignore the scale of a button being pressed. The panel's own border is 1px.
    keys = Array.from({ length: KEYS }, (_, i) => {
      const button = buttons[i];
      if (!button || button.hidden) return NONE;
      return [button.offsetLeft + 1, button.offsetTop + 1, button.offsetWidth, button.offsetHeight];
    });
    const list = boxOf(clips);
    clipBox = [list[0], list[1], list[2], clips.querySelector<HTMLElement>('.clip-chip')?.offsetHeight ?? 36];
    // A sheet at the bottom of a phone's screen isn't part of the hero.
    onHero = getComputedStyle(window_).position === 'absolute';
    if (window_.open && onHero) windowBox = boxOf(window_);
  };

  const ripple = (key: HTMLElement, strength: number) => {
    const at = key.getBoundingClientRect();
    const origin = canvas.getBoundingClientRect();
    ripples = [...ripples, { x: at.left + at.width / 2 - origin.left, y: at.top + at.height / 2 - origin.top, start: now, strength }].slice(-RIPPLES);
  };
  const stateOf = (key: HTMLElement) => states[buttons.indexOf(key as HTMLButtonElement)];

  const on = <K extends keyof DemoEventMap>(name: K, run: (detail: DemoEventMap[K]['detail']) => void) => {
    demo.addEventListener(name, (e) => {
      run((e as DemoEventMap[K]).detail);
      wake();
    });
  };
  on('demo:layout', () => {});
  on('demo:press', ({ key }) => {
    if (still) return;
    ripple(key, 0.22);
    // Long enough to see when a hotkey or a tap presses it.
    const state = stateOf(key);
    if (state) state.held = now + 0.12;
  });
  on('demo:save', ({ key }) => {
    if (still) return;
    ripple(key, 1);
  });
  on('demo:saved', () => {
    if (!still) savedAt = now;
  });
  on('demo:refused', () => { ripples = ripples.slice(0, -1); });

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
  panel.addEventListener('pointerover', (e) => {
    hovered = e.pointerType === 'mouse' ? (e.target as Element).closest('button') : null;
    onChange();
  });
  panel.addEventListener('pointerleave', () => { hovered = null; onChange(); });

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
      apart = panel.matches('.is-floating, .is-settling');
      demo.classList.toggle('is-apart', apart);
      window_.classList.add('is-lit');
      const wasWindow = windowShown;
      windowShown = approach(windowShown, window_.open && onHero && windowBox[2] > 0 ? 1 : 0, 13, dt);

      let busy = moving || windowShown !== wasWindow;
      states.forEach((state, i) => {
        const button = buttons[i];
        const before = state.press + state.hover + state.on;
        const down = now < state.held || (button === hovered && button.matches(':active'));
        spring(state, down && !button.disabled ? 1 : 0, dt);
        state.hover = approach(state.hover, button === hovered ? 1 : 0, 16, dt);
        state.on = approach(state.on, button.disabled ? 0 : 1, 14, dt);
        if (state.press + state.hover + state.on !== before || state.speed !== 0 || now < state.held) busy = true;
      });

      ripples = ripples.filter((r) => now - r.start < RIPPLE_LIFE);
      const age = now - savedAt;
      const glowing = age > GLOW_AFTER && age < GLOW_AFTER + GLOW;
      const wasGlow = chipGlow;
      chipGlow = approach(chipGlow, glowing ? 1 : 0, glowing ? 12 : 3.5, dt);
      busy ||= ripples.length > 0 || age < GLOW_AFTER + GLOW || chipGlow !== wasGlow;

      // Left alone, the lamp drifts slowly by the glass's top right corner.
      const drift = still ? 0 : now;
      const glass = windowShown > 0.5 ? windowBox : box;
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

    get uniforms() {
      // The dock's glass stretches into the window's. A floating dock is on a canvas of its own, so
      // the hero's shows only the window's.
      const open = smooth(windowShown);
      return {
        box, keys,
        chipGlow: chipGlow * (1 - open),
        sheet: box.map((v, i) => v + (windowBox[i] - v) * open),
        shown: apart ? Math.min(open * 4, 1) : 1,
        keysShown: apart ? 0 : Math.max(1 - open * 4, 0),
        chip: clipBox,
        lamp: [lamp.x, lamp.y],
        states: Array.from({ length: KEYS }, (_, i) => {
          const s = states[i];
          return s ? [s.press, s.hover, s.on, 0] : [0, 0, 0, 0];
        }),
      };
    },
    // A floating dock's own sheet of glass, for the canvas that moves with it. Nothing while docked.
    get floating() {
      return apart ? { sheet: box } : undefined;
    },
    floatCanvas,
    get ripples() {
      return Array.from({ length: RIPPLES }, (_, i) => {
        const r = ripples[i];
        if (!r) return [0, 0, 0, 0];
        const age = now - r.start;
        return [r.x, r.y, age * RIPPLE_SPEED, r.strength * (1 - age / RIPPLE_LIFE) ** 2];
      });
    },
  };
}
