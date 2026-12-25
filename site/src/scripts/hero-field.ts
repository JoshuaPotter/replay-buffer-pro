import { clock, compute, draw, effect, frame, init, sampler, storage, surface, target as offscreen } from 'vgpu';
import type { Frame } from 'vgpu';
import dotsShader from './hero-dots.wgsl';
import heroFieldShader from './hero-field.wgsl';
import dockShader from './hero-dock.wgsl';
import lightShader from './hero-light.wgsl';
import gatherShader from './hero-gather.wgsl';
import sparksShader from './hero-sparks.wgsl';
import { followDock } from './hero-dock';
import { visibleLoop } from './visible-loop';
import type { Step } from './visible-loop';

// The dot grid's cell size and rotation. Must match CELL and ANGLE in halftone.wgsl.
const CELL = 3.5;
const ANGLE = 0.349;

// The cells of the rotated grid that cover a canvas of `size` physical pixels, with one to spare on
// each side: the first cell, and how many each way. The dots pass draws one texel for each.
function dotGrid(size: readonly [number, number], dpr: number) {
  const w = size[0] / dpr;
  const h = size[1] / dpr;
  const cos = Math.cos(ANGLE);
  const sin = Math.sin(ANGLE);
  const origin: [number, number] = [Math.floor((-sin * h) / CELL) - 1, -1];
  const cells: [number, number] = [
    Math.floor((cos * w) / CELL) + 2 - origin[0],
    Math.floor((sin * w + cos * h) / CELL) + 2 - origin[1],
  ];
  return { origin, cells };
}

// The cells within `reach` CSS px of a box: the first, and how many each way.
function cellsAround([x, y, w, h]: readonly number[], reach: number): [number, number, number, number] {
  const cos = Math.cos(ANGLE) / CELL;
  const sin = Math.sin(ANGLE) / CELL;
  const xs = [x - reach, x + w + reach];
  const ys = [y - reach, y + h + reach];
  const us = xs.flatMap((px) => ys.map((py) => px * cos - py * sin));
  const vs = xs.flatMap((px) => ys.map((py) => px * sin + py * cos));
  const first = [Math.floor(Math.min(...us)), Math.floor(Math.min(...vs))];
  return [first[0], first[1], Math.ceil(Math.max(...us)) - first[0], Math.ceil(Math.max(...vs)) - first[1]];
}

// The box the copy's text lines and controls actually cover. Block elements span the whole
// column, so their own boxes would leave the space beside short lines dark.
function contentBox(copy: HTMLElement): DOMRect {
  const rects: DOMRect[] = [];
  const walker = document.createTreeWalker(copy, NodeFilter.SHOW_TEXT);
  const range = document.createRange();
  for (let node = walker.nextNode(); node; node = walker.nextNode()) {
    if (!node.textContent?.trim()) continue;
    range.selectNodeContents(node);
    rects.push(...range.getClientRects());
  }
  copy.querySelectorAll('a, button').forEach((el) => rects.push(el.getBoundingClientRect()));
  const visible = rects.filter((r) => r.width && r.height);
  if (!visible.length) return copy.getBoundingClientRect();
  const left = Math.min(...visible.map((r) => r.left));
  const top = Math.min(...visible.map((r) => r.top));
  const right = Math.max(...visible.map((r) => r.right));
  const bottom = Math.max(...visible.map((r) => r.bottom));
  return new DOMRect(left, top, right - left, bottom - top);
}

const DOTS_EVERY = 0.025; // seconds between updates of the drifting dots, about 30 a second
const LAMP_EM = 170; // as in hero-dock.wgsl
const RAYS = 180; // CSS px the rays off the dock's outline can reach
const LIGHT_TEXEL = 6; // CSS px per texel of the pass that draws them
const MOTES = 6000; // most dots one save can take
const REVEAL = 0.6; // seconds the hero takes to fade in

