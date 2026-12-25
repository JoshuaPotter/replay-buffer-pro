import type { DemoEventMap } from './demo/events';

const KEYS = 13; // save buttons, Save Replay Buffer included. Must match KEYS in hero-dock.wgsl.
const RIPPLES = 4; // and `rings` in hero-dots.wgsl
const RIPPLE_SPEED = 620; // CSS px per second
const RIPPLE_LIFE = 1.3; // seconds
const GLINT = 0.6; // seconds a button's glint takes to cross it
const BURST_LIFE = 0.85; // FLIGHT + STAGGER in hero-sparks.wgsl, and a frame to spare
const MOVE_TIME = 0.35; // seconds the page may still animate after a layout event

type Box = [number, number, number, number]; // left, top, width, height in CSS px
type Point = { x: number; y: number };

const NONE: Box = [0, 0, 0, 0];
// Moves `from` toward `to`, covering most of the way in 1 / rate seconds.
const approach = (from: number, to: number, rate: number, dt: number) => {
  const next = to + (from - to) * Math.exp(-dt * rate);
  return Math.abs(next - to) < 0.002 ? to : next;
};

// Follows the simulated dock (PluginDemo.astro) for the hero's shaders: where it, its buttons and
// the properties window are, what is pressed or hovered, where the lamp is, and the rings, glints and
// particles that a save sets off. It reads the page only when something there may have moved. `still`
// leaves out everything that moves and puts the rest straight in its final state.
export function followDock(demo: HTMLElement, canvas: HTMLCanvasElement, still: boolean, onChange: () => void) {
  const hero = demo.closest<HTMLElement>('.hero') ?? demo;
  const panel = demo.querySelector<HTMLElement>('.plugin-ui-demo')!;
  const clips = demo.querySelector<HTMLElement>('#demo-clips')!;
  const window_ = document.querySelector<HTMLDialogElement>('#demo-properties')!;
  const buttons = [...panel.querySelectorAll<HTMLButtonElement>('.clip-btn, .save-buffer-btn')].slice(0, KEYS);

  let now = 0;
  let movingUntil = MOVE_TIME;
  let box = NONE;
  let windowBox = NONE;
  let clipBox = NONE;
  let bar = 0;
  let foot = 0;
  let keys: Box[] = Array.from({ length: KEYS }, () => NONE);
  let shown = 1;
  let windowShown = 0;
  let chipGlow = 0;
  let glowing = false;
  let hovered: Element | null = null;
  const states = buttons.map(() => ({ press: 0, hover: 0, on: 1, held: 0, glint: -1 }));
  let ripples: { x: number; y: number; start: number; strength: number }[] = [];
  let burst: { start: number; count: number; seed: number } | undefined;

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
    bar = panel.querySelector<HTMLElement>('.plugin-header')!.offsetHeight + 1;
    foot = panel.querySelector<HTMLElement>('.plugin-footer')!.offsetHeight + 1;
    // Offsets ignore the scale of a button being pressed. The panel's own border is 1px.
    keys = Array.from({ length: KEYS }, (_, i) => {
      const button = buttons[i];
      if (!button || button.hidden) return NONE;
      return [button.offsetLeft + 1, button.offsetTop + 1, button.offsetWidth, button.offsetHeight];
    });
    const list = boxOf(clips);
    clipBox = [list[0], list[1], list[2], clips.querySelector<HTMLElement>('.clip-chip')?.offsetHeight ?? 36];
    // A sheet at the bottom of a phone's screen isn't part of the hero.
    if (window_.open && getComputedStyle(window_).position === 'absolute') windowBox = boxOf(window_);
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
  on('demo:save', ({ key, seconds }) => {
    if (still) return;
    ripple(key, 1);
    const state = stateOf(key);
    if (state) state.glint = now;
    // A longer clip gathers more particles: about 300 for 15 seconds, 1400 for 6 hours.
    burst = { start: now, count: Math.round(150 * Math.log2(1 + seconds / 5)), seed: (burst?.seed ?? 0) + 1 };
    glowing = true;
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

      const floating = panel.classList.contains('is-floating');
      demo.classList.toggle('is-lit', !floating);
      const wasShown = shown;
      const wasWindow = windowShown;
      shown = approach(shown, panel.classList.contains('is-closed') ? 0 : 1, 18, dt);
      windowShown = approach(windowShown, window_.open && windowBox[2] > 0 ? 1 : 0, 18, dt);

      let busy = moving || shown !== wasShown || windowShown !== wasWindow;
      states.forEach((state, i) => {
        const button = buttons[i];
        const before = state.press + state.hover + state.on;
        const down = now < state.held || (button === hovered && button.matches(':active'));
        state.press = approach(state.press, down && !button.disabled ? 1 : 0, down ? 45 : 16, dt);
        state.hover = approach(state.hover, button === hovered ? 1 : 0, 16, dt);
        state.on = approach(state.on, button.disabled ? 0 : 1, 14, dt);
        if (state.glint >= 0 && now - state.glint > GLINT) state.glint = -1;
        if (state.press + state.hover + state.on !== before || state.glint >= 0 || now < state.held) busy = true;
      });

      ripples = ripples.filter((r) => now - r.start < RIPPLE_LIFE);
      const age = burst ? now - burst.start : Infinity;
      if (age > BURST_LIFE) burst = undefined;
      if (age > 0.75) glowing = false;
      const wasGlow = chipGlow;
      chipGlow = approach(chipGlow, glowing && age > 0.42 ? 1 : 0, glowing ? 12 : 3.5, dt);
      busy ||= ripples.length > 0 || burst !== undefined || chipGlow !== wasGlow;

      // Left alone, the lamp drifts slowly by the panel's top right corner.
      const drift = still ? 0 : now;
      const rest = {
        x: box[0] + box[2] * (0.86 + Math.sin(drift * 0.31) * 0.1),
        y: box[1] + box[3] * (0.02 + Math.sin(drift * 0.43) * 0.1),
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
      return {
        box, bar, foot, keys, shown, windowShown, chipGlow,
        window: windowBox,
        chip: clipBox,
        lamp: [lamp.x, lamp.y],
        painted: demo.classList.contains('is-lit') ? 1 - 0.65 * windowShown : 0,
        states: Array.from({ length: KEYS }, (_, i) => {
          const s = states[i];
          return s ? [s.press, s.hover, s.on, s.glint < 0 ? 0 : Math.max((now - s.glint) / GLINT, 0.001)] : [0, 0, 0, 0];
        }),
      };
    },
    get ripples() {
      return Array.from({ length: RIPPLES }, (_, i) => {
        const r = ripples[i];
        if (!r) return [0, 0, 0, 0];
        const age = now - r.start;
        return [r.x, r.y, age * RIPPLE_SPEED, r.strength * (1 - age / RIPPLE_LIFE) ** 2];
      });
    },
    get burst() {
      return burst && { age: now - burst.start, count: burst.count, seed: burst.seed, dock: box, chip: clipBox };
    },
  };
}
