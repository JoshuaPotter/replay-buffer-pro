import type { DemoEventMap } from './demo/events';

const KEYS = 13; // save buttons, Save Replay Buffer included. Must match KEYS in hero-dock.wgsl.
const RIPPLES = 4; // and `rings` in hero-dots.wgsl
const RIPPLE_SPEED = 620; // CSS px per second
const RIPPLE_LIFE = 1.3; // seconds
const GLINT = 0.6; // seconds a button's glint takes to cross it
const BURSTS = 2; // and `bursts` in hero-dots.wgsl
const FLYING = 0.95; // SPREAD in hero-burst.wgsl + FLIGHT in hero-sparks.wgsl, and a frame to spare
const BURST_LIFE = 2.2; // until the wave has closed again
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
  let onHero = true; // whether the window lies on the hero
  let clipBox = NONE;
  let keys: Box[] = Array.from({ length: KEYS }, () => NONE);
  let shown = 1;
  let windowShown = 0;
  let chipGlow = 0;
  let glowing = false;
  let hovered: Element | null = null;
  const states = buttons.map(() => ({ press: 0, speed: 0, hover: 0, on: 1, held: 0, glint: -1 }));
  let ripples: { x: number; y: number; start: number; strength: number }[] = [];
  // Each save takes the older of the two slots, so a burst keeps its slot while it lasts.
  const bursts: { start: number; reach: number; seed: number; box: Box; chip: Box }[] = [];
  let seed = 0;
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
  on('demo:save', ({ key, seconds }) => {
    if (still) return;
    ripple(key, 1);
    const state = stateOf(key);
    if (state) state.glint = now;
    // A longer clip draws dots from further out: about 130 px for 15 seconds, 330 for 6 hours.
    seed++;
    savedAt = now;
    bursts[seed % BURSTS] = { start: now, reach: 90 + 20 * Math.log2(1 + seconds / 5), seed, box, chip: clipBox };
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
      window_.classList.add('is-lit');
      const wasShown = shown;
      const wasWindow = windowShown;
      shown = approach(shown, panel.classList.contains('is-closed') ? 0 : 1, 18, dt);
      windowShown = approach(windowShown, window_.open && onHero && windowBox[2] > 0 ? 1 : 0, 13, dt);

      let busy = moving || shown !== wasShown || windowShown !== wasWindow;
      states.forEach((state, i) => {
        const button = buttons[i];
        const before = state.press + state.hover + state.on;
        const down = now < state.held || (button === hovered && button.matches(':active'));
        spring(state, down && !button.disabled ? 1 : 0, dt);
        state.hover = approach(state.hover, button === hovered ? 1 : 0, 16, dt);
        state.on = approach(state.on, button.disabled ? 0 : 1, 14, dt);
        if (state.glint >= 0 && now - state.glint > GLINT) state.glint = -1;
        if (state.press + state.hover + state.on !== before || state.speed !== 0 || state.glint >= 0 || now < state.held) busy = true;
      });

      ripples = ripples.filter((r) => now - r.start < RIPPLE_LIFE);
      const age = now - savedAt;
      if (age > 0.85) glowing = false;
      const wasGlow = chipGlow;
      chipGlow = approach(chipGlow, glowing && age > 0.5 ? 1 : 0, glowing ? 12 : 3.5, dt);
      busy ||= ripples.length > 0 || age < BURST_LIFE || chipGlow !== wasGlow;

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
      // The dock's glass stretches into the window's. A floating dock paints itself.
      const open = smooth(windowShown);
      const lit = demo.classList.contains('is-lit');
      return {
        box, keys, chipGlow,
        sheet: box.map((v, i) => v + (windowBox[i] - v) * open),
        shown: lit ? Math.max(shown, open) : Math.min(open * 4, 1),
        keysShown: lit && shown > 0 ? Math.max(1 - open * 4, 0) * shown : 0,
        chip: clipBox,
        lamp: [lamp.x, lamp.y],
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
    // The saves whose dots are away from the wave, for hero-burst.wgsl. No reach when a slot is free.
    get bursts() {
      return Array.from({ length: BURSTS }, (_, i) => {
        const b = bursts[i];
        if (!b || now - b.start >= BURST_LIFE) return { dock: NONE, chip: NONE, age: 0, seed: 0, reach: 0 };
        return { dock: b.box, chip: b.chip, age: now - b.start, seed: b.seed, reach: b.reach };
      });
    },
    flying: (age: number) => age < FLYING,
  };
}