// Draws the hero into `canvas`: the halftone field, lit from behind `anchor` and kept quiet behind
// `copy` (the headline, lead and buttons), and the glass and light of the simulated dock, `demo`.
// Without WebGPU, init() throws and the canvas stays hidden, leaving the flat black hero and a dock
// that paints itself.
export async function initHeroField(
  canvas: HTMLCanvasElement,
  anchor: HTMLElement,
  copy: HTMLElement,
  demo: HTMLElement,
): Promise<void> {
  let gpu;
  try {
    gpu = await init({ powerPreference: 'low-power' });
  } catch {
    return;
  }

  let maxDpr = 2;
  const pixelRatio = () => Math.min(Math.max(devicePixelRatio, 1), maxDpr);
  const target = surface(gpu, canvas, { autoResize: false });
  // Half floats: colours and radii differ from full floats by under 1/255 on screen, at half the memory.
  const dotMap = offscreen(gpu, { size: [1, 1], format: 'rgba16float', label: 'hero-dots' });
  const params = {
    size: [1, 1], flare: [0, 0], calm: [0, 0, 0, 0], time: 0, dpr: 1, calmLevel: 1, origin: [0, 0],
    reveal: 0, stacked: 0, covered: [0, 0, 0, 0],
  };
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  let changed = true;
  const dock = followDock(demo, canvas, still, () => {
    changed = true;
    if (still) redraw();
  });
  const dots = effect(gpu, dotsShader, { label: 'hero-dots', set: { params, rings: dock.ripples, bursts: dock.bursts } });
  const lightMap = offscreen(gpu, { size: [1, 1], format: 'r16float', label: 'hero-light' });
  const linear = sampler(gpu, { minFilter: 'linear', magFilter: 'linear' });
  const field = effect(gpu, heroFieldShader, { label: 'hero-field', set: { params, dotMap, rayArea: [0, 0, 1, 1], lightMap, linear, raysShown: 0 } });
  const beams = effect(gpu, lightShader, {
    label: 'hero-light',
    set: { light: { area: [0, 0, 1, 1], sheet: [0, 0, 0, 0], lamp: [0, 0], em: LAMP_EM } },
  });
  // The dock's sheet of glass, the light around a new clip, then the save buttons.
  const glass = draw(gpu, {
    label: 'hero-dock',
    shader: dockShader,
    geometry: { topology: 'triangle-strip', vertexCount: 4 },
    blend: 'premultiplied',
    set: { params, dock: dock.uniforms, rayArea: [0, 0, 1, 1], lightMap, linear },
  });
  // One for each save that can be in flight at once: the dots it takes from the wave, and their flight.
  const flights = dock.bursts.map((burst) => {
    const motes = storage(gpu, MOTES * 32); // the size of Mote in hero-burst.wgsl
    const call = storage(gpu, 16, { indirect: true });
    const gather = compute(gpu, gatherShader, {
      label: 'hero-gather',
      set: { burst, origin: [0, 0], cells: [0, 0, 1, 1], dotMap, motes, call },
    });
    const sparks = draw(gpu, {
      label: 'hero-sparks',
      shader: sparksShader,
      geometry: { topology: 'triangle-strip', vertexCount: 4 },
      blend: 'additive',
      set: { params, burst, motes },
    });
    return { call, gather, sparks, seed: 0 };
  });
  await Promise.all([dots.compile(dotMap), beams.compile(lightMap), field.compile(target), glass.compile(target), ...flights.flatMap((l) => [l.gather.compile(), l.sparks.compile(target)])]);

  // The flare sits behind the dock, a little above its middle; when the hero stacks (below
  // 48rem) it moves up to the dock's top edge, lighting the clouds between text and dock. The
  // copy stays calm: faint clouds behind it side by side, none at all when stacked, where the
  // field would otherwise sit right behind the buttons.
  const wide = matchMedia('(min-width: 48rem)');
  let size: [number, number] = [1, 1]; // the canvas in CSS px
  let stale = true;
  const place = () => {
    stale = false;
    const box = canvas.getBoundingClientRect();
    size = [Math.max(box.width, 1), Math.max(box.height, 1)];
    const dpr = pixelRatio();
    const pixels: [number, number] = [Math.round(size[0] * dpr), Math.round(size[1] * dpr)];
    target.resize(pixels);
    const flare = anchor.getBoundingClientRect();
    const x = flare.left + flare.width / 2 - box.left;
    const y = flare.top + flare.height * (wide.matches ? 0.3 : 0.05) - box.top;
    const text = contentBox(copy);
    const calm = [text.left - box.left, text.top - box.top, text.right - box.left, text.bottom - box.top].map((v) => v * dpr);
    const { origin, cells } = dotGrid(pixels, dpr);
    dotMap.resize(cells); // reallocates only when the number of cells changes
    const params = {
      size: pixels, flare: [x * dpr, y * dpr], calm, dpr, origin,
      calmLevel: wide.matches ? 0.5 : 0,
      stacked: wide.matches ? 0 : 1,
    };
    dots.set({ params });
    field.set({ params });
    glass.set({ params });
    for (const { gather, sparks } of flights) {
      gather.set({ origin });
      sparks.set({ params });
    }
  };

  let lit = Array<number>(6).fill(-Infinity); // the lamp and the sheet when the rays were last drawn
  let dotTime = -Infinity; // when the dots were last drawn
  let shownAt: number | undefined;
  // Draws one frame at time `t`, unless nothing would look different.
  const render = (f: Frame, t: number) => {
    if (stale) {
      place();
      dotTime = -Infinity;
    }
    const busy = dock.step(t) || changed;
    changed = false;
    shownAt ??= t;
    const reveal = still ? 1 : Math.min((t - shownAt) / REVEAL, 1);
    const ripples = dock.ripples;
    // The dots drift slowly, so they need no more than 30 updates a second unless a ring is passing.
    const dotsDue = t - dotTime > DOTS_EVERY || ripples.some((r) => r[3] > 0);
    const { uniforms, bursts } = dock;
    if (!dotsDue && !busy && reveal === 1) return;
    // A new save takes its dots from the wave as last drawn, before they leave it.
    flights.forEach((flight, i) => {
      const burst = bursts[i];
      if (!burst.reach || burst.seed === flight.seed) return;
      flight.seed = burst.seed;
      const cells = cellsAround(burst.dock, burst.reach);
      flight.call.write(new Uint32Array([4, 0, 0, 0]));
      flight.gather.set({ burst, cells });
      f.computePass((pass) => pass.dispatch(flight.gather, Math.ceil(cells[2] / 8), Math.ceil(cells[3] / 8)));
    });
    if (dotsDue) {
      dotTime = t;
      dots.set({ params: { time: t }, rings: ripples, bursts });
      f.pass(dotMap, dots);
    }
    // The glass draws what shows through it. The corners are round, so stay clear of them.
    const [x, y, w, h] = uniforms.sheet;
    const covered = uniforms.shown === 1 && reveal === 1 ? [x + 8, y + 8, x + w - 8, y + h - 8] : [0, 0, 0, 0];
    // The rays only change with the lamp and the glass, and are too soft to show a move under a pixel.
    const { lamp, sheet } = uniforms;
    const light = [...lamp, ...sheet];
    if (uniforms.shown > 0 && light.some((v, i) => Math.abs(v - lit[i]) > 0.8)) {
      lit = light;
      const area = [sheet[0] - RAYS, sheet[1] - RAYS, sheet[2] + RAYS * 2, sheet[3] + RAYS * 2];
      lightMap.resize([Math.ceil(area[2] / LIGHT_TEXEL), Math.ceil(area[3] / LIGHT_TEXEL)]);
      beams.set({ light: { area, sheet, lamp } });
      glass.set({ rayArea: area });
      field.set({ rayArea: area });
      f.pass(lightMap, beams);
    }
    field.set({ params: { time: t, reveal, covered }, raysShown: uniforms.shown });
    glass.set({ params: { time: t, reveal }, dock: uniforms });
    const flying = flights.filter((_, i) => bursts[i].reach && dock.flying(bursts[i].age));
    flights.forEach(({ sparks }, i) => sparks.set({ burst: bursts[i] }));
    f.pass(target, (pass) => {
      pass.draw(field);
      if (uniforms.shown > 0) pass.draw(glass, { firstInstance: 0 });
      if (uniforms.keysShown > 0) pass.draw(glass, { firstInstance: 2, instances: uniforms.keys.length });
      if (uniforms.chipGlow > 0) pass.draw(glass, { firstInstance: 1 });
      for (const { sparks, call } of flying) pass.draw(sparks, { indirect: call });
    });
  };
  function redraw() {
    // Once per task, after the page has settled into its new state.
    requestAnimationFrame(() => frame(gpu!, (f) => render(f, 2.5)));
  }

  const restale = () => {
    stale = true;
    dock.wake();
  };
  for (const el of [canvas, anchor, copy]) new ResizeObserver(restale).observe(el);
  void document.fonts.ready.then(restale); // web fonts rewrap the text lines
  void gpu.lost.then(() => {
    canvas.classList.remove('is-ready');
    demo.classList.remove('is-lit');
  });

  // The dock hands its painting over in the frame that first paints it, so it never blinks.
  const show = () => canvas.classList.add('is-ready');
  // Reduced motion: still frames, drawn only when the page changes.
  if (still) {
    redraw();
    requestAnimationFrame(show);
    return;
  }

  // As in the footer: 100 draws every tick up to 100 Hz and never under 60 above that, and 38 gives
  // about 30. It only draws that often while something moves.
  const steps: Step[] = [{ fps: 100, floor: 55 }];
  if (devicePixelRatio > 1) steps.push({ fps: 100, floor: 55, enter: () => { maxDpr = 1; restale(); } });
  steps.push({ fps: 38 });
  const time = clock(gpu);
  visibleLoop(gpu, canvas, (f: Frame) => {
    render(f, time.time);
    show();
  }, steps);
}
